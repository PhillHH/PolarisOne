#pragma once

/*
 * Phoenix OTA update engine — clean-room implementation.
 *
 * State machine and package model follow docs/OTA_FLOW_SPEC.md exactly.
 * No proprietary update code or package layout is carried over from the
 * Igloo S3 update TAR; Phoenix uses its own signed manifest format.
 *
 * Hardware-specific steps (partition writes, signature crypto, display
 * image transfer, reboot) are delegated to a backend struct so the
 * state machine itself is testable host-side and reusable across HW.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_OTA_VERSION_LEN     16
#define PHX_OTA_PRODUCT_LEN     32
#define PHX_OTA_REQ_ID_LEN      32
#define PHX_OTA_JOURNAL_DEPTH   16
#define PHX_OTA_REBOOT_TIMEOUT_MS  180000u
#define PHX_OTA_POLL_INTERVAL_MS     3000u

/* ---------- State machine ---------- */

typedef enum {
    PHX_OTA_IDLE = 0,
    PHX_OTA_CHECKING,
    PHX_OTA_AVAILABLE,
    PHX_OTA_DOWNLOADING,   /* host-side phase, recorded for journal */
    PHX_OTA_UPLOADING,
    PHX_OTA_VERIFYING,
    PHX_OTA_READY_TO_APPLY,
    PHX_OTA_DELAYED,
    PHX_OTA_INSTALLING,
    PHX_OTA_REBOOT_WAIT,
    PHX_OTA_SUCCESS,
    PHX_OTA_ERRORED,
} phx_ota_state_t;

/* Status enum mirrors the host status polling shape in OTA_FLOW_SPEC. */
typedef enum {
    PHX_OTA_STATUS_SUCCESS = 0,
    PHX_OTA_STATUS_PROGRESS,
    PHX_OTA_STATUS_DELAYED,
    PHX_OTA_STATUS_FAIL,
} phx_ota_status_value_t;

typedef enum {
    PHX_OTA_OK = 0,
    PHX_OTA_ERR_INVALID_STATE,
    PHX_OTA_ERR_NULL,
    PHX_OTA_ERR_WRONG_PRODUCT,
    PHX_OTA_ERR_WRONG_HARDWARE,
    PHX_OTA_ERR_DOWNGRADE_REFUSED,
    PHX_OTA_ERR_SIGNATURE_INVALID,
    PHX_OTA_ERR_SHA256_MISMATCH,
    PHX_OTA_ERR_BATTERY_LOW,
    PHX_OTA_ERR_NO_BACKEND,
    PHX_OTA_ERR_WRITE_FAILED,
    PHX_OTA_ERR_DISPLAY_FAILED,
    PHX_OTA_ERR_TIMEOUT,
    PHX_OTA_ERR_BAD_OFFSET,
    PHX_OTA_ERR_TOO_LARGE,
    PHX_OTA_ERR_UNKNOWN_COMPONENT,
} phx_ota_err_t;

typedef enum {
    PHX_OTA_APPLY_NOW = 0,
    PHX_OTA_APPLY_DELAYED = 1,
} phx_ota_apply_mode_t;

typedef enum {
    PHX_OTA_COMP_READER = 0,
    PHX_OTA_COMP_DISPLAY,
    PHX_OTA_COMP_BOOTLOADER,
    PHX_OTA_COMP_PARTITION_TABLE,
    PHX_OTA_COMP_COUNT,
} phx_ota_component_t;

/* ---------- Manifest model ---------- */

typedef struct {
    phx_ota_component_t component;
    uint32_t flash_offset;
    uint32_t image_size;
    uint8_t  sha256[32];
    uint32_t secure_version;
    uint8_t  compression;     /* 0 none, 1 zlib */
    uint8_t  rollback_policy; /* 0 none, 1 on_fail */
    bool     present;
} phx_ota_image_meta_t;

typedef struct {
    uint16_t format_version;
    char     product[PHX_OTA_PRODUCT_LEN];
    uint32_t hardware_mask;
    char     version[PHX_OTA_VERSION_LEN];
    char     min_version[PHX_OTA_VERSION_LEN];
    int64_t  created_at_unix;
    phx_ota_image_meta_t images[PHX_OTA_COMP_COUNT];
} phx_ota_manifest_t;

/* ---------- Journal ---------- */

