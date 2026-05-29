#pragma once

/*
 * Phoenix WiFi manager — clean-room skeleton wrapping the ESP-IDF
 * wifi station API. Exposes a small synchronous-ish facade that the
 * envelope command handlers can call directly:
 *
 *      phx_wifi_init() once at boot
 *      phx_wifi_scan_start() → results delivered via callback
 *      phx_wifi_credentials_set(ssid, pwd)
 *      phx_wifi_connect() → state via callback
 *      phx_wifi_disconnect()
 *      phx_wifi_credentials_clear()
 *      phx_wifi_status() for STATUS / settings
 *
 * Credentials persist via phx_settings_store. No proprietary code or
 * WiFi-stack glue from the original firmware was carried over.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_WIFI_SSID_MAX_LEN  32u
#define PHX_WIFI_PASS_MAX_LEN  64u
#define PHX_WIFI_MAX_SCAN_RESULTS 16u

typedef enum {
    PHX_WIFI_STATE_UNINITIALIZED = 0,
    PHX_WIFI_STATE_IDLE,
    PHX_WIFI_STATE_SCANNING,
    PHX_WIFI_STATE_CONNECTING,
    PHX_WIFI_STATE_CONNECTED,
    PHX_WIFI_STATE_FAILED,
    PHX_WIFI_STATE_DISCONNECTED,
} phx_wifi_state_t;

typedef enum {
    PHX_WIFI_AUTH_OPEN = 0,
    PHX_WIFI_AUTH_WEP,
    PHX_WIFI_AUTH_WPA_PSK,
    PHX_WIFI_AUTH_WPA2_PSK,
    PHX_WIFI_AUTH_WPA_WPA2_PSK,
    PHX_WIFI_AUTH_WPA3_PSK,
    PHX_WIFI_AUTH_UNKNOWN,
} phx_wifi_auth_t;

typedef struct {
    char            ssid[PHX_WIFI_SSID_MAX_LEN + 1];
    uint8_t         bssid[6];
    int8_t          rssi;
    uint8_t         channel;
    phx_wifi_auth_t auth;
} phx_wifi_ap_t;

typedef struct {
    phx_wifi_state_t state;
    char             ssid[PHX_WIFI_SSID_MAX_LEN + 1];
    int8_t           rssi;
    uint8_t          channel;
    char             ip_address[16];  /* dotted-quad string */
    esp_err_t        last_error;
    bool             have_credentials;
} phx_wifi_status_t;

typedef void (*phx_wifi_scan_cb_t)(const phx_wifi_ap_t *aps, uint16_t count, void *user);
typedef void (*phx_wifi_state_cb_t)(phx_wifi_state_t state, esp_err_t err, void *user);

esp_err_t phx_wifi_init(void);
esp_err_t phx_wifi_set_state_callback(phx_wifi_state_cb_t cb, void *user);
esp_err_t phx_wifi_set_scan_callback(phx_wifi_scan_cb_t cb, void *user);

esp_err_t phx_wifi_scan_start(void);
esp_err_t phx_wifi_scan_stop(void);

esp_err_t phx_wifi_credentials_set(const char *ssid, const char *password);
esp_err_t phx_wifi_credentials_clear(void);
bool      phx_wifi_credentials_present(void);

esp_err_t phx_wifi_connect(void);
esp_err_t phx_wifi_disconnect(void);

phx_wifi_status_t phx_wifi_get_status(void);
const char       *phx_wifi_state_str(phx_wifi_state_t s);
const char       *phx_wifi_auth_str(phx_wifi_auth_t a);

#ifdef __cplusplus
}
#endif
