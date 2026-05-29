#include "phx_metadata_cache.h"

#include <stdio.h>
#include <string.h>

static void copy_text(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0u) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0u;
    for (; src[i] && i + 1u < cap; ++i) dst[i] = src[i];
    dst[i] = '\0';
}

static bool empty(const char *s) {
    return !s || s[0] == '\0';
}

static bool same_text(const char *a, const char *b) {
    return strcmp(a ? a : "", b ? b : "") == 0;
}

void phx_meta_cache_init(phx_meta_cache_t *cache) {
    if (!cache) return;
    memset(cache, 0, sizeof(*cache));
}

phx_meta_status_t phx_meta_key_from_identity(const phx_identity_t *identity,
                                             const char *test_name,
                                             phx_meta_key_t *out) {
    if (!identity || !test_name || !out) return PHX_META_ERR_NULL;
    memset(out, 0, sizeof(*out));
    if (identity->role != PHX_ID_ROLE_CARTRIDGE ||
        empty(test_name) || empty(identity->lot) || empty(identity->ref)) {
        return PHX_META_ERR_BAD_IDENTITY;
    }
    copy_text(out->test, sizeof(out->test), test_name);
    copy_text(out->gtin, sizeof(out->gtin), identity->gtin);
    copy_text(out->lot, sizeof(out->lot), identity->lot);
    copy_text(out->ref, sizeof(out->ref), identity->ref);
    return PHX_META_OK;
}

static bool key_equal(const phx_meta_key_t *a, const phx_meta_key_t *b) {
    return same_text(a->test, b->test) &&
           same_text(a->lot, b->lot) &&
           same_text(a->ref, b->ref) &&
           same_text(a->gtin, b->gtin);
}

static int find_slot(const phx_meta_cache_t *cache, const phx_meta_key_t *key) {
    if (!cache || !key) return -1;
    for (uint8_t i = 0u; i < PHX_META_CACHE_MAX; ++i) {
        if (cache->records[i].used && key_equal(&cache->records[i].key, key)) {
            return (int)i;
        }
    }
    return -1;
}

static int first_free_slot(const phx_meta_cache_t *cache) {
    if (!cache) return -1;
    for (uint8_t i = 0u; i < PHX_META_CACHE_MAX; ++i) {
        if (!cache->records[i].used) return (int)i;
    }
    return -1;
}

static bool month_expired(uint8_t exp_year,
                          uint8_t exp_month,
                          uint16_t current_year,
                          uint8_t current_month) {
    if (exp_year == 0u || exp_month < 1u || exp_month > 12u) return false;
    if (current_year == 0u || current_month < 1u || current_month > 12u) return false;
    uint16_t full_exp_year = (uint16_t)(2000u + exp_year);
    if (current_year > full_exp_year) return true;
    if (current_year < full_exp_year) return false;
    return current_month > exp_month;
}

phx_meta_status_t phx_meta_cache_import(phx_meta_cache_t *cache,
                                        const phx_identity_t *identity,
                                        const phx_cart_metadata_t *metadata,
                                        const char *test_name,
                                        bool supported,
                                        uint32_t imported_at_counter) {
    if (!cache || !identity || !metadata || !test_name) return PHX_META_ERR_NULL;

    phx_meta_key_t key;
    phx_meta_status_t st = phx_meta_key_from_identity(identity, test_name, &key);
    if (st != PHX_META_OK) return st;

    if (empty(metadata->lot) || empty(metadata->ref_number) ||
        metadata->expiration_month > 12u) {
        return PHX_META_ERR_METADATA_INVALID;
    }
    if (!same_text(identity->lot, metadata->lot) ||
        !same_text(identity->ref, metadata->ref_number)) {
        return PHX_META_ERR_MISMATCH;
    }

    int slot = find_slot(cache, &key);
    if (slot < 0) slot = first_free_slot(cache);
    if (slot < 0) return PHX_META_ERR_FULL;

    phx_meta_record_t *rec = &cache->records[slot];
    memset(rec, 0, sizeof(*rec));
    rec->used = true;
    rec->supported = supported;
    rec->key = key;
    rec->metadata_id = metadata->metadata_id;
    rec->expiration_year = metadata->expiration_year;
    rec->expiration_month = metadata->expiration_month;
    rec->imported_at_counter = imported_at_counter;
    return PHX_META_OK;
}

static phx_meta_decision_t make_decision(phx_meta_resolution_t res,
                                         const phx_meta_key_t *key,
                                         int slot) {
    phx_meta_decision_t d;
    memset(&d, 0, sizeof(d));
    d.resolution = res;
    d.slot = (int8_t)slot;
    if (key) d.key = *key;
    switch (res) {
        case PHX_META_RES_CACHE_HIT:
            d.can_measure = true;
            d.needs_cloud = false;
            copy_text(d.hint, sizeof(d.hint), "metadata ready");
            break;
        case PHX_META_RES_CACHE_MISS_NEED_CLOUD:
            d.needs_cloud = true;
            copy_text(d.hint, sizeof(d.hint), "download metadata for LOT/REF");
            break;
        case PHX_META_RES_UNSUPPORTED_TEST:
            copy_text(d.hint, sizeof(d.hint), "unsupported test");
            break;
        case PHX_META_RES_EXPIRED_METADATA:
            copy_text(d.hint, sizeof(d.hint), "metadata expired");
            break;
        case PHX_META_RES_IDENTITY_MISMATCH:
            copy_text(d.hint, sizeof(d.hint), "identity metadata mismatch");
            break;
        case PHX_META_RES_INVALID_METADATA:
        default:
            copy_text(d.hint, sizeof(d.hint), "invalid metadata identity");
            break;
    }
    return d;
}

