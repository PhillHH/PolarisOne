/*
 * Phoenix display-side OTA receiver — clean-room implementation.
 *
 * Parses the DXIM frame stream from the reader, writes chunks to the
 * next OTA partition, verifies SHA-256, and applies on demand.
 */

#include "phx_display_ota.h"

#include <string.h>

#if __has_include("esp_ota_ops.h")
#  include "esp_ota_ops.h"
#  include "esp_partition.h"
#  include "esp_system.h"
#  define PHX_DISP_OTA_HAVE_IDF 1
#else
#  define PHX_DISP_OTA_HAVE_IDF 0
#endif

#if __has_include("mbedtls/sha256.h")
#  include "mbedtls/sha256.h"
#  define PHX_DISP_OTA_HAVE_SHA 1
#else
#  define PHX_DISP_OTA_HAVE_SHA 0
#endif

#include "esp_log.h"

static const char *TAG = "phx_disp_ota";

typedef struct {
    phx_display_ota_state_t state;
    uint8_t  magic_buf[4];
    uint8_t  magic_pos;
    uint8_t  len_buf[4];
    uint8_t  len_pos;
    uint8_t  digest_buf[32];
    uint8_t  digest_pos;
    uint32_t expected;
    uint32_t received;
    esp_err_t last_error;
#if PHX_DISP_OTA_HAVE_IDF
    esp_ota_handle_t        handle;
    const esp_partition_t  *partition;
    bool                    handle_active;
#endif
#if PHX_DISP_OTA_HAVE_SHA
    mbedtls_sha256_context sha;
    bool                   sha_started;
#endif
} phx_display_ota_t;

static phx_display_ota_t s;

static void enter_error(esp_err_t e) {
    s.state = PHX_DISPLAY_OTA_ERROR;
    s.last_error = e;
#if PHX_DISP_OTA_HAVE_IDF
    if (s.handle_active) {
        esp_ota_abort(s.handle);
        s.handle_active = false;
    }
#endif
#if PHX_DISP_OTA_HAVE_SHA
    if (s.sha_started) {
        mbedtls_sha256_free(&s.sha);
        s.sha_started = false;
    }
#endif
    ESP_LOGW(TAG, "display OTA error: %d", (int)e);
}

esp_err_t phx_display_ota_init(void) {
    memset(&s, 0, sizeof(s));
    s.state = PHX_DISPLAY_OTA_IDLE;
    s.last_error = ESP_OK;
    return ESP_OK;
}

esp_err_t phx_display_ota_reset(void) {
#if PHX_DISP_OTA_HAVE_IDF
    if (s.handle_active) {
        esp_ota_abort(s.handle);
    }
#endif
#if PHX_DISP_OTA_HAVE_SHA
    if (s.sha_started) {
        mbedtls_sha256_free(&s.sha);
    }
#endif
    return phx_display_ota_init();
}

static esp_err_t begin_partition(void) {
#if PHX_DISP_OTA_HAVE_IDF
    s.partition = esp_ota_get_next_update_partition(NULL);
    if (!s.partition) return ESP_ERR_NOT_FOUND;
    esp_err_t e = esp_ota_begin(s.partition, s.expected, &s.handle);
    if (e != ESP_OK) return e;
    s.handle_active = true;
#endif
#if PHX_DISP_OTA_HAVE_SHA
    mbedtls_sha256_init(&s.sha);
    mbedtls_sha256_starts(&s.sha, 0);
    s.sha_started = true;
#endif
    return ESP_OK;
}

static esp_err_t feed_payload(const uint8_t *data, size_t len) {
#if PHX_DISP_OTA_HAVE_IDF
    if (!s.handle_active) return ESP_ERR_INVALID_STATE;
    esp_err_t e = esp_ota_write(s.handle, data, len);
    if (e != ESP_OK) return e;
#endif
#if PHX_DISP_OTA_HAVE_SHA
    if (s.sha_started) {
        mbedtls_sha256_update(&s.sha, data, len);
    }
#endif
    return ESP_OK;
}

static esp_err_t finalize_and_verify(void) {
#if PHX_DISP_OTA_HAVE_SHA
    uint8_t got[32];
    if (s.sha_started) {
        mbedtls_sha256_finish(&s.sha, got);
        mbedtls_sha256_free(&s.sha);
        s.sha_started = false;
        if (memcmp(got, s.digest_buf, 32) != 0) {
            return ESP_ERR_INVALID_CRC;
        }
    }
#endif
#if PHX_DISP_OTA_HAVE_IDF
    esp_err_t e = esp_ota_end(s.handle);
    s.handle_active = false;
    if (e != ESP_OK) return e;
#endif
    return ESP_OK;
}