typedef struct {
    char                 req_id[PHX_OTA_REQ_ID_LEN];
    phx_ota_component_t  component;
    uint32_t             offset;
    uint32_t             bytes_written;
    phx_ota_err_t        last_error;
    uint32_t             ts_ms;
} phx_ota_journal_entry_t;

/* ---------- Backend interface ---------- */

typedef struct {
    phx_ota_err_t (*begin_component)(phx_ota_component_t c,
                                     uint32_t image_size, void *user);
    phx_ota_err_t (*write_chunk)(phx_ota_component_t c, uint32_t offset,
                                 const uint8_t *data, uint32_t len, void *user);
    phx_ota_err_t (*end_component)(phx_ota_component_t c,
                                   const uint8_t expected_sha256[32], void *user);
    phx_ota_err_t (*verify_manifest_signature)(const phx_ota_manifest_t *m,
                                               const uint8_t *signature,
                                               uint32_t signature_len,
                                               void *user);
    phx_ota_err_t (*read_power_state)(uint8_t *battery_pct_out,
                                      bool *charging_out, void *user);
    phx_ota_err_t (*send_display_image)(const uint8_t *data, uint32_t len, void *user);
    phx_ota_err_t (*request_display_reboot)(void *user);
    phx_ota_err_t (*self_reboot)(void *user);
    void *user;
} phx_ota_backend_t;

/* ---------- Public API ---------- */

typedef struct phx_ota phx_ota_t;

phx_ota_t *phx_ota_create(const phx_ota_backend_t *backend,
                          const char *current_version,
                          const char *product_id,
                          uint32_t   hardware_revision);
void       phx_ota_destroy(phx_ota_t *ota);

phx_ota_state_t        phx_ota_state(const phx_ota_t *ota);
phx_ota_status_value_t phx_ota_status(const phx_ota_t *ota);
phx_ota_err_t          phx_ota_last_error(const phx_ota_t *ota);
float                  phx_ota_progress_fraction(const phx_ota_t *ota);

const phx_ota_journal_entry_t *phx_ota_journal(const phx_ota_t *ota,
                                               uint16_t *count_out);

/* Lifecycle transitions matching the OTA_FLOW_SPEC state diagram. */
phx_ota_err_t phx_ota_check_started(phx_ota_t *ota);
phx_ota_err_t phx_ota_mark_available(phx_ota_t *ota,
                                     const phx_ota_manifest_t *available);
phx_ota_err_t phx_ota_mark_no_update(phx_ota_t *ota);

/* Optional production safety step: verify a detached manifest signature before
 * accepting image chunks. Backends with require_signature=true can reject
 * begin_upload unless this has succeeded for the same manifest. */
phx_ota_err_t phx_ota_verify_manifest_signature(phx_ota_t *ota,
                                                const phx_ota_manifest_t *manifest,
                                                const uint8_t *signature,
                                                uint32_t signature_len);

phx_ota_err_t phx_ota_begin_upload(phx_ota_t *ota,
                                   const char *req_id,
                                   const phx_ota_manifest_t *manifest);
phx_ota_err_t phx_ota_feed_chunk(phx_ota_t *ota,
                                 phx_ota_component_t c,
                                 uint32_t offset,
                                 const uint8_t *data,
                                 uint32_t len);
phx_ota_err_t phx_ota_finish_upload(phx_ota_t *ota,
                                    const uint8_t *signature,
                                    uint32_t signature_len);

phx_ota_err_t phx_ota_apply(phx_ota_t *ota, phx_ota_apply_mode_t mode);
phx_ota_err_t phx_ota_trigger_delayed(phx_ota_t *ota);
phx_ota_err_t phx_ota_confirm_reboot_success(phx_ota_t *ota,
                                             const char *new_version);
phx_ota_err_t phx_ota_tick(phx_ota_t *ota, uint32_t now_ms);
phx_ota_err_t phx_ota_abort(phx_ota_t *ota, phx_ota_err_t reason);

/* Diagnostics */
const char *phx_ota_state_str(phx_ota_state_t s);
const char *phx_ota_status_str(phx_ota_status_value_t s);
const char *phx_ota_err_str(phx_ota_err_t e);
const char *phx_ota_component_str(phx_ota_component_t c);

#ifdef __cplusplus
}
#endif
