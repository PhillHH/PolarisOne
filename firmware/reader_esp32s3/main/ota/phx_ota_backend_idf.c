/*
 * Phoenix OTA backend — ESP-IDF integration.
 *
 * See phx_ota_backend_idf.h. Component mapping:
 *
 *   PHX_OTA_COMP_READER          -> esp_ota_get_next_update_partition()
 *   PHX_OTA_COMP_BOOTLOADER      -> esp_partition_find_first(BOOTLOADER)
 *   PHX_OTA_COMP_PARTITION_TABLE -> esp_partition_find_first(PT)
 *   PHX_OTA_COMP_DISPLAY         -> in-RAM staging buffer, pumped to
 *                                   the display ESP over UART
 *
 * Component integrity is SHA-256. Manifest authenticity is ECDSA-P256/SHA-256
 * when require_signature is enabled in the backend config.
 */

#include "phx_ota_backend_idf.h"

#include <stdlib.h>
#include <string.h>

#if __has_include("esp_ota_ops.h")
#  include "esp_ota_ops.h"
#  include "esp_partition.h"
#  include "esp_system.h"
#  include "freertos/FreeRTOS.h"
#  include "freertos/task.h"
#  define PHX_OTA_HAVE_IDF 1
#else
#  define PHX_OTA_HAVE_IDF 0
#endif

#if __has_include("driver/uart.h")
#  include "driver/uart.h"
#  define PHX_OTA_HAVE_UART 1
#else
#  define PHX_OTA_HAVE_UART 0
#endif

#if __has_include("mbedtls/sha256.h")
#  include "mbedtls/sha256.h"
#  define PHX_OTA_HAVE_SHA 1
#else
#  define PHX_OTA_HAVE_SHA 0
#endif

#if __has_include("mbedtls/ecdsa.h") && \
    __has_include("mbedtls/ecp.h") && \
    __has_include("mbedtls/bignum.h")
#  include "mbedtls/bignum.h"
#  include "mbedtls/ecdsa.h"
#  include "mbedtls/ecp.h"
#  define PHX_OTA_HAVE_ECDSA 1
#else
#  define PHX_OTA_HAVE_ECDSA 0
#endif

#include "esp_log.h"
#include "phx_battery.h"

static const char *TAG = "phx_ota_idf";

#define PHX_OTA_DISPLAY_STAGE_MAX (512u * 1024u) /* 512 KB cap */

typedef struct {
    phx_ota_backend_idf_config_t cfg;
#if PHX_OTA_HAVE_IDF
    esp_ota_handle_t        reader_handle;
    const esp_partition_t  *reader_part;
#endif
#if PHX_OTA_HAVE_SHA
    mbedtls_sha256_context  reader_sha;
    mbedtls_sha256_context  display_sha;
    bool                    reader_sha_started;
    bool                    display_sha_started;
#endif
    uint8_t                *display_stage;
    uint8_t                 display_digest[32];
    uint32_t                reader_size;
    uint32_t                display_size;
    uint32_t                reader_written;
    uint32_t                display_written;
    bool                    reader_active;
    bool                    display_active;
    bool                    display_digest_valid;
} phx_ota_backend_state_t;

static phx_ota_backend_state_t s_state;

void phx_ota_backend_idf_reset(void) {
#if PHX_OTA_HAVE_IDF
    if (s_state.reader_active && s_state.reader_handle) {
        esp_ota_abort(s_state.reader_handle);
    }
    s_state.reader_handle = 0;
    s_state.reader_part = NULL;
#endif
#if PHX_OTA_HAVE_SHA
    if (s_state.reader_sha_started) {
        mbedtls_sha256_free(&s_state.reader_sha);
        s_state.reader_sha_started = false;
    }
    if (s_state.display_sha_started) {
        mbedtls_sha256_free(&s_state.display_sha);
        s_state.display_sha_started = false;
    }
#endif
    if (s_state.display_stage) {
        free(s_state.display_stage);
        s_state.display_stage = NULL;
    }
    s_state.reader_size = 0;
    s_state.display_size = 0;
    s_state.reader_written = 0;
    s_state.display_written = 0;
    s_state.reader_active = false;
    s_state.display_active = false;
    s_state.display_digest_valid = false;
    memset(s_state.display_digest, 0, sizeof(s_state.display_digest));
}

