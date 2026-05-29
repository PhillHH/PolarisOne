#pragma once

/*
 * Polaris One LOT/REF metadata cache policy (clean-room, C-143).
 *
 * The IFU-confirmed behaviour is:
 *   barcode/QR/DataMatrix identifies test + LOT + REF -> metadata/calibration
 *   is imported once -> later runs with the same LOT/REF can work offline.
 *
 * This module is deliberately pure and transport-neutral. It does not perform
 * Wi-Fi/cloud requests and stores no patient data. A host/cloud bridge imports
 * verified metadata; measurement code asks this policy whether a run may
 * proceed, must download metadata, or must be blocked.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "phx_cartridge_metadata.h"
#include "phx_identity.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_META_CACHE_MAX 8u
#define PHX_META_TEST_MAX  32u
#define PHX_META_HINT_MAX  56u
#define PHX_META_STORE_VERSION 1u
#define PHX_META_STORE_RECORD_BYTES 114u
#define PHX_META_STORE_BLOB_BYTES \
    (12u + (PHX_META_CACHE_MAX * PHX_META_STORE_RECORD_BYTES) + 4u)

typedef enum {
    PHX_META_OK = 0,
    PHX_META_ERR_NULL,
    PHX_META_ERR_BAD_IDENTITY,
    PHX_META_ERR_METADATA_INVALID,
    PHX_META_ERR_MISMATCH,
    PHX_META_ERR_FULL,
    PHX_META_ERR_BUFFER_TOO_SMALL,
    PHX_META_ERR_LENGTH,
    PHX_META_ERR_VERSION,
    PHX_META_ERR_CRC,
} phx_meta_status_t;

typedef enum {
    PHX_META_RES_CACHE_HIT = 0,
    PHX_META_RES_CACHE_MISS_NEED_CLOUD,
    PHX_META_RES_UNSUPPORTED_TEST,
    PHX_META_RES_EXPIRED_METADATA,
    PHX_META_RES_INVALID_METADATA,
    PHX_META_RES_IDENTITY_MISMATCH,
} phx_meta_resolution_t;

typedef struct {
    char test[PHX_META_TEST_MAX + 1u];
    char gtin[PHX_ID_GTIN_MAX + 1u];
    char lot[PHX_ID_LOT_MAX + 1u];
    char ref[PHX_ID_REF_MAX + 1u];
} phx_meta_key_t;

typedef struct {
    bool used;
    bool supported;
    phx_meta_key_t key;
    uint32_t metadata_id;
    uint8_t expiration_year;   /* 0 => unknown; otherwise 2000 + value */
    uint8_t expiration_month;  /* 1..12; valid through month end */
    uint32_t imported_at_counter;
} phx_meta_record_t;

typedef struct {
    phx_meta_record_t records[PHX_META_CACHE_MAX];
} phx_meta_cache_t;

typedef struct {
    phx_meta_resolution_t resolution;
    bool can_measure;
    bool needs_cloud;
    int8_t slot;               /* -1 when not backed by a cache record */
    phx_meta_key_t key;
    char hint[PHX_META_HINT_MAX];
} phx_meta_decision_t;

void phx_meta_cache_init(phx_meta_cache_t *cache);

phx_meta_status_t phx_meta_key_from_identity(const phx_identity_t *identity,
                                             const char *test_name,
                                             phx_meta_key_t *out);

phx_meta_status_t phx_meta_cache_import(phx_meta_cache_t *cache,
                                        const phx_identity_t *identity,
                                        const phx_cart_metadata_t *metadata,
                                        const char *test_name,
                                        bool supported,
                                        uint32_t imported_at_counter);

phx_meta_decision_t phx_meta_cache_lookup(const phx_meta_cache_t *cache,
                                          const phx_identity_t *identity,
                                          const char *test_name,
                                          uint16_t current_year,
                                          uint8_t current_month,
                                          uint8_t current_day);

phx_meta_status_t phx_meta_decision_to_json(const phx_meta_decision_t *decision,
                                            char *buf,
                                            size_t cap,
                                            size_t *written_out);

phx_meta_status_t phx_meta_cache_pack(const phx_meta_cache_t *cache,
                                      uint8_t *buf,
                                      size_t cap,
                                      size_t *written_out);

phx_meta_status_t phx_meta_cache_unpack(const uint8_t *buf,
                                        size_t len,
                                        phx_meta_cache_t *cache);

const char *phx_meta_status_str(phx_meta_status_t status);
const char *phx_meta_resolution_str(phx_meta_resolution_t resolution);

#ifdef __cplusplus
}
#endif
