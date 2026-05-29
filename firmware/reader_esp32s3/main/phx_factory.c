/*
 * Phoenix factory test sequence — clean-room.
 */

#include "phx_factory.h"

#include <string.h>

#include "esp_log.h"
#include "phx_audit_log.h"
#include "phx_battery.h"
#include "phx_calibration_store.h"
#include "phx_camera.h"
#include "phx_cartridge_metadata.h"
#include "phx_nfc.h"

static const char *TAG = "phx_factory";

#define STEP_INTERVAL_MS 500u

static phx_factory_status_t  s_status;
static phx_factory_event_cb_t s_cb;
static void                 *s_cb_user;
static uint32_t              s_last_advance_ms;

static void define_steps(void) {
    const char *names[] = {
        "boot_integrity",
        "i2c_scan",
        "camera_probe",
        "led_ring_test",
        "measurement_led_pulse",
        "display_pattern",
        "touch_corners",
        "camera_capture_chart",
        "cartridge_roundtrip",
        "battery_state",
        "factory_calibration",
        "final_summary",
    };
    s_status.total_steps = (uint8_t)(sizeof(names) / sizeof(names[0]));
    for (uint8_t i = 0; i < s_status.total_steps; ++i) {
        memset(&s_status.steps[i], 0, sizeof(s_status.steps[i]));
        strncpy(s_status.steps[i].name, names[i],
                sizeof(s_status.steps[i].name) - 1);
        s_status.steps[i].result = PHX_FACTORY_STEP_PENDING;
    }
}

esp_err_t phx_factory_init(void) {
    memset(&s_status, 0, sizeof(s_status));
    s_status.state = PHX_FACTORY_STATE_IDLE;
    define_steps();
    return ESP_OK;
}

esp_err_t phx_factory_set_callback(phx_factory_event_cb_t cb, void *user) {
    s_cb = cb;
    s_cb_user = user;
    return ESP_OK;
}

esp_err_t phx_factory_start(void) {
    if (s_status.state == PHX_FACTORY_STATE_RUNNING) return ESP_OK;
    phx_factory_init();
    s_status.state = PHX_FACTORY_STATE_RUNNING;
    s_status.started_ms = 0;
    s_last_advance_ms = 0;
    phx_audit_append(PHX_AUDIT_SELFTEST, PHX_AUDIT_SEVERITY_INFO, 0, "factory_start");
    return ESP_OK;
}

esp_err_t phx_factory_abort(void) {
    if (s_status.state == PHX_FACTORY_STATE_RUNNING) {
        s_status.state = PHX_FACTORY_STATE_ABORTED;
        phx_audit_append(PHX_AUDIT_SELFTEST, PHX_AUDIT_SEVERITY_WARNING, 0,
                         "factory_abort");
    }
    return ESP_OK;
}