/* ---------- begin_component ---------- */

static phx_ota_err_t cb_begin(phx_ota_component_t c, uint32_t size, void *user) {
    (void)user;
    if (c == PHX_OTA_COMP_READER) {
#if PHX_OTA_HAVE_IDF
        if (size == 0) return PHX_OTA_ERR_TOO_LARGE;
        s_state.reader_part = esp_ota_get_next_update_partition(NULL);
        if (!s_state.reader_part) return PHX_OTA_ERR_NO_BACKEND;
        if (size > s_state.reader_part->size) return PHX_OTA_ERR_TOO_LARGE;
        esp_err_t e = esp_ota_begin(s_state.reader_part, size, &s_state.reader_handle);
        if (e != ESP_OK) return PHX_OTA_ERR_WRITE_FAILED;
        s_state.reader_active = true;
        s_state.reader_size = size;
        s_state.reader_written = 0;
#  if PHX_OTA_HAVE_SHA
        mbedtls_sha256_init(&s_state.reader_sha);
        mbedtls_sha256_starts(&s_state.reader_sha, 0);
        s_state.reader_sha_started = true;
#  endif
        return PHX_OTA_OK;
#else
        (void)size;
        return PHX_OTA_ERR_NO_BACKEND;
#endif
    }
    if (c == PHX_OTA_COMP_DISPLAY) {
        if (size == 0 || size > PHX_OTA_DISPLAY_STAGE_MAX) {
            return PHX_OTA_ERR_TOO_LARGE;
        }
        if (s_state.display_stage) {
            free(s_state.display_stage);
            s_state.display_stage = NULL;
        }
        s_state.display_stage = (uint8_t *)malloc(size);
        if (!s_state.display_stage) return PHX_OTA_ERR_NO_BACKEND;
        s_state.display_size = size;
        s_state.display_written = 0;
        s_state.display_active = true;
        s_state.display_digest_valid = false;
        memset(s_state.display_digest, 0, sizeof(s_state.display_digest));
#if PHX_OTA_HAVE_SHA
        mbedtls_sha256_init(&s_state.display_sha);
        mbedtls_sha256_starts(&s_state.display_sha, 0);
        s_state.display_sha_started = true;
#endif
        return PHX_OTA_OK;
    }
    /* Bootloader / partition table: not supported yet; refuse. */
    return PHX_OTA_ERR_UNKNOWN_COMPONENT;
}

/* ---------- write_chunk ---------- */

static phx_ota_err_t cb_write(phx_ota_component_t c, uint32_t offset,
                              const uint8_t *data, uint32_t len, void *user) {
    (void)user;
    if (c == PHX_OTA_COMP_READER) {
#if PHX_OTA_HAVE_IDF
        if (!s_state.reader_active) return PHX_OTA_ERR_INVALID_STATE;
        if (offset != s_state.reader_written) return PHX_OTA_ERR_BAD_OFFSET;
        if (len > s_state.reader_size - s_state.reader_written) {
            return PHX_OTA_ERR_TOO_LARGE;
        }
        esp_err_t e = esp_ota_write(s_state.reader_handle, data, len);
        if (e != ESP_OK) return PHX_OTA_ERR_WRITE_FAILED;
        s_state.reader_written += len;
#  if PHX_OTA_HAVE_SHA
        mbedtls_sha256_update(&s_state.reader_sha, data, len);
#  endif
        return PHX_OTA_OK;
#else
        (void)data; (void)len;
        return PHX_OTA_ERR_NO_BACKEND;
#endif
    }
    if (c == PHX_OTA_COMP_DISPLAY) {
        if (!s_state.display_active || !s_state.display_stage) {
            return PHX_OTA_ERR_INVALID_STATE;
        }
        if (offset != s_state.display_written) {
            return PHX_OTA_ERR_BAD_OFFSET;
        }
        if (len > s_state.display_size - s_state.display_written) {
            return PHX_OTA_ERR_TOO_LARGE;
        }
        memcpy(s_state.display_stage + s_state.display_written, data, len);
        s_state.display_written += len;
#if PHX_OTA_HAVE_SHA
        mbedtls_sha256_update(&s_state.display_sha, data, len);
#endif
        return PHX_OTA_OK;
    }
    return PHX_OTA_ERR_UNKNOWN_COMPONENT;
}

