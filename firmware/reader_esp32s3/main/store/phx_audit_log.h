#pragma once

/*
 * Phoenix audit log — clean-room circular event store.
 *
 * Persists structured events to NVS so that QC, calibration, OTA, and
 * fault events survive reboots and can be exported for audit / IVDR
 * post-market surveillance.
 *
 * Storage layout:
 *
 *   NVS namespace "phx_log"
 *   key "head"  uint32_t  monotonically increasing write index
 *   key "evNN"  blob      packed phx_audit_event_t (NN = 00..PHX_AUDIT_RING-1)
 *
 * Events are written round-robin (ring buffer). Reader callers walk
 * from (head - count) up to head and decode each blob.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_AUDIT_NAMESPACE   "phx_log"
#define PHX_AUDIT_RING_SIZE   64u
#define PHX_AUDIT_DETAIL_LEN  64u

typedef enum {
    PHX_AUDIT_BOOT = 0,
    PHX_AUDIT_SELFTEST,
    PHX_AUDIT_CALIBRATION_START,
    PHX_AUDIT_CALIBRATION_DONE,
    PHX_AUDIT_MEASUREMENT_START,
    PHX_AUDIT_MEASUREMENT_DONE,
    PHX_AUDIT_CARTRIDGE_INSERTED,
    PHX_AUDIT_CARTRIDGE_REMOVED,
    PHX_AUDIT_FIRMWARE_UPDATE_START,
    PHX_AUDIT_FIRMWARE_UPDATE_APPLIED,
    PHX_AUDIT_FIRMWARE_UPDATE_FAILED,
    PHX_AUDIT_FAULT,
    PHX_AUDIT_SETTING_CHANGED,
    PHX_AUDIT_QC_PASS,
    PHX_AUDIT_QC_FAIL,
    PHX_AUDIT_LOW_BATTERY,
    PHX_AUDIT_USER_DEFINED,
} phx_audit_kind_t;

typedef enum {
    PHX_AUDIT_SEVERITY_INFO = 0,
    PHX_AUDIT_SEVERITY_WARNING,
    PHX_AUDIT_SEVERITY_ERROR,
    PHX_AUDIT_SEVERITY_CRITICAL,
} phx_audit_severity_t;

typedef struct {
    uint32_t              seq;
    int64_t               ts_unix;       /* 0 if RTC not set */
    uint32_t              uptime_ms;
    phx_audit_kind_t      kind;
    phx_audit_severity_t  severity;
    uint32_t              code;          /* application-specific subcode */
    char                  detail[PHX_AUDIT_DETAIL_LEN];
} phx_audit_event_t;

esp_err_t phx_audit_init(void);
esp_err_t phx_audit_append(phx_audit_kind_t kind,
                           phx_audit_severity_t severity,
                           uint32_t code,
                           const char *detail);

esp_err_t phx_audit_read(uint32_t seq, phx_audit_event_t *out);
uint32_t  phx_audit_head_seq(void);
uint32_t  phx_audit_count(void);

esp_err_t phx_audit_erase_all(void);

const char *phx_audit_kind_str(phx_audit_kind_t k);
const char *phx_audit_severity_str(phx_audit_severity_t s);

#ifdef __cplusplus
}
#endif
