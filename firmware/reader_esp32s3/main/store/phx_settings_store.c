/*
 * Phoenix settings store — typed key/value store backed by ESP-IDF NVS.
 *
 * Each group lives in its own NVS namespace so that user / QC /
 * advanced settings can be wiped or backed up independently.
 */

#include "phx_settings_store.h"

#include <string.h>

#if __has_include("nvs.h")
#  include "nvs.h"
#  define PHX_SETTINGS_HAVE_NVS 1
#else
#  define PHX_SETTINGS_HAVE_NVS 0
#endif

const char *phx_settings_group_str(phx_settings_group_t g) {
    switch (g) {
        case PHX_SETTINGS_GROUP_USER:     return PHX_SETTINGS_NAMESPACE;
        case PHX_SETTINGS_GROUP_QC:       return PHX_SETTINGS_NAMESPACE_QC;
        case PHX_SETTINGS_GROUP_ADVANCED: return PHX_SETTINGS_NAMESPACE_ADV;
        default:                          return PHX_SETTINGS_NAMESPACE;
    }
}

#if PHX_SETTINGS_HAVE_NVS

static esp_err_t open_rw(phx_settings_group_t g, nvs_handle_t *h) {
    return nvs_open(phx_settings_group_str(g), NVS_READWRITE, h);
}

static esp_err_t open_ro(phx_settings_group_t g, nvs_handle_t *h) {
    return nvs_open(phx_settings_group_str(g), NVS_READONLY, h);
}

esp_err_t phx_settings_set_u8(phx_settings_group_t g, const char *key, uint8_t v) {
    nvs_handle_t h; esp_err_t e = open_rw(g, &h);
    if (e) return e;
    e = nvs_set_u8(h, key, v);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h); return e;
}
esp_err_t phx_settings_set_u16(phx_settings_group_t g, const char *key, uint16_t v) {
    nvs_handle_t h; esp_err_t e = open_rw(g, &h);
    if (e) return e;
    e = nvs_set_u16(h, key, v);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h); return e;
}
esp_err_t phx_settings_set_u32(phx_settings_group_t g, const char *key, uint32_t v) {
    nvs_handle_t h; esp_err_t e = open_rw(g, &h);
    if (e) return e;
    e = nvs_set_u32(h, key, v);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h); return e;
}
esp_err_t phx_settings_set_i64(phx_settings_group_t g, const char *key, int64_t v) {
    nvs_handle_t h; esp_err_t e = open_rw(g, &h);
    if (e) return e;
    e = nvs_set_i64(h, key, v);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h); return e;
}
esp_err_t phx_settings_set_str(phx_settings_group_t g, const char *key, const char *value) {
    if (!value) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h; esp_err_t e = open_rw(g, &h);
    if (e) return e;
    e = nvs_set_str(h, key, value);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h); return e;
}
esp_err_t phx_settings_set_blob(phx_settings_group_t g, const char *key,
                                const void *data, size_t len) {
    if (!data || len == 0) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h; esp_err_t e = open_rw(g, &h);
    if (e) return e;
    e = nvs_set_blob(h, key, data, len);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h); return e;
}

esp_err_t phx_settings_get_u8(phx_settings_group_t g, const char *key, uint8_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h; esp_err_t e = open_ro(g, &h);
    if (e) return e;
    e = nvs_get_u8(h, key, out);
    nvs_close(h); return e;
}
esp_err_t phx_settings_get_u16(phx_settings_group_t g, const char *key, uint16_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h; esp_err_t e = open_ro(g, &h);
    if (e) return e;
    e = nvs_get_u16(h, key, out);
    nvs_close(h); return e;
}
esp_err_t phx_settings_get_u32(phx_settings_group_t g, const char *key, uint32_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h; esp_err_t e = open_ro(g, &h);
    if (e) return e;
    e = nvs_get_u32(h, key, out);
    nvs_close(h); return e;
}
esp_err_t phx_settings_get_i64(phx_settings_group_t g, const char *key, int64_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h; esp_err_t e = open_ro(g, &h);
    if (e) return e;
    e = nvs_get_i64(h, key, out);
    nvs_close(h); return e;
}
esp_err_t phx_settings_get_str(phx_settings_group_t g, const char *key,
                               char *out, size_t cap, size_t *len_out) {
    if (!out || cap == 0) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h; esp_err_t e = open_ro(g, &h);
    if (e) return e;
    size_t need = cap;
    e = nvs_get_str(h, key, out, &need);
    if (e == ESP_OK && len_out) *len_out = need;
    nvs_close(h); return e;
}
esp_err_t phx_settings_get_blob(phx_settings_group_t g, const char *key,
                                void *out, size_t cap, size_t *len_out) {
    if (!out || cap == 0) return ESP_ERR_INVALID_ARG;
    nvs_handle_t h; esp_err_t e = open_ro(g, &h);
    if (e) return e;
    size_t need = cap;
    e = nvs_get_blob(h, key, out, &need);
    if (e == ESP_OK && len_out) *len_out = need;
    nvs_close(h); return e;
}

