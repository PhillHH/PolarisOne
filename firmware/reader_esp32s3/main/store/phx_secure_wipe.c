/*
 * Phoenix secure-wipe handler — clean-room.
 */

#include "phx_secure_wipe.h"

#include <string.h>

#if __has_include("nvs.h")
#  include "nvs.h"
#  include "nvs_flash.h"
#  define PHX_WIPE_HAVE_NVS 1
#else
#  define PHX_WIPE_HAVE_NVS 0
#endif

#if __has_include("esp_system.h")
#  include "esp_system.h"
#endif

#include "esp_log.h"

#include "phx_audit_log.h"
#include "phx_calibration_store.h"
#include "phx_metadata_cache_store.h"
#include "phx_settings_store.h"

static const char *TAG = "phx_wipe";

#define PHX_WIPE_LIFECYCLE_NS "phx_life"

static phx_wipe_status_t s_status;

static esp_err_t erase_ns(const char *ns) {
#if PHX_WIPE_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(ns, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_erase_all(h);
    if (e == ESP_OK) nvs_commit(h);
    nvs_close(h);
    return e;
#else
    (void)ns;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

static void log_lifecycle_event(void) {
#if PHX_WIPE_HAVE_NVS
    nvs_handle_t h;
    if (nvs_open(PHX_WIPE_LIFECYCLE_NS, NVS_READWRITE, &h) != ESP_OK) return;
    /* A monotonically increasing wipe counter, plus a timestamp. */
    uint32_t cnt = 0;
    nvs_get_u32(h, "wipes", &cnt);
    cnt++;
    nvs_set_u32(h, "wipes", cnt);
    nvs_set_str(h, "last_event", "secure_wipe_completed");
    nvs_commit(h);
    nvs_close(h);
#endif
}

esp_err_t phx_secure_wipe_begin(const char *token) {
    if (!token) return ESP_ERR_INVALID_ARG;
    if (strcmp(token, PHX_SECURE_WIPE_TOKEN) != 0) {
        return ESP_ERR_INVALID_ARG;
    }

    memset(&s_status, 0, sizeof(s_status));
    s_status.state = PHX_WIPE_RUNNING;
    ESP_LOGW(TAG, "secure wipe starting");
    phx_audit_append(PHX_AUDIT_USER_DEFINED, PHX_AUDIT_SEVERITY_CRITICAL, 0,
                     "secure_wipe_begin");

    esp_err_t e;
    e = phx_calibration_store_erase();
    s_status.cleared_calibration = (e == ESP_OK);
    if (e != ESP_OK) s_status.last_error = e;

    e = phx_metadata_cache_store_erase();
    if (e != ESP_OK) s_status.last_error = e;

    e = phx_settings_erase_group(PHX_SETTINGS_GROUP_USER);
    s_status.cleared_settings = (e == ESP_OK);
    if (e != ESP_OK) s_status.last_error = e;

    e = phx_settings_erase_group(PHX_SETTINGS_GROUP_QC);
    if (e != ESP_OK) s_status.last_error = e;

    e = phx_settings_erase_group(PHX_SETTINGS_GROUP_ADVANCED);
    s_status.cleared_wifi = (e == ESP_OK);
    s_status.cleared_cloud = (e == ESP_OK);
    s_status.cleared_ble = (e == ESP_OK);
    if (e != ESP_OK) s_status.last_error = e;

    e = phx_audit_erase_all();
    s_status.cleared_audit_log = (e == ESP_OK);
    if (e != ESP_OK) s_status.last_error = e;

    e = erase_ns("phx_rtc");
    s_status.cleared_rtc = (e == ESP_OK);
    if (e != ESP_OK) s_status.last_error = e;

    log_lifecycle_event();

    if (s_status.last_error == ESP_OK) {
        s_status.state = PHX_WIPE_DONE;
        ESP_LOGW(TAG, "secure wipe completed; rebooting");
#if __has_include("esp_system.h")
        esp_restart();
#endif
    } else {
        s_status.state = PHX_WIPE_FAILED;
        ESP_LOGE(TAG, "secure wipe partial; error %d", (int)s_status.last_error);
    }
    return s_status.last_error;
}

phx_wipe_status_t phx_secure_wipe_status(void) { return s_status; }

const char *phx_secure_wipe_state_str(phx_wipe_state_t s) {
    switch (s) {
        case PHX_WIPE_IDLE:    return "idle";
        case PHX_WIPE_RUNNING: return "running";
        case PHX_WIPE_DONE:    return "done";
        case PHX_WIPE_FAILED:  return "failed";
        default:               return "unknown";
    }
}
