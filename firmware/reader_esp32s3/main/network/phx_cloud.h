#pragma once

/*
 * Phoenix cloud / MQTT skeleton — clean-room.
 *
 * Provides a minimal publish/subscribe facade on top of ESP-IDF's
 * mqtt_client. Topics follow a Phoenix-only namespace; the endpoint
 * is configured at runtime via phx_settings_store. No proprietary
 * cloud URLs from the original firmware are carried over.
 *
 * Topic convention:
 *
 *     phx/<device_id>/measurement
 *     phx/<device_id>/audit
 *     phx/<device_id>/fault
 *     phx/<device_id>/heartbeat
 *     phx/<device_id>/commands       (inbound, subscribed)
 *     phx/<device_id>/ota/status
 *
 * Real connection lifecycle is event-driven by the IDF MQTT client;
 * this module wraps that into a small synchronous-looking API.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_CLOUD_DEVICE_ID_MAX_LEN 32u
#define PHX_CLOUD_BROKER_URL_MAX_LEN 128u
#define PHX_CLOUD_TOPIC_MAX_LEN     96u

typedef enum {
    PHX_CLOUD_STATE_UNINITIALIZED = 0,
    PHX_CLOUD_STATE_IDLE,
    PHX_CLOUD_STATE_CONNECTING,
    PHX_CLOUD_STATE_CONNECTED,
    PHX_CLOUD_STATE_DISCONNECTED,
    PHX_CLOUD_STATE_ERROR,
} phx_cloud_state_t;

typedef struct {
    char     broker_url[PHX_CLOUD_BROKER_URL_MAX_LEN]; /* mqtts://host:port */
    char     device_id[PHX_CLOUD_DEVICE_ID_MAX_LEN];
    char     username[PHX_CLOUD_DEVICE_ID_MAX_LEN];
    char     password[PHX_CLOUD_BROKER_URL_MAX_LEN];
    uint16_t keepalive_sec;
    bool     tls;
} phx_cloud_config_t;

typedef void (*phx_cloud_message_cb_t)(const char *topic,
                                       const uint8_t *payload, size_t len,
                                       void *user);

esp_err_t phx_cloud_init(const phx_cloud_config_t *cfg);
esp_err_t phx_cloud_deinit(void);

esp_err_t phx_cloud_set_message_callback(phx_cloud_message_cb_t cb, void *user);

esp_err_t phx_cloud_connect(void);
esp_err_t phx_cloud_disconnect(void);

esp_err_t phx_cloud_publish(const char *topic_suffix,
                            const void *payload, size_t len, int qos);
esp_err_t phx_cloud_subscribe(const char *topic_suffix, int qos);

phx_cloud_state_t phx_cloud_state(void);
const char       *phx_cloud_state_str(phx_cloud_state_t s);

/* Convenience: persist+load cloud config to phx_settings_store. */
esp_err_t phx_cloud_save_config(const phx_cloud_config_t *cfg);
esp_err_t phx_cloud_load_config(phx_cloud_config_t *cfg);

#ifdef __cplusplus
}
#endif
