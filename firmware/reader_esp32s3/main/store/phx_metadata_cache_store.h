#pragma once

/*
 * Polaris One LOT/REF metadata-cache persistence (clean-room, C-147).
 *
 * Stores the patient-data-free phx_metadata_cache blob from C-146 in NVS so
 * verified LOT/REF metadata survives reboot and OTA. The blob format itself is
 * owned by phx_metadata_cache.{h,c}: fixed-size, versioned, little-endian and
 * CRC32 protected.
 */

#include <stdbool.h>

#include "esp_err.h"
#include "phx_metadata_cache.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_META_CACHE_STORE_NAMESPACE "phx_meta"
#define PHX_META_CACHE_STORE_KEY       "cache"

esp_err_t phx_metadata_cache_store_save(const phx_meta_cache_t *cache);
esp_err_t phx_metadata_cache_store_load(phx_meta_cache_t *cache);
esp_err_t phx_metadata_cache_store_erase(void);

bool      phx_metadata_cache_store_present(void);

#ifdef __cplusplus
}
#endif