/* ---------- end_component ---------- */

static int verify_sha_match(const uint8_t expected[32]
#if PHX_OTA_HAVE_SHA
                            , mbedtls_sha256_context *ctx
#endif
                            ) {
#if PHX_OTA_HAVE_SHA
    uint8_t got[32];
    mbedtls_sha256_finish(ctx, got);
    mbedtls_sha256_free(ctx);
    return memcmp(got, expected, 32) == 0;
#else
    (void)expected;
    return 1; /* trust input if SHA library unavailable */
#endif
}

#if PHX_OTA_HAVE_SHA
static void sha_put_u8(mbedtls_sha256_context *ctx, uint8_t v) {
    mbedtls_sha256_update(ctx, &v, sizeof(v));
}

static void sha_put_le16(mbedtls_sha256_context *ctx, uint16_t v) {
    uint8_t b[2] = {
        (uint8_t)(v & 0xFFu),
        (uint8_t)((v >> 8) & 0xFFu),
    };
    mbedtls_sha256_update(ctx, b, sizeof(b));
}

static void sha_put_le32(mbedtls_sha256_context *ctx, uint32_t v) {
    uint8_t b[4] = {
        (uint8_t)(v & 0xFFu),
        (uint8_t)((v >> 8) & 0xFFu),
        (uint8_t)((v >> 16) & 0xFFu),
        (uint8_t)((v >> 24) & 0xFFu),
    };
    mbedtls_sha256_update(ctx, b, sizeof(b));
}

static void sha_put_le64(mbedtls_sha256_context *ctx, uint64_t v) {
    uint8_t b[8];
    for (uint8_t i = 0; i < sizeof(b); ++i) {
        b[i] = (uint8_t)((v >> (8u * i)) & 0xFFu);
    }
    mbedtls_sha256_update(ctx, b, sizeof(b));
}

static void sha_put_fixed(mbedtls_sha256_context *ctx, const void *data, size_t len) {
    mbedtls_sha256_update(ctx, (const unsigned char *)data, len);
}

static void manifest_digest_image(mbedtls_sha256_context *ctx,
                                  const phx_ota_image_meta_t *img) {
    sha_put_le32(ctx, (uint32_t)img->component);
    sha_put_le32(ctx, img->flash_offset);
    sha_put_le32(ctx, img->image_size);
    sha_put_fixed(ctx, img->sha256, sizeof(img->sha256));
    sha_put_le32(ctx, img->secure_version);
    sha_put_u8(ctx, img->compression);
    sha_put_u8(ctx, img->rollback_policy);
    sha_put_u8(ctx, img->present ? 1u : 0u);
}

static bool manifest_digest_sha256(const phx_ota_manifest_t *m, uint8_t out[32]) {
    if (!m || !out) return false;
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    if (mbedtls_sha256_starts(&ctx, 0) != 0) {
        mbedtls_sha256_free(&ctx);
        return false;
    }

    static const uint8_t magic[] = { 'P', 'H', 'X', 'O', 'T', 'A', 'M', '1' };
    sha_put_fixed(&ctx, magic, sizeof(magic));
    sha_put_le16(&ctx, m->format_version);
    sha_put_fixed(&ctx, m->product, sizeof(m->product));
    sha_put_le32(&ctx, m->hardware_mask);
    sha_put_fixed(&ctx, m->version, sizeof(m->version));
    sha_put_fixed(&ctx, m->min_version, sizeof(m->min_version));
    sha_put_le64(&ctx, (uint64_t)m->created_at_unix);
    for (uint8_t i = 0; i < PHX_OTA_COMP_COUNT; ++i) {
        manifest_digest_image(&ctx, &m->images[i]);
    }
    if (mbedtls_sha256_finish(&ctx, out) != 0) {
        mbedtls_sha256_free(&ctx);
        return false;
    }
    mbedtls_sha256_free(&ctx);
    return true;
}
#endif