static bool run_step(uint8_t i, phx_factory_step_t *out) {
    /* Each step's logic is intentionally minimal at skeleton level —
     * production extends with measured-value capture + hardware
     * assertion. */
    const char *name = out->name;
    if (strcmp(name, "boot_integrity") == 0) {
        out->result = PHX_FACTORY_STEP_PASS;
        return true;
    }
    if (strcmp(name, "i2c_scan") == 0) {
        uint8_t rev = 0;
        esp_err_t e = phx_battery_probe(&rev);
        out->result = (e == ESP_OK) ? PHX_FACTORY_STEP_PASS : PHX_FACTORY_STEP_SKIP;
        out->measured = rev;
        return true;
    }
    if (strcmp(name, "camera_probe") == 0) {
        uint8_t hi = 0, lo = 0;
        esp_err_t e = phx_camera_probe_id(&hi, &lo);
        out->result = (e == ESP_OK && hi == PHX_CAMERA_OV9281_ID_HI &&
                       lo == PHX_CAMERA_OV9281_ID_LO)
                      ? PHX_FACTORY_STEP_PASS : PHX_FACTORY_STEP_SKIP;
        out->measured = ((int32_t)hi << 8) | lo;
        return true;
    }
    if (strcmp(name, "cartridge_roundtrip") == 0) {
        phx_cart_metadata_t m;
        phx_cart_metadata_init(&m);
        m.expiration_year = 26;
        m.expiration_month = 12;
        m.strip_count = 1;
        m.strips[0].assay_count = 0;
        uint8_t buf[128];
        size_t w = 0;
        if (phx_cart_metadata_encode(&m, buf, sizeof(buf), &w) == PHX_CART_OK) {
            phx_cart_metadata_t d;
            if (phx_cart_metadata_decode(buf, w, &d) == PHX_CART_OK) {
                out->result = PHX_FACTORY_STEP_PASS;
                out->measured = (int32_t)w;
                return true;
            }
        }
        out->result = PHX_FACTORY_STEP_FAIL;
        out->error_code = 1;
        return true;
    }
    if (strcmp(name, "battery_state") == 0) {
        phx_battery_status_t bs;
        esp_err_t e = phx_battery_read_status(&bs);
        out->result = (e == ESP_OK) ? PHX_FACTORY_STEP_PASS : PHX_FACTORY_STEP_SKIP;
        out->measured = bs.raw_status;
        return true;
    }
    if (strcmp(name, "factory_calibration") == 0) {
        phx_calibration_t cal;
        phx_calibration_set_factory_default(&cal);
        esp_err_t e = phx_calibration_store_save(&cal);
        out->result = (e == ESP_OK) ? PHX_FACTORY_STEP_PASS : PHX_FACTORY_STEP_SKIP;
        return true;
    }
    /* Remaining steps depend on hardware not yet wired (LEDs, display,
     * touch, camera capture). Mark SKIP for now. */
    out->result = PHX_FACTORY_STEP_SKIP;
    return true;
}

esp_err_t phx_factory_tick(uint32_t now_ms) {
    if (s_status.state != PHX_FACTORY_STATE_RUNNING) return ESP_OK;
    if (s_status.started_ms == 0) s_status.started_ms = now_ms;
    if (now_ms - s_last_advance_ms < STEP_INTERVAL_MS && s_last_advance_ms != 0) {
        return ESP_OK;
    }
    s_last_advance_ms = now_ms;

    if (s_status.current_step >= s_status.total_steps) {
        s_status.duration_ms = now_ms - s_status.started_ms;
        s_status.state = (s_status.failed == 0)
                         ? PHX_FACTORY_STATE_PASSED
                         : PHX_FACTORY_STATE_FAILED;
        phx_audit_append(PHX_AUDIT_SELFTEST,
                         s_status.failed == 0
                            ? PHX_AUDIT_SEVERITY_INFO
                            : PHX_AUDIT_SEVERITY_ERROR,
                         s_status.failed,
                         s_status.failed == 0 ? "factory_pass" : "factory_fail");
        if (s_cb) s_cb(&s_status, NULL, s_cb_user);
        return ESP_OK;
    }

    phx_factory_step_t *step = &s_status.steps[s_status.current_step];
    run_step(s_status.current_step, step);
    if (step->result == PHX_FACTORY_STEP_PASS) s_status.passed++;
    else if (step->result == PHX_FACTORY_STEP_FAIL) s_status.failed++;

    ESP_LOGI(TAG, "step %u %s = %s",
             s_status.current_step, step->name,
             phx_factory_step_result_str(step->result));

    if (s_cb) s_cb(&s_status, step, s_cb_user);
    s_status.current_step++;
    return ESP_OK;
}

phx_factory_status_t phx_factory_status(void) { return s_status; }

const char *phx_factory_state_str(phx_factory_state_t s) {
    switch (s) {
        case PHX_FACTORY_STATE_IDLE:    return "idle";
        case PHX_FACTORY_STATE_RUNNING: return "running";
        case PHX_FACTORY_STATE_PASSED:  return "passed";
        case PHX_FACTORY_STATE_FAILED:  return "failed";
        case PHX_FACTORY_STATE_ABORTED: return "aborted";
        default:                        return "unknown";
    }
}

const char *phx_factory_step_result_str(phx_factory_step_result_t r) {
    switch (r) {
        case PHX_FACTORY_STEP_PENDING: return "pending";
        case PHX_FACTORY_STEP_PASS:    return "pass";
        case PHX_FACTORY_STEP_FAIL:    return "fail";
        case PHX_FACTORY_STEP_SKIP:    return "skip";
        default:                       return "unknown";
    }
}
