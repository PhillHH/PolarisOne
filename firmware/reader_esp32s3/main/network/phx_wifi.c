/*
 * Phoenix WiFi manager — clean-room ESP-IDF wrapper skeleton.
 *
 * The full implementation needs esp_wifi.h + esp_netif.h + esp_event.h
 * plus a FreeRTOS event loop. This skeleton:
 *
 *  - registers the public API and state model;
 *  - persists credentials to phx_settings_store (advanced group);
 *  - returns ESP_ERR_NOT_SUPPORTED on platforms without esp_wifi.h so
 *    host tests link.
 *
 * Once Adriano picks a WiFi-enabled hardware variant, the ESP-IDF
 * event handlers go inside this file and the public surface stays the
 * same so envelope handlers don't have to change.
 */

#include "phx_wifi.h"

#include <string.h>

#if __has_include("esp_wifi.h")
#  include "esp_wifi.h"
#  include "esp_event.h"
#  include "esp_netif.h"
#  define PHX_WIFI_HAVE_IDF 1
#else
#  define PHX_WIFI_HAVE_IDF 0
#endif

#include "esp_log.h"
#include "phx_settings_store.h"

static const char *TAG = "phx_wifi";

#define KEY_SSID "wifi_ssid"
#define KEY_PASS "wifi_pass"

static phx_wifi_state_t    s_state = PHX_WIFI_STATE_UNINITIALIZED;
static phx_wifi_scan_cb_t  s_scan_cb;
static void               *s_scan_user;
static phx_wifi_state_cb_t s_state_cb;
static void               *s_state_user;
static char                s_active_ssid[PHX_WIFI_SSID_MAX_LEN + 1];
static int8_t              s_rssi;
static uint8_t             s_channel;
static char                s_ip[16];
static esp_err_t           s_last_error;

static void notify_state(phx_wifi_state_t st, esp_err_t err) {
    s_state = st;
    s_last_error = err;
    if (s_state_cb) s_state_cb(st, err, s_state_user);
}

esp_err_t phx_wifi_init(void) {
    if (s_state != PHX_WIFI_STATE_UNINITIALIZED) return ESP_OK;
#if PHX_WIFI_HAVE_IDF
    esp_err_t e = esp_netif_init();
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return e;
    e = esp_event_loop_create_default();
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return e;
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    e = esp_wifi_init(&cfg);
    if (e != ESP_OK) return e;
    e = esp_wifi_set_mode(WIFI_MODE_STA);
    if (e != ESP_OK) return e;
    e = esp_wifi_start();
    if (e != ESP_OK) return e;
#endif
    notify_state(PHX_WIFI_STATE_IDLE, ESP_OK);
    ESP_LOGI(TAG, "WiFi manager initialized");
    return ESP_OK;
}

esp_err_t phx_wifi_set_state_callback(phx_wifi_state_cb_t cb, void *user) {
    s_state_cb = cb;
    s_state_user = user;
    return ESP_OK;
}

esp_err_t phx_wifi_set_scan_callback(phx_wifi_scan_cb_t cb, void *user) {
    s_scan_cb = cb;
    s_scan_user = user;
    return ESP_OK;
}

esp_err_t phx_wifi_scan_start(void) {
    if (s_state == PHX_WIFI_STATE_UNINITIALIZED) return ESP_ERR_INVALID_STATE;
#if PHX_WIFI_HAVE_IDF
    wifi_scan_config_t cfg = {0};
    esp_err_t e = esp_wifi_scan_start(&cfg, false);
    if (e != ESP_OK) return e;
    s_state = PHX_WIFI_STATE_SCANNING;
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_wifi_scan_stop(void) {
#if PHX_WIFI_HAVE_IDF
    return esp_wifi_scan_stop();
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_wifi_credentials_set(const char *ssid, const char *password) {
    if (!ssid) return ESP_ERR_INVALID_ARG;
    esp_err_t e = phx_settings_set_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_SSID, ssid);
    if (e != ESP_OK) return e;
    if (password) {
        e = phx_settings_set_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_PASS, password);
    } else {
        phx_settings_erase_key(PHX_SETTINGS_GROUP_ADVANCED, KEY_PASS);
    }
    return e;
}

