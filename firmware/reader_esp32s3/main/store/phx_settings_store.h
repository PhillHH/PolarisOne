#pragma once

/*
 * Phoenix settings store — typed key/value store backed by NVS.
 *
 * Used for user-facing settings (display brightness, language, sound
 * on/off, units, last-known-WiFi-SSID, QC reminder timestamp, etc.)
 * and for advanced settings that admin users may change at runtime.
 *
 * Distinct from the OTA journal (`phx_ota` ring) and the calibration
 * blob (`phx_calibration_store`); those have their own dedicated NVS
 * keys.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_SETTINGS_NAMESPACE       "phx_set"
#define PHX_SETTINGS_NAMESPACE_QC    "phx_qc"
#define PHX_SETTINGS_NAMESPACE_ADV   "phx_adv"
#define PHX_SETTINGS_MAX_VALUE_LEN   256

typedef enum {
    PHX_SETTINGS_GROUP_USER = 0,
    PHX_SETTINGS_GROUP_QC,
    PHX_SETTINGS_GROUP_ADVANCED,
} phx_settings_group_t;

esp_err_t phx_settings_set_u8 (phx_settings_group_t g, const char *key, uint8_t  v);
esp_err_t phx_settings_set_u16(phx_settings_group_t g, const char *key, uint16_t v);
esp_err_t phx_settings_set_u32(phx_settings_group_t g, const char *key, uint32_t v);
esp_err_t phx_settings_set_i64(phx_settings_group_t g, const char *key, int64_t  v);
esp_err_t phx_settings_set_str(phx_settings_group_t g, const char *key, const char *value);
esp_err_t phx_settings_set_blob(phx_settings_group_t g, const char *key,
                                const void *data, size_t len);

esp_err_t phx_settings_get_u8 (phx_settings_group_t g, const char *key, uint8_t  *out);
esp_err_t phx_settings_get_u16(phx_settings_group_t g, const char *key, uint16_t *out);
esp_err_t phx_settings_get_u32(phx_settings_group_t g, const char *key, uint32_t *out);
esp_err_t phx_settings_get_i64(phx_settings_group_t g, const char *key, int64_t  *out);
esp_err_t phx_settings_get_str(phx_settings_group_t g, const char *key,
                               char *out, size_t cap, size_t *len_out);
esp_err_t phx_settings_get_blob(phx_settings_group_t g, const char *key,
                                void *out, size_t cap, size_t *len_out);

esp_err_t phx_settings_erase_key(phx_settings_group_t g, const char *key);
esp_err_t phx_settings_erase_group(phx_settings_group_t g);

bool      phx_settings_has(phx_settings_group_t g, const char *key);
const char *phx_settings_group_str(phx_settings_group_t g);

#ifdef __cplusplus
}
#endif
