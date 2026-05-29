#pragma once

/*
 * Phoenix end-of-life / decommissioning secure wipe.
 *
 * When a reader is decommissioned (sold, returned, retired), all
 * patient-related and operator data must be erased. This module
 * orchestrates the wipe:
 *
 *   - Erase all NVS partitions used by Phoenix (phx_log, phx_set,
 *     phx_qc, phx_adv, phoenix, phx_rtc)
 *   - Overwrite the audit log slot region with 0xFF (NVS-erased)
 *   - Clear cached secrets (cloud credentials, WiFi credentials)
 *   - Reset to factory calibration default
 *   - Log a final "device wiped" audit entry (saved in a special
 *     read-only namespace) before reboot
 *
 * The operation is gated behind a confirmation token to prevent
 * accidental triggering.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_SECURE_WIPE_TOKEN "PHX_WIPE_CONFIRM_V1"

typedef enum {
    PHX_WIPE_IDLE = 0,
    PHX_WIPE_RUNNING,
    PHX_WIPE_DONE,
    PHX_WIPE_FAILED,
} phx_wipe_state_t;

typedef struct {
    phx_wipe_state_t state;
    bool             cleared_audit_log;
    bool             cleared_settings;
    bool             cleared_calibration;
    bool             cleared_rtc;
    bool             cleared_wifi;
    bool             cleared_cloud;
    bool             cleared_ble;
    esp_err_t        last_error;
} phx_wipe_status_t;

/* Begin secure wipe. Requires token == PHX_SECURE_WIPE_TOKEN. On
 * success the reader logs the wipe event in the protected
 * "phx_lifecycle" namespace, then triggers a reboot. */
esp_err_t phx_secure_wipe_begin(const char *token);

phx_wipe_status_t phx_secure_wipe_status(void);
const char       *phx_secure_wipe_state_str(phx_wipe_state_t s);

#ifdef __cplusplus
}
#endif
