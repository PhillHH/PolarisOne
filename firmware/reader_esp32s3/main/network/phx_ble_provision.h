#pragma once

/*
 * Phoenix BLE provisioning skeleton.
 *
 * Exposes a short-lived BLE GATT server for first-time provisioning:
 * the host (phone or laptop) connects, writes WiFi credentials and
 * cloud broker details, then the device persists them and reboots
 * into normal operation.
 *
 * GATT service layout (UUIDs are random Phoenix-owned values, not
 * carried over from any vendor):
 *
 *   Service 0xFDA0 "phx-provision"
 *     Char 0xFDA1 RW  ssid          (string, up to 32 bytes)
 *     Char 0xFDA2 RW  password      (string, up to 64 bytes; write-only on read)
 *     Char 0xFDA3 RW  cloud_broker  (string, up to 128 bytes)
 *     Char 0xFDA4 RW  device_id     (string, up to 32 bytes)
 *     Char 0xFDA5 R   status        (uint8 enum, phx_ble_provision_state_t)
 *     Char 0xFDA6 W   commit        (uint8 = 1 to persist + reboot)
 *
 * Real GATT registration goes through NimBLE on ESP32-S3; this module
 * exposes the public surface and writes to phx_settings_store.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_BLE_PROV_SERVICE_UUID  0xFDA0
#define PHX_BLE_PROV_WINDOW_MS     (5u * 60u * 1000u) /* 5 minute window */

typedef enum {
    PHX_BLE_PROV_STATE_IDLE = 0,
    PHX_BLE_PROV_STATE_ADVERTISING,
    PHX_BLE_PROV_STATE_CONNECTED,
    PHX_BLE_PROV_STATE_CREDENTIALS_PENDING,
    PHX_BLE_PROV_STATE_COMMITTING,
    PHX_BLE_PROV_STATE_DONE,
    PHX_BLE_PROV_STATE_TIMEOUT,
    PHX_BLE_PROV_STATE_FAILED,
} phx_ble_provision_state_t;

typedef struct {
    char    device_name[16];   /* "phx-xxxx" — last 4 hex of MAC */
    uint32_t window_ms;        /* 0 = use default */
    bool    require_pin;
    uint32_t numeric_pin;      /* if require_pin */
} phx_ble_provision_config_t;

typedef struct {
    char ssid[33];
    char password[65];
    char cloud_broker[129];
    char device_id[33];
    bool ssid_set;
    bool password_set;
    bool cloud_broker_set;
    bool device_id_set;
} phx_ble_provision_data_t;

esp_err_t phx_ble_provision_init(const phx_ble_provision_config_t *cfg);
esp_err_t phx_ble_provision_start(void);
esp_err_t phx_ble_provision_stop(void);

phx_ble_provision_state_t phx_ble_provision_state(void);

/* Inspect the pending provisioning data the BLE client has written. */
esp_err_t phx_ble_provision_get_pending(phx_ble_provision_data_t *out);

/* Called from the GATT write callback (or from tests). Triggers the
 * persist+reboot flow when the "commit" characteristic is written. */
esp_err_t phx_ble_provision_commit(void);

const char *phx_ble_provision_state_str(phx_ble_provision_state_t s);

#ifdef __cplusplus
}
#endif
