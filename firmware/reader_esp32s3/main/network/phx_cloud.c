/*
 * Phoenix cloud / MQTT skeleton — clean-room.
 */

#include "phx_cloud.h"

#include <stdio.h>
#include <string.h>

#if __has_include("mqtt_client.h")
#  include "mqtt_client.h"
#  define PHX_CLOUD_HAVE_MQTT 1
#else
#  define PHX_CLOUD_HAVE_MQTT 0
#endif

#include "phx_settings_store.h"

#if PHX_CLOUD_HAVE_MQTT
#include "esp_log.h"
static const char *TAG = "phx_cloud";
#endif

#define KEY_BROKER   "cl_url"
#define KEY_DEVID    "cl_id"
#define KEY_USER     "cl_u"
#define KEY_PASS     "cl_p"

static phx_cloud_state_t       s_state = PHX_CLOUD_STATE_UNINITIALIZED;
static phx_cloud_config_t      s_cfg;
static phx_cloud_message_cb_t  s_msg_cb;
static void                   *s_msg_user;
#if PHX_CLOUD_HAVE_MQTT
static esp_mqtt_client_handle_t s_client;

static void mqtt_event_handler(void *args, esp_event_base_t base,
                               int32_t event_id, void *event_data) {
    (void)args; (void)base;
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
    switch (event_id) {
        case MQTT_EVENT_CONNECTED:
            s_state = PHX_CLOUD_STATE_CONNECTED;
            ESP_LOGI(TAG, "MQTT connected");
            break;
        case MQTT_EVENT_DISCONNECTED:
            s_state = PHX_CLOUD_STATE_DISCONNECTED;
            ESP_LOGI(TAG, "MQTT disconnected");
            break;
        case MQTT_EVENT_DATA:
            if (s_msg_cb && event) {
                char topic[PHX_CLOUD_TOPIC_MAX_LEN];
                int n = event->topic_len < (int)sizeof(topic) - 1
                        ? event->topic_len : (int)sizeof(topic) - 1;
                memcpy(topic, event->topic, n);
                topic[n] = 0;
                s_msg_cb(topic, (const uint8_t *)event->data,
                         (size_t)event->data_len, s_msg_user);
            }
            break;
        case MQTT_EVENT_ERROR:
            s_state = PHX_CLOUD_STATE_ERROR;
            break;
        default:
            break;
    }
}
#endif