esp_err_t phx_display_ota_feed(const uint8_t *data, size_t len) {
    if (!data || len == 0) return ESP_OK;

    while (len > 0) {
        if (s.state == PHX_DISPLAY_OTA_ERROR) return s.last_error;

        if (s.state == PHX_DISPLAY_OTA_IDLE) {
            /* Scan for the 4-byte magic. We only consume one byte at a
             * time here so noise in front of the frame is harmless. */
            uint8_t byte = *data++;
            len--;
            static const char magic[] = PHX_DISPLAY_OTA_MAGIC;
            if (byte == (uint8_t)magic[s.magic_pos]) {
                s.magic_buf[s.magic_pos++] = byte;
                if (s.magic_pos == 4) {
                    s.magic_pos = 0;
                    s.len_pos = 0;
                    s.state = PHX_DISPLAY_OTA_WAIT_LENGTH;
                }
            } else {
                /* Partial-match restart: if the byte equals magic[0],
                 * keep it instead of dropping. */
                s.magic_pos = (byte == (uint8_t)magic[0]) ? 1 : 0;
                if (s.magic_pos == 1) s.magic_buf[0] = byte;
            }
            continue;
        }

        if (s.state == PHX_DISPLAY_OTA_WAIT_LENGTH) {
            while (len > 0 && s.len_pos < 4) {
                s.len_buf[s.len_pos++] = *data++;
                len--;
            }
            if (s.len_pos == 4) {
                s.expected = (uint32_t)s.len_buf[0]
                           | ((uint32_t)s.len_buf[1] << 8)
                           | ((uint32_t)s.len_buf[2] << 16)
                           | ((uint32_t)s.len_buf[3] << 24);
                if (s.expected == 0 || s.expected > PHX_DISPLAY_OTA_MAX_IMAGE_BYTES) {
                    enter_error(ESP_ERR_INVALID_SIZE);
                    return ESP_ERR_INVALID_SIZE;
                }
                esp_err_t e = begin_partition();
                if (e != ESP_OK) {
                    enter_error(e);
                    return e;
                }
                s.received = 0;
                s.digest_pos = 0;
                s.state = PHX_DISPLAY_OTA_RECEIVING;
            }
            continue;
        }

        if (s.state == PHX_DISPLAY_OTA_RECEIVING) {
            uint32_t remaining = s.expected - s.received;
            uint32_t take = (len < remaining) ? (uint32_t)len : remaining;
            esp_err_t e = feed_payload(data, take);
            if (e != ESP_OK) {
                enter_error(e);
                return e;
            }
            s.received += take;
            data += take;
            len -= take;
            if (s.received == s.expected) {
                s.state = PHX_DISPLAY_OTA_VERIFYING;
            }
            continue;
        }

        if (s.state == PHX_DISPLAY_OTA_VERIFYING) {
            while (len > 0 && s.digest_pos < 32) {
                s.digest_buf[s.digest_pos++] = *data++;
                len--;
            }
            if (s.digest_pos == 32) {
                esp_err_t e = finalize_and_verify();
                if (e != ESP_OK) {
                    enter_error(e);
                    return e;
                }
                s.state = PHX_DISPLAY_OTA_READY;
                ESP_LOGI(TAG, "display image staged %u bytes, awaiting apply",
                         (unsigned)s.expected);
            }
            continue;
        }

        /* READY or any unhandled state — stop consuming. */
        break;
    }
    return ESP_OK;
}

esp_err_t phx_display_ota_apply(void) {
    if (s.state != PHX_DISPLAY_OTA_READY) return ESP_ERR_INVALID_STATE;
#if PHX_DISP_OTA_HAVE_IDF
    esp_err_t e = esp_ota_set_boot_partition(s.partition);
    if (e != ESP_OK) {
        enter_error(e);
        return e;
    }
    ESP_LOGI(TAG, "applying display OTA, rebooting");
    esp_restart();
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

phx_display_ota_status_t phx_display_ota_status(void) {
    phx_display_ota_status_t st = {
        .state = s.state,
        .expected_bytes = s.expected,
        .received_bytes = s.received,
        .last_error = s.last_error,
    };
    memcpy(st.digest, s.digest_buf, 32);
    return st;
}

const char *phx_display_ota_state_str(phx_display_ota_state_t st) {
    switch (st) {
        case PHX_DISPLAY_OTA_IDLE:         return "idle";
        case PHX_DISPLAY_OTA_WAIT_LENGTH:  return "wait_length";
        case PHX_DISPLAY_OTA_RECEIVING:    return "receiving";
        case PHX_DISPLAY_OTA_VERIFYING:    return "verifying";
        case PHX_DISPLAY_OTA_READY:        return "ready";
        case PHX_DISPLAY_OTA_ERROR:        return "error";
        default:                           return "unknown";
    }
}