esp_err_t phx_settings_erase_key(phx_settings_group_t g, const char *key) {
    nvs_handle_t h; esp_err_t e = open_rw(g, &h);
    if (e) return e;
    e = nvs_erase_key(h, key);
    if (e == ESP_OK) nvs_commit(h);
    nvs_close(h);
    return (e == ESP_ERR_NVS_NOT_FOUND) ? ESP_OK : e;
}

esp_err_t phx_settings_erase_group(phx_settings_group_t g) {
    nvs_handle_t h; esp_err_t e = open_rw(g, &h);
    if (e) return e;
    e = nvs_erase_all(h);
    if (e == ESP_OK) nvs_commit(h);
    nvs_close(h);
    return e;
}

bool phx_settings_has(phx_settings_group_t g, const char *key) {
    nvs_handle_t h;
    if (open_ro(g, &h) != ESP_OK) return false;
    /* Probe by trying to fetch as the smallest type. NVS distinguishes
     * types but returns ESP_ERR_NVS_TYPE_MISMATCH when present-as-other
     * type — we treat that as "exists" too. */
    uint8_t v8 = 0;
    esp_err_t e = nvs_get_u8(h, key, &v8);
    nvs_close(h);
    return e == ESP_OK || e == ESP_ERR_NVS_TYPE_MISMATCH;
}

#else  /* PHX_SETTINGS_HAVE_NVS == 0 */

esp_err_t phx_settings_set_u8 (phx_settings_group_t g, const char *k, uint8_t  v) { (void)g;(void)k;(void)v; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_set_u16(phx_settings_group_t g, const char *k, uint16_t v) { (void)g;(void)k;(void)v; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_set_u32(phx_settings_group_t g, const char *k, uint32_t v) { (void)g;(void)k;(void)v; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_set_i64(phx_settings_group_t g, const char *k, int64_t  v) { (void)g;(void)k;(void)v; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_set_str(phx_settings_group_t g, const char *k, const char *v) { (void)g;(void)k;(void)v; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_set_blob(phx_settings_group_t g, const char *k, const void *d, size_t l) { (void)g;(void)k;(void)d;(void)l; return ESP_ERR_NOT_SUPPORTED; }

esp_err_t phx_settings_get_u8 (phx_settings_group_t g, const char *k, uint8_t  *o) { (void)g;(void)k;(void)o; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_get_u16(phx_settings_group_t g, const char *k, uint16_t *o) { (void)g;(void)k;(void)o; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_get_u32(phx_settings_group_t g, const char *k, uint32_t *o) { (void)g;(void)k;(void)o; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_get_i64(phx_settings_group_t g, const char *k, int64_t  *o) { (void)g;(void)k;(void)o; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_get_str(phx_settings_group_t g, const char *k, char *o, size_t c, size_t *l) { (void)g;(void)k;(void)o;(void)c;(void)l; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_get_blob(phx_settings_group_t g, const char *k, void *o, size_t c, size_t *l) { (void)g;(void)k;(void)o;(void)c;(void)l; return ESP_ERR_NOT_SUPPORTED; }

esp_err_t phx_settings_erase_key(phx_settings_group_t g, const char *k) { (void)g;(void)k; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t phx_settings_erase_group(phx_settings_group_t g) { (void)g; return ESP_ERR_NOT_SUPPORTED; }
bool      phx_settings_has(phx_settings_group_t g, const char *k) { (void)g;(void)k; return false; }

#endif