static bool all_zero_public_key(const uint8_t key[PHX_OTA_P256_PUBLIC_KEY_LEN]) {
    uint8_t acc = 0;
    for (uint8_t i = 0; i < PHX_OTA_P256_PUBLIC_KEY_LEN; ++i) {
        acc |= key[i];
    }
    return acc == 0;
}

#if PHX_OTA_HAVE_SHA && PHX_OTA_HAVE_ECDSA
static bool verify_ecdsa_p256_raw(const uint8_t digest[32],
                                  const uint8_t public_key[PHX_OTA_P256_PUBLIC_KEY_LEN],
                                  const uint8_t signature[PHX_OTA_P256_SIGNATURE_LEN]) {
    bool ok = false;
    uint8_t point[1 + PHX_OTA_P256_PUBLIC_KEY_LEN];
    point[0] = 0x04; /* uncompressed point */
    memcpy(&point[1], public_key, PHX_OTA_P256_PUBLIC_KEY_LEN);

    mbedtls_ecp_keypair key;
    mbedtls_mpi r;
    mbedtls_mpi s;
    mbedtls_ecp_keypair_init(&key);
    mbedtls_mpi_init(&r);
    mbedtls_mpi_init(&s);

    int ret = mbedtls_ecp_group_load(&key.MBEDTLS_PRIVATE(grp),
                                     MBEDTLS_ECP_DP_SECP256R1);
    if (ret == 0) {
        ret = mbedtls_ecp_point_read_binary(&key.MBEDTLS_PRIVATE(grp),
                                            &key.MBEDTLS_PRIVATE(Q),
                                            point, sizeof(point));
    }
    if (ret == 0) {
        ret = mbedtls_ecp_check_pubkey(&key.MBEDTLS_PRIVATE(grp),
                                       &key.MBEDTLS_PRIVATE(Q));
    }
    if (ret == 0) {
        ret = mbedtls_mpi_read_binary(&r, signature, 32);
    }
    if (ret == 0) {
        ret = mbedtls_mpi_read_binary(&s, signature + 32, 32);
    }
    if (ret == 0) {
        ret = mbedtls_ecdsa_verify(&key.MBEDTLS_PRIVATE(grp),
                                   digest, 32,
                                   &key.MBEDTLS_PRIVATE(Q),
                                   &r, &s);
    }
    if (ret == 0) {
        ok = true;
    } else {
        ESP_LOGW(TAG, "manifest ECDSA verify failed: %d", ret);
    }

    mbedtls_mpi_free(&s);
    mbedtls_mpi_free(&r);
    mbedtls_ecp_keypair_free(&key);
    return ok;
}
#endif

static phx_ota_err_t cb_end(phx_ota_component_t c,
                            const uint8_t expected_sha256[32], void *user) {
    (void)user;
    if (c == PHX_OTA_COMP_READER) {
#if PHX_OTA_HAVE_IDF
        if (!s_state.reader_active) return PHX_OTA_ERR_INVALID_STATE;
        if (s_state.reader_written != s_state.reader_size) {
            return PHX_OTA_ERR_INVALID_STATE;
        }
#  if PHX_OTA_HAVE_SHA
        if (!verify_sha_match(expected_sha256, &s_state.reader_sha)) {
            s_state.reader_sha_started = false;
            esp_ota_abort(s_state.reader_handle);
            s_state.reader_active = false;
            return PHX_OTA_ERR_SHA256_MISMATCH;
        }
        s_state.reader_sha_started = false;
#  else
        (void)expected_sha256;
#  endif
        esp_err_t e = esp_ota_end(s_state.reader_handle);
        s_state.reader_active = false;
        if (e != ESP_OK) return PHX_OTA_ERR_WRITE_FAILED;
        e = esp_ota_set_boot_partition(s_state.reader_part);
        if (e != ESP_OK) return PHX_OTA_ERR_WRITE_FAILED;
        return PHX_OTA_OK;
#else
        (void)expected_sha256;
        return PHX_OTA_ERR_NO_BACKEND;
#endif
    }
    if (c == PHX_OTA_COMP_DISPLAY) {
        if (!s_state.display_active || s_state.display_written != s_state.display_size) {
            return PHX_OTA_ERR_INVALID_STATE;
        }
#if PHX_OTA_HAVE_SHA
        if (!verify_sha_match(expected_sha256, &s_state.display_sha)) {
            s_state.display_sha_started = false;
            return PHX_OTA_ERR_SHA256_MISMATCH;
        }
        s_state.display_sha_started = false;
#else
        (void)expected_sha256;
#endif
        memcpy(s_state.display_digest, expected_sha256, sizeof(s_state.display_digest));
        s_state.display_digest_valid = true;
        return PHX_OTA_OK;
    }
    return PHX_OTA_ERR_UNKNOWN_COMPONENT;
}

