#pragma once

/*
 * Phoenix boot aggregator — clean-room.
 *
 * Single entry point that wires the optional Phoenix modules into the
 * runtime. The current reader_main.c keeps direct calls for the
 * always-on modules (calibration store, NFC mock, LED engine). Modules
 * that are orphans today get plugged in here:
 *
 *   - phx_rtc                        (RTC + audit timestamping)
 *   - phx_cart_mount                 (cartridge auto-mount polling)
 *   - phx_ota / phx_ota_backend_idf  (OTA state machine + ESP-IDF backend)
 *   - phx_progress                   (progress streaming emitter)
 *   - phx_wifi                       (WiFi manager initialization)
 *   - phx_cloud                      (MQTT — gated on WiFi credentials)
 *   - phx_ble_provision              (gated on missing WiFi creds)
 *   - phx_logs_export                (audit log download endpoint)
 *   - phx_audit_log                  (init + boot-event append)
 *
 * Each section is guarded so it degrades to a warning instead of a
 * fatal error if its underlying subsystem isn't available. After all
 * boot tasks complete, phx_boot_periodic_tick() should be called from
 * the main loop or a dedicated task at ~10 Hz.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

typedef struct phx_ota phx_ota_t;

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool   start_wifi;
    bool   start_ble_provisioning_if_no_creds;
    bool   start_cartridge_polling;
    bool   start_ota_backend;
    bool   install_progress_emitter;     /* prints envelope progress to stdout */
    uint32_t cartridge_poll_ms;
} phx_boot_config_t;

phx_boot_config_t phx_boot_default_config(void);

esp_err_t phx_boot_init(const phx_boot_config_t *cfg);

/* Call at ~10 Hz from the main loop / task; pumps cartridge polling,
 * OTA tick, and any other periodic work the aggregator owns. */
void phx_boot_periodic_tick(uint32_t now_ms);

/* Inspection: what did init actually start? */
typedef struct {
    bool rtc_loaded_from_nvs;
    bool audit_initialized;
    bool cartridge_polling;
    bool ota_backend_installed;
    bool wifi_initialized;
    bool ble_provisioning_active;
    bool cloud_initialized;
} phx_boot_status_t;

phx_boot_status_t phx_boot_status(void);

/* Runtime-owned OTA state machine, or NULL when the OTA backend did not start. */
phx_ota_t *phx_boot_ota(void);

/* Install the WS2812 / SK6812 RMT backend on the provided LED engine
 * if PHX_READER_STATUS_RING_DATA_GPIO is configured (>= 0). Returns
 * ESP_OK on success (backend installed) or ESP_ERR_NOT_FOUND when the
 * GPIO is unset; in both cases the engine continues to function with
 * whatever apply-fn it had before. Safe to call multiple times. */
struct phx_led_engine;
esp_err_t phx_boot_install_led_ring(struct phx_led_engine *engine);

#ifdef __cplusplus
}
#endif