phx_meta_decision_t phx_meta_cache_lookup(const phx_meta_cache_t *cache,
                                          const phx_identity_t *identity,
                                          const char *test_name,
                                          uint16_t current_year,
                                          uint8_t current_month,
                                          uint8_t current_day) {
    (void)current_day;
    if (!cache || !identity || !test_name) {
        return make_decision(PHX_META_RES_INVALID_METADATA, NULL, -1);
    }

    phx_meta_key_t key;
    phx_meta_status_t st = phx_meta_key_from_identity(identity, test_name, &key);
    if (st != PHX_META_OK) {
        return make_decision(PHX_META_RES_INVALID_METADATA, NULL, -1);
    }

    int slot = find_slot(cache, &key);
    if (slot < 0) {
        return make_decision(PHX_META_RES_CACHE_MISS_NEED_CLOUD, &key, -1);
    }

    const phx_meta_record_t *rec = &cache->records[slot];
    if (!same_text(rec->key.lot, identity->lot) ||
        !same_text(rec->key.ref, identity->ref)) {
        return make_decision(PHX_META_RES_IDENTITY_MISMATCH, &key, slot);
    }
    if (!rec->supported) {
        return make_decision(PHX_META_RES_UNSUPPORTED_TEST, &key, slot);
    }
    if (month_expired(rec->expiration_year, rec->expiration_month,
                      current_year, current_month)) {
        return make_decision(PHX_META_RES_EXPIRED_METADATA, &key, slot);
    }
    return make_decision(PHX_META_RES_CACHE_HIT, &key, slot);
}

static size_t json_escape(const char *src, char *dst, size_t cap) {
    size_t need = 0u;
    if (!src) src = "";
    for (size_t i = 0u; src[i]; ++i) {
        unsigned char c = (unsigned char)src[i];
        const char *esc = NULL;
        char tmp[7];
        if (c == '"' || c == '\\') {
            tmp[0] = '\\';
            tmp[1] = (char)c;
            tmp[2] = '\0';
            esc = tmp;
        } else if (c < 0x20u) {
            snprintf(tmp, sizeof(tmp), "\\u%04x", (unsigned)c);
            esc = tmp;
        }
        if (esc) {
            for (size_t j = 0u; esc[j]; ++j) {
                if (dst && need + 1u < cap) dst[need] = esc[j];
                ++need;
            }
        } else {
            if (dst && need + 1u < cap) dst[need] = (char)c;
            ++need;
        }
    }
    if (dst && cap > 0u) dst[(need < cap) ? need : cap - 1u] = '\0';
    return need;
}

phx_meta_status_t phx_meta_decision_to_json(const phx_meta_decision_t *decision,
                                            char *buf,
                                            size_t cap,
                                            size_t *written_out) {
    if (written_out) *written_out = 0u;
    if (!decision || !buf || cap == 0u) return PHX_META_ERR_NULL;

    char test[PHX_META_TEST_MAX * 6u + 1u];
    char gtin[PHX_ID_GTIN_MAX * 6u + 1u];
    char lot[PHX_ID_LOT_MAX * 6u + 1u];
    char ref[PHX_ID_REF_MAX * 6u + 1u];
    char hint[PHX_META_HINT_MAX * 6u + 1u];
    (void)json_escape(decision->key.test, test, sizeof(test));
    (void)json_escape(decision->key.gtin, gtin, sizeof(gtin));
    (void)json_escape(decision->key.lot, lot, sizeof(lot));
    (void)json_escape(decision->key.ref, ref, sizeof(ref));
    (void)json_escape(decision->hint, hint, sizeof(hint));

    int n = snprintf(buf, cap,
        "{\"resolution\":\"%s\",\"canMeasure\":%s,\"needsCloud\":%s,"
        "\"slot\":%d,\"key\":{\"test\":\"%s\",\"gtin\":\"%s\","
        "\"lot\":\"%s\",\"ref\":\"%s\"},\"hint\":\"%s\"}",
        phx_meta_resolution_str(decision->resolution),
        decision->can_measure ? "true" : "false",
        decision->needs_cloud ? "true" : "false",
        (int)decision->slot,
        test, gtin, lot, ref, hint);
    if (n < 0) return PHX_META_ERR_METADATA_INVALID;
    if ((size_t)n >= cap) return PHX_META_ERR_BUFFER_TOO_SMALL;
    if (written_out) *written_out = (size_t)n;
    return PHX_META_OK;
}

const char *phx_meta_status_str(phx_meta_status_t status) {
    switch (status) {
        case PHX_META_OK: return "ok";
        case PHX_META_ERR_NULL: return "null";
        case PHX_META_ERR_BAD_IDENTITY: return "bad_identity";
        case PHX_META_ERR_METADATA_INVALID: return "metadata_invalid";
        case PHX_META_ERR_MISMATCH: return "mismatch";
        case PHX_META_ERR_FULL: return "full";
        case PHX_META_ERR_BUFFER_TOO_SMALL: return "buffer_too_small";
        default: return "unknown";
    }
}

const char *phx_meta_resolution_str(phx_meta_resolution_t resolution) {
    switch (resolution) {
        case PHX_META_RES_CACHE_HIT: return "cache_hit";
        case PHX_META_RES_CACHE_MISS_NEED_CLOUD: return "cache_miss_need_cloud";
        case PHX_META_RES_UNSUPPORTED_TEST: return "unsupported_test";
        case PHX_META_RES_EXPIRED_METADATA: return "expired_metadata";
        case PHX_META_RES_INVALID_METADATA: return "invalid_metadata";
        case PHX_META_RES_IDENTITY_MISMATCH: return "identity_mismatch";
        default: return "unknown";
    }
}