esp_err_t phx_wifi_credentials_clear(void) {
    phx_settings_erase_key(PHX_SETTINGS_GROUP_ADVANCED, KEY_SSID);
    phx_settings_erase_key(PHX_SETTINGS_GROUP_ADVANCED, KEY_PASS);
    return ESP_OK;
}

bool phx_wifi_credentials_present(void) {
    return phx_settings_has(PHX_SETTINGS_GROUP_ADVANCED, KEY_SSID);
}

esp_err_t phx_wifi_connect(void) {
    if (s_state == PHX_WIFI_STATE_UNINITIALIZED) return ESP_ERR_INVALID_STATE;
    if (!phx_wifi_credentials_present()) return ESP_ERR_INVALID_STATE;
#if PHX_WIFI_HAVE_IDF
    char ssid[PHX_WIFI_SSID_MAX_LEN + 1] = {0};
    char pass[PHX_WIFI_PASS_MAX_LEN + 1] = {0};
    size_t l;
    phx_settings_get_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_SSID, ssid, sizeof(ssid), &l);
    phx_settings_get_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_PASS, pass, sizeof(pass), &l);

    wifi_config_t wc = {0};
    strncpy((char *)wc.sta.ssid, ssid, sizeof(wc.sta.ssid) - 1);
    strncpy((char *)wc.sta.password, pass, sizeof(wc.sta.password) - 1);
    esp_err_t e = esp_wifi_set_config(WIFI_IF_STA, &wc);
    if (e != ESP_OK) return e;
    e = esp_wifi_connect();
    if (e != ESP_OK) return e;
    notify_state(PHX_WIFI_STATE_CONNECTING, ESP_OK);
    strncpy(s_active_ssid, ssid, sizeof(s_active_ssid) - 1);
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_wifi_disconnect(void) {
#if PHX_WIFI_HAVE_IDF
    esp_err_t e = esp_wifi_disconnect();
    notify_state(PHX_WIFI_STATE_DISCONNECTED, e);
    return e;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

phx_wifi_status_t phx_wifi_get_status(void) {
    phx_wifi_status_t out = {
        .state = s_state,
        .rssi = s_rssi,
        .channel = s_channel,
        .last_error = s_last_error,
        .have_credentials = phx_wifi_credentials_present(),
    };
    strncpy(out.ssid, s_active_ssid, sizeof(out.ssid) - 1);
    strncpy(out.ip_address, s_ip, sizeof(out.ip_address) - 1);
    return out;
}

const char *phx_wifi_state_str(phx_wifi_state_t s) {
    switch (s) {
        case PHX_WIFI_STATE_UNINITIALIZED: return "uninit";
        case PHX_WIFI_STATE_IDLE:          return "idle";
        case PHX_WIFI_STATE_SCANNING:      return "scanning";
        case PHX_WIFI_STATE_CONNECTING:    return "connecting";
        case PHX_WIFI_STATE_CONNECTED:     return "connected";
        case PHX_WIFI_STATE_FAILED:        return "failed";
        case PHX_WIFI_STATE_DISCONNECTED:  return "disconnected";
        default:                           return "unknown";
    }
}

const char *phx_wifi_auth_str(phx_wifi_auth_t a) {
    switch (a) {
        case PHX_WIFI_AUTH_OPEN:          return "open";
        case PHX_WIFI_AUTH_WEP:           return "wep";
        case PHX_WIFI_AUTH_WPA_PSK:       return "wpa_psk";
        case PHX_WIFI_AUTH_WPA2_PSK:      return "wpa2_psk";
        case PHX_WIFI_AUTH_WPA_WPA2_PSK:  return "wpa_wpa2_psk";
        case PHX_WIFI_AUTH_WPA3_PSK:      return "wpa3_psk";
        default:                          return "unknown";
    }
}
