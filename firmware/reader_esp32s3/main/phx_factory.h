#pragma once

/*
 * Phoenix factory / production test sequence.
 *
 * Orchestrates the end-of-line test that runs once on a freshly
 * built reader. Steps include:
 *
 *   1.  Boot integrity (boot reason, firmware version, calibration store)
 *   2.  Probe all I2C devices (battery, NFC, touch)
 *   3.  Probe SCCB camera (chip ID = OV9281)
 *   4.  Cycle LED ring through all status colors
 *   5.  Pulse each measurement LED channel
 *   6.  Display test pattern (white, black, RGB bars)
 *   7.  Touch test (operator taps 4 corners)
 *   8.  Camera self-capture against the calibration adapter
 *   9.  Cartridge metadata round-trip via NFC mock
 *  10.  Battery charge state verification
 *  11.  Write factory calibration values
 *  12.  Final pass/fail logging to audit
 *
 * Each step has a pass/fail flag and a measured value. Results are
 * persisted via phx_audit_log and exported via phx_logs_export.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_FACTORY_STEP_NAME_MAX 32

typedef enum {
    PHX_FACTORY_STATE_IDLE = 0,
    PHX_FACTORY_STATE_RUNNING,
    PHX_FACTORY_STATE_PASSED,
    PHX_FACTORY_STATE_FAILED,
    PHX_FACTORY_STATE_ABORTED,
} phx_factory_state_t;

typedef enum {
    PHX_FACTORY_STEP_PENDING = 0,
    PHX_FACTORY_STEP_PASS,
    PHX_FACTORY_STEP_FAIL,
    PHX_FACTORY_STEP_SKIP,
} phx_factory_step_result_t;

typedef struct {
    char                       name[PHX_FACTORY_STEP_NAME_MAX];
    phx_factory_step_result_t  result;
    int32_t                    measured;     /* optional numeric */
    uint32_t                   error_code;
} phx_factory_step_t;

typedef struct {
    phx_factory_state_t state;
    uint8_t             total_steps;
    uint8_t             current_step;
    uint8_t             passed;
    uint8_t             failed;
    uint32_t            started_ms;
    uint32_t            duration_ms;
    phx_factory_step_t  steps[16];
} phx_factory_status_t;

typedef void (*phx_factory_event_cb_t)(const phx_factory_status_t *status,
                                       const phx_factory_step_t *current_step,
                                       void *user);

esp_err_t phx_factory_init(void);
esp_err_t phx_factory_set_callback(phx_factory_event_cb_t cb, void *user);

/* Begin the sequence asynchronously; phx_factory_tick advances it. */
esp_err_t phx_factory_start(void);
esp_err_t phx_factory_abort(void);

esp_err_t phx_factory_tick(uint32_t now_ms);

phx_factory_status_t phx_factory_status(void);
const char *phx_factory_state_str(phx_factory_state_t s);
const char *phx_factory_step_result_str(phx_factory_step_result_t r);

#ifdef __cplusplus
}
#endif