/* ---------- verify_manifest_signature ---------- */

static phx_ota_err_t cb_verify(const phx_ota_manifest_t *m,
                               const uint8_t *signature,
                               uint32_t signature_len, void *user) {
    (void)user;
    if (!s_state.cfg.require_signature) return PHX_OTA_OK;
    if (!m || !signature ||
        signature_len != PHX_OTA_P256_SIGNATURE_LEN) {
        return PHX_OTA_ERR_SIGNATURE_INVALID;
    }

    phx_ota_signature_scheme_t scheme = s_state.cfg.signature_scheme;
    if (scheme == PHX_OTA_SIG_NONE) {
        scheme = PHX_OTA_SIG_ECDSA_P256_SHA256_RAW;
    }
    if (scheme != PHX_OTA_SIG_ECDSA_P256_SHA256_RAW ||
        all_zero_public_key(s_state.cfg.signature_public_key_p256)) {
        return PHX_OTA_ERR_SIGNATURE_INVALID;
    }

#if PHX_OTA_HAVE_SHA && PHX_OTA_HAVE_ECDSA
    uint8_t digest[32];
    if (!manifest_digest_sha256(m, digest)) {
        return PHX_OTA_ERR_SIGNATURE_INVALID;
    }
    if (!verify_ecdsa_p256_raw(digest,
                               s_state.cfg.signature_public_key_p256,
                               signature)) {
        return PHX_OTA_ERR_SIGNATURE_INVALID;
    }
    return PHX_OTA_OK;
#else
    return PHX_OTA_ERR_SIGNATURE_INVALID;
#endif
}

/* ---------- read_power_state ---------- */

static phx_ota_err_t cb_power(uint8_t *battery_pct_out, bool *charging_out, void *user) {
    (void)user;
    phx_battery_status_t bs;
    esp_err_t e = phx_battery_read_status(&bs);
    if (e != ESP_OK) {
        /* No battery driver answering — assume mains power for bring-up. */
        if (battery_pct_out) *battery_pct_out = 100;
        if (charging_out) *charging_out = true;
        return PHX_OTA_OK;
    }
    /* The bare BQ24296 doesn't expose VBAT% — without a fuel gauge we
     * report a coarse estimate based on charge state. */
    uint8_t pct = 50;
    switch (bs.charge_state) {
        case PHX_BATTERY_CHG_DONE:         pct = 100; break;
        case PHX_BATTERY_CHG_FAST_CHARGE:  pct = 70;  break;
        case PHX_BATTERY_CHG_PRE_CHARGE:   pct = 20;  break;
        case PHX_BATTERY_CHG_NOT_CHARGING: pct = bs.power_good ? 60 : 40; break;
    }
    if (battery_pct_out) *battery_pct_out = pct;
    if (charging_out) {
        *charging_out = (bs.charge_state == PHX_BATTERY_CHG_FAST_CHARGE ||
                        bs.charge_state == PHX_BATTERY_CHG_PRE_CHARGE  ||
                        bs.charge_state == PHX_BATTERY_CHG_DONE);
    }
    return PHX_OTA_OK;
}

/* ---------- send_display_image ---------- */

/* Frame: 4-byte magic "DXIM", uint32_t length, payload. The display
 * firmware needs a matching receiver task (separate task, not in this
 * skeleton). Chunked in 1 KB pieces so the UART doesn't stall. */
