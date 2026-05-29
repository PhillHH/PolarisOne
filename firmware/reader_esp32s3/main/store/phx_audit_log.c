/*
 * Phoenix audit log — clean-room circular event store.
 */

#include "phx_audit_log.h"

#include <stdio.h>
#include <string.h>

#include "phx_rtc.h"

#if __has_include("nvs.h")
#  include "nvs.h"
#  define PHX_AUDIT_HAVE_NVS 1
#else
#  define PHX_AUDIT_HAVE_NVS 0
#endif

#if __has_include("esp_timer.h")
#  include "esp_timer.h"
#endif

static uint32_t s_head_seq;
static uint32_t s_count;

static uint32_t uptime_ms_now(void) {
#if __has_include("esp_timer.h")
    return (uint32_t)(esp_timer_get_time() / 1000);
#else
    return 0;
#endif
}

#if PHX_AUDIT_HAVE_NVS
static void slot_key(uint32_t seq, char out[8]) {
    uint32_t slot = seq % PHX_AUDIT_RING_SIZE;
    snprintf(out, 8, "ev%02u", (unsigned)slot);
}

static esp_err_t load_meta(void) {
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_AUDIT_NAMESPACE, NVS_READONLY, &h);
    if (e != ESP_OK) return e;
    e = nvs_get_u32(h, "head", &s_head_seq);
    if (e != ESP_OK) s_head_seq = 0;
    e = nvs_get_u32(h, "count", &s_count);
    if (e != ESP_OK) s_count = 0;
    nvs_close(h);
    return ESP_OK;
}

#endif

esp_err_t phx_audit_init(void) {
    s_head_seq = 0;
    s_count = 0;
#if PHX_AUDIT_HAVE_NVS
    load_meta();
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_audit_append(phx_audit_kind_t kind,
                           phx_audit_severity_t severity,
                           uint32_t code,
                           const char *detail) {
    phx_audit_event_t ev;
    memset(&ev, 0, sizeof(ev));
    ev.seq = s_head_seq;
    ev.uptime_ms = uptime_ms_now();
    ev.ts_unix = phx_rtc_now_unix();
    ev.kind = kind;
    ev.severity = severity;
    ev.code = code;
    if (detail) {
        strncpy(ev.detail, detail, sizeof(ev.detail) - 1);
    }

#if PHX_AUDIT_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_AUDIT_NAMESPACE, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    char key[8];
    slot_key(s_head_seq, key);
    e = nvs_set_blob(h, key, &ev, sizeof(ev));
    if (e == ESP_OK) {
        s_head_seq++;
        if (s_count < PHX_AUDIT_RING_SIZE) s_count++;
        nvs_set_u32(h, "head", s_head_seq);
        nvs_set_u32(h, "count", s_count);
        nvs_commit(h);
    }
    nvs_close(h);
    return e;
#else
    s_head_seq++;
    if (s_count < PHX_AUDIT_RING_SIZE) s_count++;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_audit_read(uint32_t seq, phx_audit_event_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    if (s_head_seq == 0 || s_count == 0) return ESP_ERR_NOT_FOUND;
    uint32_t oldest = s_head_seq - s_count;
    if (seq < oldest || seq >= s_head_seq) return ESP_ERR_NOT_FOUND;
#if PHX_AUDIT_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_AUDIT_NAMESPACE, NVS_READONLY, &h);
    if (e != ESP_OK) return e;
    char key[8];
    slot_key(seq, key);
    size_t len = sizeof(*out);
    e = nvs_get_blob(h, key, out, &len);
    nvs_close(h);
    if (e == ESP_OK && out->seq != seq) return ESP_ERR_NVS_NOT_FOUND;
    return e;
#else
    (void)seq;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

uint32_t phx_audit_head_seq(void) { return s_head_seq; }
uint32_t phx_audit_count(void)    { return s_count; }

esp_err_t phx_audit_erase_all(void) {
#if PHX_AUDIT_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_AUDIT_NAMESPACE, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_erase_all(h);
    if (e == ESP_OK) nvs_commit(h);
    nvs_close(h);
    s_head_seq = 0;
    s_count = 0;
    return e;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

const char *phx_audit_kind_str(phx_audit_kind_t k) {
    switch (k) {
        case PHX_AUDIT_BOOT:                     return "boot";
        case PHX_AUDIT_SELFTEST:                 return "selftest";
        case PHX_AUDIT_CALIBRATION_START:        return "cal_start";
        case PHX_AUDIT_CALIBRATION_DONE:         return "cal_done";
        case PHX_AUDIT_MEASUREMENT_START:        return "meas_start";
        case PHX_AUDIT_MEASUREMENT_DONE:         return "meas_done";
        case PHX_AUDIT_CARTRIDGE_INSERTED:       return "cart_in";
        case PHX_AUDIT_CARTRIDGE_REMOVED:        return "cart_out";
        case PHX_AUDIT_FIRMWARE_UPDATE_START:    return "fw_start";
        case PHX_AUDIT_FIRMWARE_UPDATE_APPLIED:  return "fw_applied";
        case PHX_AUDIT_FIRMWARE_UPDATE_FAILED:   return "fw_failed";
        case PHX_AUDIT_FAULT:                    return "fault";
        case PHX_AUDIT_SETTING_CHANGED:          return "setting";
        case PHX_AUDIT_QC_PASS:                  return "qc_pass";
        case PHX_AUDIT_QC_FAIL:                  return "qc_fail";
        case PHX_AUDIT_LOW_BATTERY:              return "low_bat";
        case PHX_AUDIT_USER_DEFINED:             return "user";
        default:                                 return "unknown";
    }
}

const char *phx_audit_severity_str(phx_audit_severity_t s) {
    switch (s) {
        case PHX_AUDIT_SEVERITY_INFO:     return "INFO";
        case PHX_AUDIT_SEVERITY_WARNING:  return "WARN";
        case PHX_AUDIT_SEVERITY_ERROR:    return "ERROR";
        case PHX_AUDIT_SEVERITY_CRITICAL: return "CRIT";
        default:                          return "INFO";
    }
}
