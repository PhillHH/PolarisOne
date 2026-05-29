/*
 * Polaris One LOT/REF metadata-cache persistence (clean-room, C-147).
 */

#include "phx_metadata_cache_store.h"

#if __has_include("nvs.h")
#  include "nvs.h"
#  define PHX_META_CACHE_HAVE_NVS 1
#else
#  define PHX_META_CACHE_HAVE_NVS 0
#endif

static esp_err_t meta_status_to_esp(phx_meta_status_t status) {
    switch (status) {
        case PHX_META_OK:
            return ESP_OK;
        case PHX_META_ERR_NULL:
        case PHX_META_ERR_METADATA_INVALID:
            return ESP_ERR_INVALID_ARG;
        case PHX_META_ERR_BUFFER_TOO_SMALL:
            return ESP_ERR_NO_MEM;
        case PHX_META_ERR_LENGTH:
            return ESP_ERR_INVALID_SIZE;
        case PHX_META_ERR_VERSION:
            return ESP_ERR_INVALID_VERSION;
        case PHX_META_ERR_CRC:
            return ESP_ERR_INVALID_CRC;
        default:
            return ESP_ERR_INVALID_RESPONSE;
    }
}

esp_err_t phx_metadata_cache_store_save(const phx_meta_cache_t *cache) {
    if (!cache) return ESP_ERR_INVALID_ARG;
    uint8_t blob[PHX_META_STORE_BLOB_BYTES];
    size_t written = 0u;
    phx_meta_status_t st =
        phx_meta_cache_pack(cache, blob, sizeof(blob), &written);
    if (st != PHX_META_OK) return meta_status_to_esp(st);

#if PHX_META_CACHE_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_META_CACHE_STORE_NAMESPACE, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_blob(h, PHX_META_CACHE_STORE_KEY, blob, written);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e;
#else
    (void)written;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_metadata_cache_store_load(phx_meta_cache_t *cache) {
    if (!cache) return ESP_ERR_INVALID_ARG;
#if PHX_META_CACHE_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_META_CACHE_STORE_NAMESPACE, NVS_READONLY, &h);
    if (e != ESP_OK) return e;

    uint8_t blob[PHX_META_STORE_BLOB_BYTES];
    size_t len = sizeof(blob);
    e = nvs_get_blob(h, PHX_META_CACHE_STORE_KEY, blob, &len);
    nvs_close(h);
    if (e != ESP_OK) return e;
    if (len != PHX_META_STORE_BLOB_BYTES) return ESP_ERR_INVALID_SIZE;

    phx_meta_status_t st = phx_meta_cache_unpack(blob, len, cache);
    return meta_status_to_esp(st);
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_metadata_cache_store_erase(void) {
#if PHX_META_CACHE_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_META_CACHE_STORE_NAMESPACE, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_erase_key(h, PHX_META_CACHE_STORE_KEY);
    if (e == ESP_OK || e == ESP_ERR_NVS_NOT_FOUND) {
        esp_err_t commit = nvs_commit(h);
        if (e == ESP_OK && commit != ESP_OK) e = commit;
    }
    nvs_close(h);
    return (e == ESP_ERR_NVS_NOT_FOUND) ? ESP_OK : e;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

bool phx_metadata_cache_store_present(void) {
#if PHX_META_CACHE_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_META_CACHE_STORE_NAMESPACE, NVS_READONLY, &h);
    if (e != ESP_OK) return false;
    size_t len = 0u;
    e = nvs_get_blob(h, PHX_META_CACHE_STORE_KEY, NULL, &len);
    nvs_close(h);
    return e == ESP_OK && len == PHX_META_STORE_BLOB_BYTES;
#else
    return false;
#endif
}