esp_err_t phx_cloud_init(const phx_cloud_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    s_cfg = *cfg;
#if PHX_CLOUD_HAVE_MQTT
    esp_mqtt_client_config_t mc = {0};
    mc.broker.address.uri = s_cfg.broker_url;
    mc.credentials.client_id = s_cfg.device_id;
    if (s_cfg.username[0]) mc.credentials.username = s_cfg.username;
    if (s_cfg.password[0]) mc.credentials.authentication.password = s_cfg.password;
    if (s_cfg.keepalive_sec) mc.session.keepalive = s_cfg.keepalive_sec;
    s_client = esp_mqtt_client_init(&mc);
    if (!s_client) return ESP_FAIL;
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    s_state = PHX_CLOUD_STATE_IDLE;
    return ESP_OK;
#else
    s_state = PHX_CLOUD_STATE_IDLE;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_cloud_deinit(void) {
#if PHX_CLOUD_HAVE_MQTT
    if (s_client) {
        esp_mqtt_client_stop(s_client);
        esp_mqtt_client_destroy(s_client);
        s_client = NULL;
    }
#endif
    s_state = PHX_CLOUD_STATE_UNINITIALIZED;
    return ESP_OK;
}

esp_err_t phx_cloud_set_message_callback(phx_cloud_message_cb_t cb, void *user) {
    s_msg_cb = cb;
    s_msg_user = user;
    return ESP_OK;
}

esp_err_t phx_cloud_connect(void) {
#if PHX_CLOUD_HAVE_MQTT
    if (!s_client) return ESP_ERR_INVALID_STATE;
    s_state = PHX_CLOUD_STATE_CONNECTING;
    return esp_mqtt_client_start(s_client);
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_cloud_disconnect(void) {
#if PHX_CLOUD_HAVE_MQTT
    if (!s_client) return ESP_ERR_INVALID_STATE;
    return esp_mqtt_client_stop(s_client);
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

#if PHX_CLOUD_HAVE_MQTT
static int build_topic(char *out, size_t cap, const char *suffix) {
    return snprintf(out, cap, "phx/%s/%s",
                    s_cfg.device_id[0] ? s_cfg.device_id : "unknown",
                    suffix ? suffix : "");
}
#endif

esp_err_t phx_cloud_publish(const char *topic_suffix,
                            const void *payload, size_t len, int qos) {
    if (!topic_suffix) return ESP_ERR_INVALID_ARG;
#if PHX_CLOUD_HAVE_MQTT
    if (!s_client) return ESP_ERR_INVALID_STATE;
    char topic[PHX_CLOUD_TOPIC_MAX_LEN];
    int n = build_topic(topic, sizeof(topic), topic_suffix);
    if (n <= 0 || n >= (int)sizeof(topic)) return ESP_ERR_INVALID_SIZE;
    int msg_id = esp_mqtt_client_publish(s_client, topic,
                                         (const char *)payload, (int)len,
                                         qos, 0);
    return (msg_id < 0) ? ESP_FAIL : ESP_OK;
#else
    (void)payload; (void)len; (void)qos;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_cloud_subscribe(const char *topic_suffix, int qos) {
#if PHX_CLOUD_HAVE_MQTT
    if (!s_client) return ESP_ERR_INVALID_STATE;
    char topic[PHX_CLOUD_TOPIC_MAX_LEN];
    int n = build_topic(topic, sizeof(topic), topic_suffix);
    if (n <= 0 || n >= (int)sizeof(topic)) return ESP_ERR_INVALID_SIZE;
    int msg_id = esp_mqtt_client_subscribe(s_client, topic, qos);
    return (msg_id < 0) ? ESP_FAIL : ESP_OK;
#else
    (void)topic_suffix; (void)qos;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

phx_cloud_state_t phx_cloud_state(void) { return s_state; }

const char *phx_cloud_state_str(phx_cloud_state_t s) {
    switch (s) {
        case PHX_CLOUD_STATE_UNINITIALIZED: return "uninit";
        case PHX_CLOUD_STATE_IDLE:          return "idle";
        case PHX_CLOUD_STATE_CONNECTING:    return "connecting";
        case PHX_CLOUD_STATE_CONNECTED:     return "connected";
        case PHX_CLOUD_STATE_DISCONNECTED:  return "disconnected";
        case PHX_CLOUD_STATE_ERROR:         return "error";
        default:                            return "unknown";
    }
}

esp_err_t phx_cloud_save_config(const phx_cloud_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    esp_err_t e;
    e = phx_settings_set_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_BROKER, cfg->broker_url);
    if (e != ESP_OK) return e;
    e = phx_settings_set_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_DEVID, cfg->device_id);
    if (e != ESP_OK) return e;
    if (cfg->username[0])
        phx_settings_set_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_USER, cfg->username);
    if (cfg->password[0])
        phx_settings_set_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_PASS, cfg->password);
    return ESP_OK;
}

esp_err_t phx_cloud_load_config(phx_cloud_config_t *cfg) {
    if (!cfg) return ESP_ERR_INVALID_ARG;
    memset(cfg, 0, sizeof(*cfg));
    size_t l;
    esp_err_t e = phx_settings_get_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_BROKER,
                                       cfg->broker_url, sizeof(cfg->broker_url), &l);
    if (e != ESP_OK) return e;
    phx_settings_get_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_DEVID,
                         cfg->device_id, sizeof(cfg->device_id), &l);
    phx_settings_get_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_USER,
                         cfg->username, sizeof(cfg->username), &l);
    phx_settings_get_str(PHX_SETTINGS_GROUP_ADVANCED, KEY_PASS,
                         cfg->password, sizeof(cfg->password), &l);
    cfg->keepalive_sec = 60;
    cfg->tls = (strncmp(cfg->broker_url, "mqtts://", 8) == 0);
    return ESP_OK;
}
