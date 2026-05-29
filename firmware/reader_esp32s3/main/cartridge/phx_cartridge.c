/*
 * Phoenix cartridge auto-mount.
 */

#include "phx_cartridge.h"

#include <string.h>

#include "esp_log.h"

static const char *TAG = "phx_cart";

static uint32_t                   s_poll_interval_ms = 1000;
static uint32_t                   s_last_poll_ms;
static phx_cart_mount_status_t    s_status;
static phx_cart_mount_event_cb_t  s_cb;
static void                      *s_cb_user;

static void notify(void) {
    if (s_cb) s_cb(&s_status, s_cb_user);
}

static void clear_metadata(void) {
    memset(&s_status.metadata, 0, sizeof(s_status.metadata));
    s_status.metadata_present = false;
    s_status.last_decode_status = PHX_CART_OK;
}

static void clear_tag(void) {
    memset(&s_status.tag, 0, sizeof(s_status.tag));
    s_status.cartridge_present = false;
}

esp_err_t phx_cart_mount_init(uint32_t poll_interval_ms) {
    memset(&s_status, 0, sizeof(s_status));
    s_status.state = PHX_CART_MOUNT_STATE_EMPTY;
    s_poll_interval_ms = poll_interval_ms ? poll_interval_ms : 1000;
    s_last_poll_ms = 0;
    return ESP_OK;
}

esp_err_t phx_cart_mount_set_callback(phx_cart_mount_event_cb_t cb, void *user) {
    s_cb = cb;
    s_cb_user = user;
    return ESP_OK;
}

static esp_err_t try_read_metadata(void) {
    static uint8_t buf[PHX_CART_MOUNT_BUFFER_BYTES];
    size_t got = 0;
    s_status.state = PHX_CART_MOUNT_STATE_READING;
    esp_err_t e = phx_nfc_read_cartridge_metadata(buf, sizeof(buf), &got);
    if (e != ESP_OK || got == 0) {
        return e ? e : ESP_ERR_NOT_FOUND;
    }
    s_status.state = PHX_CART_MOUNT_STATE_VALIDATING;
    size_t metadata_len = 0;
    phx_cart_status_t st =
        phx_cart_metadata_total_length_from_header(buf, got, &metadata_len);
    if (st != PHX_CART_OK) {
        s_status.last_decode_status = st;
        s_status.metadata_present = false;
        return ESP_ERR_INVALID_CRC;
    }
    st = phx_cart_metadata_decode(buf, metadata_len, &s_status.metadata);
    s_status.last_decode_status = st;
    if (st != PHX_CART_OK) {
        s_status.metadata_present = false;
        return ESP_ERR_INVALID_CRC;
    }
    s_status.metadata_present = true;
    return ESP_OK;
}

esp_err_t phx_cart_mount_tick(uint32_t now_ms) {
    if (now_ms - s_last_poll_ms < s_poll_interval_ms && s_last_poll_ms != 0) {
        return ESP_OK;
    }
    s_last_poll_ms = now_ms;

    bool present_before = s_status.cartridge_present;
    phx_nfc_tag_t tag = {0};
    bool present_now = false;
    esp_err_t e = phx_nfc_detect_tag(&tag, &present_now);
    if (e != ESP_OK) {
        if (present_before) {
            clear_tag();
            clear_metadata();
            s_status.state = PHX_CART_MOUNT_STATE_EMPTY;
            s_status.last_change_uptime_ms = now_ms;
            notify();
        }
        return e;
    }

    if (present_now && !present_before) {
        /* Newly inserted. */
        s_status.tag = tag;
        s_status.cartridge_present = true;
        s_status.state = PHX_CART_MOUNT_STATE_DETECTING;
        s_status.last_change_uptime_ms = now_ms;
        notify();

        esp_err_t re = try_read_metadata();
        if (re == ESP_OK) {
            s_status.state = PHX_CART_MOUNT_STATE_MOUNTED;
            ESP_LOGI(TAG, "cartridge mounted: lot=%s ref=%s",
                     s_status.metadata.lot, s_status.metadata.ref_number);
        } else if (re == ESP_ERR_INVALID_CRC) {
            s_status.state = PHX_CART_MOUNT_STATE_REJECTED;
            ESP_LOGW(TAG, "cartridge rejected (decode status=%d)",
                     s_status.last_decode_status);
        } else {
            s_status.state = PHX_CART_MOUNT_STATE_ERROR;
            ESP_LOGW(TAG, "cartridge read error %d", (int)re);
        }
        notify();
    } else if (!present_now && present_before) {
        /* Removed. */
        clear_tag();
        clear_metadata();
        s_status.state = PHX_CART_MOUNT_STATE_EMPTY;
        s_status.last_change_uptime_ms = now_ms;
        ESP_LOGI(TAG, "cartridge removed");
        notify();
    }
    return ESP_OK;
}

phx_cart_mount_status_t phx_cart_mount_status(void) { return s_status; }

const char *phx_cart_mount_state_str(phx_cart_mount_state_t s) {
    switch (s) {
        case PHX_CART_MOUNT_STATE_EMPTY:      return "empty";
        case PHX_CART_MOUNT_STATE_DETECTING:  return "detecting";
        case PHX_CART_MOUNT_STATE_READING:    return "reading";
        case PHX_CART_MOUNT_STATE_VALIDATING: return "validating";
        case PHX_CART_MOUNT_STATE_MOUNTED:    return "mounted";
        case PHX_CART_MOUNT_STATE_REJECTED:   return "rejected";
        case PHX_CART_MOUNT_STATE_ERROR:      return "error";
        default:                              return "unknown";
    }
}

esp_err_t phx_cart_mount_eject(void) {
    clear_tag();
    clear_metadata();
    s_status.state = PHX_CART_MOUNT_STATE_EMPTY;
    notify();
    return ESP_OK;
}
