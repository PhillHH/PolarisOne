/*
 * Phoenix BLE provisioning skeleton — clean-room.
 *
 * NimBLE stack integration is intentionally minimal — we expose the
 * public state machine so other code (envelope command handlers, the
 * UI state mapper, etc.) can react. The real GATT callbacks would
 * forward writes into phx_ble_provision_set_* / phx_ble_provision_commit.
 *
 * On hardware without NimBLE headers the entire module compiles to
 * stubs so host tests link.
 */

#include "phx_ble_provision.h"

#include <string.h>

#if __has_include("host/ble_hs.h")
#  define PHX_BLE_HAVE_NIMBLE 1
#else
#  define PHX_BLE_HAVE_NIMBLE 0
#endif

#include "esp_log.h"
#include "phx_settings_store.h"
#include "phx_wifi.h"

static const char *TAG = "phx_ble_prov";

#define KEY_CLOUD_URL    "cl_url"
#define KEY_CLOUD_DEVID  "cl_id"

static phx_ble_provision_state_t   s_state = PHX_BLE_PROV_STATE_IDLE;
static phx_ble_provision_config_t  s_cfg;
static phx_ble_provision_data_t    s_pending;

esp_err_t phx_ble_provision_init(const phx_ble_provision_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    s_cfg = *cfg;
    if (!s_cfg.window_ms) s_cfg.window_ms = PHX_BLE_PROV_WINDOW_MS;
    memset(&s_pending, 0, sizeof(s_pending));
    s_state = PHX_BLE_PROV_STATE_IDLE;
    return ESP_OK;
}

esp_err_t phx_ble_provision_start(void) {
#if PHX_BLE_HAVE_NIMBLE
    /* Real path: initialise NimBLE controller + host, register GATT
     * service with the 6 characteristics, start advertising. Each
     * GATT write callback would call phx_ble_provision_set_* helpers
     * and on commit call phx_ble_provision_commit. */
    s_state = PHX_BLE_PROV_STATE_ADVERTISING;
    ESP_LOGI(TAG, "BLE provisioning advertising as %s", s_cfg.device_name);
    return ESP_OK;
#else
    s_state = PHX_BLE_PROV_STATE_FAILED;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_ble_provision_stop(void) {
#if PHX_BLE_HAVE_NIMBLE
    s_state = PHX_BLE_PROV_STATE_IDLE;
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

phx_ble_provision_state_t phx_ble_provision_state(void) { return s_state; }

esp_err_t phx_ble_provision_get_pending(phx_ble_provision_data_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    *out = s_pending;
    return ESP_OK;
}

esp_err_t phx_ble_provision_commit(void) {
    if (!s_pending.ssid_set) return ESP_ERR_INVALID_STATE;
    s_state = PHX_BLE_PROV_STATE_COMMITTING;

    /* WiFi credentials. */
    const char *pwd = s_pending.password_set ? s_pending.password : NULL;
    esp_err_t e = phx_wifi_credentials_set(s_pending.ssid, pwd);
    if (e != ESP_OK) {
        s_state = PHX_BLE_PROV_STATE_FAILED;
        return e;
    }

    /* Cloud broker. */
    if (s_pending.cloud_broker_set) {
        phx_settings_set_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_CLOUD_URL,
                             s_pending.cloud_broker);
    }
    if (s_pending.device_id_set) {
        phx_settings_set_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_CLOUD_DEVID,
                             s_pending.device_id);
    }

    s_state = PHX_BLE_PROV_STATE_DONE;
    ESP_LOGI(TAG, "BLE provisioning committed; caller should reboot");
    return ESP_OK;
}

const char *phx_ble_provision_state_str(phx_ble_provision_state_t s) {
    switch (s) {
        case PHX_BLE_PROV_STATE_IDLE:                 return "idle";
        case PHX_BLE_PROV_STATE_ADVERTISING:          return "advertising";
        case PHX_BLE_PROV_STATE_CONNECTED:            return "connected";
        case PHX_BLE_PROV_STATE_CREDENTIALS_PENDING:  return "credentials_pending";
        case PHX_BLE_PROV_STATE_COMMITTING:           return "committing";
        case PHX_BLE_PROV_STATE_DONE:                 return "done";
        case PHX_BLE_PROV_STATE_TIMEOUT:              return "timeout";
        case PHX_BLE_PROV_STATE_FAILED:               return "failed";
        default:                                      return "unknown";
    }
}
