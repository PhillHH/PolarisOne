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

static void put_u16(uint8_t *buf, size_t *pos, uint16_t v) {
    buf[(*pos)++] = (uint8_t)(v & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_u32(uint8_t *buf, size_t *pos, uint32_t v) {
    buf[(*pos)++] = (uint8_t)(v & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 8) & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 16) & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint16_t get_u16(const uint8_t *buf, size_t *pos) {
    uint16_t v = (uint16_t)buf[*pos] | ((uint16_t)buf[*pos + 1u] << 8);
    *pos += 2u;
    return v;
}

static uint32_t get_u32(const uint8_t *buf, size_t *pos) {
    uint32_t v = (uint32_t)buf[*pos]
               | ((uint32_t)buf[*pos + 1u] << 8)
               | ((uint32_t)buf[*pos + 2u] << 16)
               | ((uint32_t)buf[*pos + 3u] << 24);
    *pos += 4u;
    return v;
}

static uint32_t crc32_ieee(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    if (!data && len > 0u) return 0u;
    for (size_t i = 0u; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (int bit = 0; bit < 8; ++bit) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static void put_fixed_text(uint8_t *buf, size_t *pos, const char *src, size_t fixed_len) {
    char tmp[PHX_META_TEST_MAX + 1u];
    size_t cap = sizeof(tmp);
    if (fixed_len > cap) fixed_len = cap;
    memset(tmp, 0, fixed_len);
    if (src) {
        size_t i = 0u;
        for (; i + 1u < fixed_len && src[i]; ++i) tmp[i] = src[i];
    }
    memcpy(&buf[*pos], tmp, fixed_len);
    *pos += fixed_len;
}

static void get_fixed_text(const uint8_t *buf,
                           size_t *pos,
                           char *dst,
                           size_t dst_cap,
                           size_t fixed_len) {
    if (!dst || dst_cap == 0u) return;
    size_t n = fixed_len;
    if (n >= dst_cap) n = dst_cap - 1u;
    memcpy(dst, &buf[*pos], n);
    dst[n] = '\0';
    *pos += fixed_len;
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

phx_meta_status_t phx_meta_cache_pack(const phx_meta_cache_t *cache,
                                      uint8_t *buf,
                                      size_t cap,
                                      size_t *written_out) {
    if (written_out) *written_out = 0u;
    if (!cache || !buf) return PHX_META_ERR_NULL;
    if (cap < PHX_META_STORE_BLOB_BYTES) return PHX_META_ERR_BUFFER_TOO_SMALL;

    size_t pos = 0u;
    buf[pos++] = 'P';
    buf[pos++] = 'H';
    buf[pos++] = 'X';
    buf[pos++] = 'M';
    put_u16(buf, &pos, (uint16_t)PHX_META_STORE_VERSION);
    buf[pos++] = (uint8_t)PHX_META_CACHE_MAX;
    buf[pos++] = (uint8_t)PHX_META_STORE_RECORD_BYTES;
    put_u32(buf, &pos, 0u);

    for (uint8_t i = 0u; i < PHX_META_CACHE_MAX; ++i) {
        const phx_meta_record_t *rec = &cache->records[i];
        buf[pos++] = rec->used ? 1u : 0u;
        buf[pos++] = rec->supported ? 1u : 0u;
        put_u16(buf, &pos, 0u);
        put_u32(buf, &pos, rec->metadata_id);
        buf[pos++] = rec->expiration_year;
        buf[pos++] = rec->expiration_month;
        put_u16(buf, &pos, 0u);
        put_u32(buf, &pos, rec->imported_at_counter);
        put_fixed_text(buf, &pos, rec->key.test, PHX_META_TEST_MAX + 1u);
        put_fixed_text(buf, &pos, rec->key.gtin, PHX_ID_GTIN_MAX + 1u);
        put_fixed_text(buf, &pos, rec->key.lot, PHX_ID_LOT_MAX + 1u);
        put_fixed_text(buf, &pos, rec->key.ref, PHX_ID_REF_MAX + 1u);
    }

    uint32_t crc = crc32_ieee(buf, pos);
    put_u32(buf, &pos, crc);
    if (written_out) *written_out = pos;
    return PHX_META_OK;
}

phx_meta_status_t phx_meta_cache_unpack(const uint8_t *buf,
                                        size_t len,
                                        phx_meta_cache_t *cache) {
    if (!buf || !cache) return PHX_META_ERR_NULL;
    if (len < PHX_META_STORE_BLOB_BYTES) return PHX_META_ERR_LENGTH;

    size_t crc_pos = PHX_META_STORE_BLOB_BYTES - 4u;
    size_t pos_for_crc = crc_pos;
    uint32_t expected = (uint32_t)buf[crc_pos]
                      | ((uint32_t)buf[crc_pos + 1u] << 8)
                      | ((uint32_t)buf[crc_pos + 2u] << 16)
                      | ((uint32_t)buf[crc_pos + 3u] << 24);
    uint32_t actual = crc32_ieee(buf, pos_for_crc);
    if (expected != actual) return PHX_META_ERR_CRC;

    size_t pos = 0u;
    if (buf[pos++] != 'P' || buf[pos++] != 'H' ||
        buf[pos++] != 'X' || buf[pos++] != 'M') {
        return PHX_META_ERR_VERSION;
    }
    uint16_t version = get_u16(buf, &pos);
    if (version != PHX_META_STORE_VERSION) return PHX_META_ERR_VERSION;
    uint8_t max_records = buf[pos++];
    uint8_t record_bytes = buf[pos++];
    (void)get_u32(buf, &pos);
    if (max_records != PHX_META_CACHE_MAX ||
        record_bytes != PHX_META_STORE_RECORD_BYTES) {
        return PHX_META_ERR_VERSION;
    }

    phx_meta_cache_t tmp;
    phx_meta_cache_init(&tmp);
    for (uint8_t i = 0u; i < PHX_META_CACHE_MAX; ++i) {
        phx_meta_record_t rec;
        memset(&rec, 0, sizeof(rec));
        rec.used = buf[pos++] != 0u;
        rec.supported = buf[pos++] != 0u;
        (void)get_u16(buf, &pos);
        rec.metadata_id = get_u32(buf, &pos);
        rec.expiration_year = buf[pos++];
        rec.expiration_month = buf[pos++];
        (void)get_u16(buf, &pos);
        rec.imported_at_counter = get_u32(buf, &pos);
        get_fixed_text(buf, &pos, rec.key.test, sizeof(rec.key.test), PHX_META_TEST_MAX + 1u);
        get_fixed_text(buf, &pos, rec.key.gtin, sizeof(rec.key.gtin), PHX_ID_GTIN_MAX + 1u);
        get_fixed_text(buf, &pos, rec.key.lot, sizeof(rec.key.lot), PHX_ID_LOT_MAX + 1u);
        get_fixed_text(buf, &pos, rec.key.ref, sizeof(rec.key.ref), PHX_ID_REF_MAX + 1u);

        if (rec.used) {
            if (empty(rec.key.test) || empty(rec.key.lot) || empty(rec.key.ref) ||
                rec.expiration_month > 12u) {
                return PHX_META_ERR_METADATA_INVALID;
            }
            tmp.records[i] = rec;
        }
    }
    *cache = tmp;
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
        case PHX_META_ERR_LENGTH: return "length";
        case PHX_META_ERR_VERSION: return "version";
        case PHX_META_ERR_CRC: return "crc";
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