static phx_ota_err_t cb_send_display(const uint8_t *data, uint32_t len, void *user) {
    (void)user;
    /* Phoenix convention: data == NULL, len == 0 means "finalize with
     * what was already staged in write_chunk". */
    const uint8_t *src = data ? data : s_state.display_stage;
    uint32_t total = data ? len : s_state.display_written;
    if (!src || total == 0) return PHX_OTA_ERR_INVALID_STATE;
    if (!s_state.display_digest_valid) return PHX_OTA_ERR_INVALID_STATE;

#if PHX_OTA_HAVE_UART
    const uint8_t magic[4] = { 'D', 'X', 'I', 'M' };
    uart_write_bytes(s_state.cfg.display_uart_num, (const char *)magic, 4);
    uint8_t lenbuf[4] = {
        (uint8_t)(total & 0xFF),
        (uint8_t)((total >> 8) & 0xFF),
        (uint8_t)((total >> 16) & 0xFF),
        (uint8_t)((total >> 24) & 0xFF),
    };
    uart_write_bytes(s_state.cfg.display_uart_num, (const char *)lenbuf, 4);

    const uint32_t chunk = 1024u;
    uint32_t sent = 0;
    while (sent < total) {
        uint32_t n = (total - sent) > chunk ? chunk : (total - sent);
        int w = uart_write_bytes(s_state.cfg.display_uart_num,
                                 (const char *)(src + sent), n);
        if (w <= 0) return PHX_OTA_ERR_DISPLAY_FAILED;
        sent += (uint32_t)w;
    }
    int w = uart_write_bytes(s_state.cfg.display_uart_num,
                             (const char *)s_state.display_digest,
                             sizeof(s_state.display_digest));
    if (w != (int)sizeof(s_state.display_digest)) return PHX_OTA_ERR_DISPLAY_FAILED;
    return PHX_OTA_OK;
#else
    (void)src; (void)total;
    return PHX_OTA_ERR_NO_BACKEND;
#endif
}

/* ---------- request_display_reboot ---------- */

static phx_ota_err_t cb_display_reboot(void *user) {
    (void)user;
#if PHX_OTA_HAVE_UART
    static const char *cmd = "{\"op\":\"phx_firmware_reboot\"}\n";
    int w = uart_write_bytes(s_state.cfg.display_uart_num, cmd, strlen(cmd));
    return (w < 0) ? PHX_OTA_ERR_DISPLAY_FAILED : PHX_OTA_OK;
#else
    return PHX_OTA_ERR_NO_BACKEND;
#endif
}

/* ---------- self_reboot ---------- */

#if PHX_OTA_HAVE_IDF
static void reboot_task(void *user) {
    (void)user;
    vTaskDelay(pdMS_TO_TICKS(250));
    esp_restart();
    vTaskDelete(NULL);
}
#endif

static phx_ota_err_t cb_self_reboot(void *user) {
    (void)user;
#if PHX_OTA_HAVE_IDF
    ESP_LOGI(TAG, "Phoenix OTA: scheduling reboot into new firmware");
    /* Caller expects this to return; the actual reboot happens after
     * the response is flushed. */
    BaseType_t ok = xTaskCreate(reboot_task, "phx_ota_reboot", 2048, NULL, 5, NULL);
    return ok == pdPASS ? PHX_OTA_OK : PHX_OTA_ERR_WRITE_FAILED;
#else
    return PHX_OTA_ERR_NO_BACKEND;
#endif
}

/* ---------- install ---------- */

esp_err_t phx_ota_backend_idf_install(phx_ota_backend_t *out_backend,
                                      const phx_ota_backend_idf_config_t *cfg) {
    if (!out_backend || !cfg) return ESP_ERR_INVALID_ARG;
    phx_ota_backend_idf_reset();
    s_state.cfg = *cfg;

    memset(out_backend, 0, sizeof(*out_backend));
    out_backend->begin_component = cb_begin;
    out_backend->write_chunk     = cb_write;
    out_backend->end_component   = cb_end;
    out_backend->verify_manifest_signature = cb_verify;
    out_backend->read_power_state = cb_power;
    out_backend->send_display_image = cb_send_display;
    out_backend->request_display_reboot = cb_display_reboot;
    out_backend->self_reboot = cb_self_reboot;
    out_backend->user = NULL;
    return ESP_OK;
}
