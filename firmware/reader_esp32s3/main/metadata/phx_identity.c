#include "phx_identity.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define GS1_SEP ((char)0x1D)

static char upper_ascii(char c) {
    if (c >= 'a' && c <= 'z') return (char)(c - ('a' - 'A'));
    return c;
}

static bool eq_ci(const char *a, const char *b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (upper_ascii(*a) != upper_ascii(*b)) return false;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static bool starts_ci(const char *s, const char *prefix) {
    if (!s || !prefix) return false;
    while (*prefix) {
        if (upper_ascii(*s++) != upper_ascii(*prefix++)) return false;
    }
    return true;
}

static bool contains_ci(const char *s, const char *needle) {
    if (!s || !needle || !needle[0]) return false;
    size_t nl = strlen(needle);
    for (size_t i = 0; s[i]; ++i) {
        size_t j = 0;
        while (j < nl && s[i + j] &&
               upper_ascii(s[i + j]) == upper_ascii(needle[j])) {
            ++j;
        }
        if (j == nl) return true;
    }
    return false;
}

static bool all_digits(const char *s, size_t len) {
    if (!s || len == 0u) return false;
    for (size_t i = 0; i < len; ++i) {
        if (!isdigit((unsigned char)s[i])) return false;
    }
    return true;
}

static void copy_slice(char *dst, size_t cap, const char *src, size_t len) {
    if (!dst || cap == 0u) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    if (len >= cap) len = cap - 1u;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void copy_cstr(char *dst, size_t cap, const char *src) {
    copy_slice(dst, cap, src, src ? strlen(src) : 0u);
}

static const char *trim_left(const char *s) {
    while (s && *s && isspace((unsigned char)*s)) ++s;
    return s;
}

static size_t trim_len(const char *s, size_t len) {
    while (len > 0u && isspace((unsigned char)s[len - 1u])) --len;
    return len;
}

void phx_identity_init(phx_identity_t *id) {
    if (!id) return;
    memset(id, 0, sizeof(*id));
    id->symbology = PHX_ID_SYM_UNKNOWN;
    id->role = PHX_ID_ROLE_UNKNOWN;
    id->cartridge_type = PHX_ID_CART_UNKNOWN;
}

static bool parse_u16(const char *s, size_t len, uint16_t *out) {
    if (!all_digits(s, len) || len > 4u) return false;
    uint16_t v = 0u;
    for (size_t i = 0; i < len; ++i) v = (uint16_t)(v * 10u + (uint16_t)(s[i] - '0'));
    if (out) *out = v;
    return true;
}

static bool parse_u8(const char *s, size_t len, uint8_t *out) {
    uint16_t v = 0u;
    if (!parse_u16(s, len, &v) || v > 255u) return false;
    if (out) *out = (uint8_t)v;
    return true;
}

static bool set_expiry_yymmdd(phx_identity_t *id, const char *s, size_t len) {
    if (!id || !all_digits(s, len) || len != 6u) return false;
    uint8_t yy = 0u, mm = 0u, dd = 0u;
    if (!parse_u8(s, 2u, &yy) || !parse_u8(s + 2u, 2u, &mm) ||
        !parse_u8(s + 4u, 2u, &dd)) {
        return false;
    }
    if (mm < 1u || mm > 12u || dd < 1u || dd > 31u) return false;
    id->has_expiry = true;
    id->expiry_year = (uint16_t)(2000u + yy);
    id->expiry_month = mm;
    id->expiry_day = dd;
    return true;
}

static bool set_expiry_text(phx_identity_t *id, const char *value, size_t len) {
    if (!id || !value) return false;
    value = trim_left(value);
    len = trim_len(value, len);
    if (len == 6u && all_digits(value, len)) return set_expiry_yymmdd(id, value, len);

    if (len == 8u && all_digits(value, len)) {
        uint16_t yyyy = 0u;
        uint8_t mm = 0u, dd = 0u;
        if (!parse_u16(value, 4u, &yyyy) || !parse_u8(value + 4u, 2u, &mm) ||
            !parse_u8(value + 6u, 2u, &dd)) {
            return false;
        }
        if (yyyy < 2000u || mm < 1u || mm > 12u || dd < 1u || dd > 31u) return false;
        id->has_expiry = true;
        id->expiry_year = yyyy;
        id->expiry_month = mm;
        id->expiry_day = dd;
        return true;
    }

    if (len == 7u && value[4] == '-') {
        uint16_t yyyy = 0u;
        uint8_t mm = 0u;
        if (!parse_u16(value, 4u, &yyyy) || !parse_u8(value + 5u, 2u, &mm))
            return false;
        if (yyyy < 2000u || mm < 1u || mm > 12u) return false;
        id->has_expiry = true;
        id->expiry_year = yyyy;
        id->expiry_month = mm;
        id->expiry_day = 0u;
        return true;
    }

    if (len == 10u && value[4] == '-' && value[7] == '-') {
        uint16_t yyyy = 0u;
        uint8_t mm = 0u, dd = 0u;
        if (!parse_u16(value, 4u, &yyyy) || !parse_u8(value + 5u, 2u, &mm) ||
            !parse_u8(value + 8u, 2u, &dd)) {
            return false;
        }
        if (yyyy < 2000u || mm < 1u || mm > 12u || dd < 1u || dd > 31u) return false;
        id->has_expiry = true;
        id->expiry_year = yyyy;
        id->expiry_month = mm;
        id->expiry_day = dd;
        return true;
    }
    return false;
}

static void set_role_from_value(phx_identity_t *id, const char *value) {
    if (!id || !value) return;
    if (contains_ci(value, "BOTTOM")) id->role = PHX_ID_ROLE_PCB_BOTTOM;
    else if (contains_ci(value, "TOP") || contains_ci(value, "DISPLAY")) id->role = PHX_ID_ROLE_PCB_TOP;
    else if (contains_ci(value, "CAMERA")) id->role = PHX_ID_ROLE_PCB_CAMERA;
    else if (contains_ci(value, "STICKER") || contains_ci(value, "READER")) id->role = PHX_ID_ROLE_READER_STICKER;
    else if (contains_ci(value, "CARTRIDGE") || contains_ci(value, "CART")) id->role = PHX_ID_ROLE_CARTRIDGE;
}

static void infer_cartridge_type(phx_identity_t *id) {
    if (!id) return;
    const char *fields[] = { id->ref, id->lot, id->serial, id->raw };
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        const char *s = fields[i];
        if (contains_ci(s, "QC-F") || contains_ci(s, "QCF") ||
            contains_ci(s, "FLUORES") || contains_ci(s, "FLUOR")) {
            id->cartridge_type = PHX_ID_CART_QC_FLUORESCENT;
            id->role = PHX_ID_ROLE_CARTRIDGE;
            return;
        }
        if (contains_ci(s, "QC-C") || contains_ci(s, "QCC") ||
            contains_ci(s, "COLOR") || contains_ci(s, "COLOUR")) {
            id->cartridge_type = PHX_ID_CART_QC_COLORIMETRIC;
            id->role = PHX_ID_ROLE_CARTRIDGE;
            return;
        }
    }
    if (id->role == PHX_ID_ROLE_CARTRIDGE &&
        id->cartridge_type == PHX_ID_CART_UNKNOWN) {
        id->cartridge_type = PHX_ID_CART_PATIENT;
    }
}

static void apply_key_value(phx_identity_t *id,
                            const char *key,
                            size_t key_len,
                            const char *value,
                            size_t value_len) {
    if (!id || !key || !value) return;
    key = trim_left(key);
    key_len = trim_len(key, key_len);
    value = trim_left(value);
    value_len = trim_len(value, value_len);
    if (key_len == 0u || value_len == 0u) return;

    char k[20];
    copy_slice(k, sizeof(k), key, key_len);
    if (eq_ci(k, "GTIN") || eq_ci(k, "UDI-DI") || eq_ci(k, "01")) {
        if (value_len <= PHX_ID_GTIN_MAX) copy_slice(id->gtin, sizeof(id->gtin), value, value_len);
        id->role = PHX_ID_ROLE_CARTRIDGE;
    } else if (eq_ci(k, "LOT") || eq_ci(k, "BATCH") || eq_ci(k, "10")) {
        copy_slice(id->lot, sizeof(id->lot), value, value_len);
        id->role = PHX_ID_ROLE_CARTRIDGE;
    } else if (eq_ci(k, "SERIAL") || eq_ci(k, "SN") || eq_ci(k, "21")) {
        copy_slice(id->serial, sizeof(id->serial), value, value_len);
    } else if (eq_ci(k, "REF") || eq_ci(k, "REF_NUMBER") || eq_ci(k, "240")) {
        copy_slice(id->ref, sizeof(id->ref), value, value_len);
        id->role = PHX_ID_ROLE_CARTRIDGE;
    } else if (eq_ci(k, "EXP") || eq_ci(k, "EXPIRY") ||
               eq_ci(k, "EXPIRATION") || eq_ci(k, "17")) {
        (void)set_expiry_text(id, value, value_len);
        id->role = PHX_ID_ROLE_CARTRIDGE;
    } else if (eq_ci(k, "ROLE")) {
        char v[32];
        copy_slice(v, sizeof(v), value, value_len);
        set_role_from_value(id, v);
    } else if (eq_ci(k, "TYPE")) {
        char v[32];
        copy_slice(v, sizeof(v), value, value_len);
        if (contains_ci(v, "PATIENT")) id->cartridge_type = PHX_ID_CART_PATIENT;
        else if (contains_ci(v, "FLUOR")) id->cartridge_type = PHX_ID_CART_QC_FLUORESCENT;
        else if (contains_ci(v, "COLOR") || contains_ci(v, "COLOUR")) id->cartridge_type = PHX_ID_CART_QC_COLORIMETRIC;
        set_role_from_value(id, v);
    }
}

static void parse_key_values(phx_identity_t *id, const char *payload) {
    char tmp[PHX_ID_RAW_MAX + 1u];
    copy_cstr(tmp, sizeof(tmp), payload);

    char *p = tmp;
    while (*p) {
        while (*p == ';' || *p == '|' || *p == ',' || *p == GS1_SEP ||
               isspace((unsigned char)*p)) {
            ++p;
        }
        char *tok = p;
        while (*p && *p != ';' && *p != '|' && *p != ',' && *p != GS1_SEP) ++p;
        if (*p) *p++ = '\0';
        char *eq = strchr(tok, '=');
        if (!eq) eq = strchr(tok, ':');
        if (!eq) continue;
        *eq = '\0';
        apply_key_value(id, tok, strlen(tok), eq + 1, strlen(eq + 1));
    }
}

static void apply_ai(phx_identity_t *id, const char *ai, size_t ai_len,
                     const char *value, size_t value_len) {
    if (!id || !ai || !value) return;
    id->gs1 = true;
    if (ai_len == 2u && ai[0] == '0' && ai[1] == '1') {
        if (value_len <= PHX_ID_GTIN_MAX && all_digits(value, value_len))
            copy_slice(id->gtin, sizeof(id->gtin), value, value_len);
        id->role = PHX_ID_ROLE_CARTRIDGE;
    } else if (ai_len == 2u && ai[0] == '1' && ai[1] == '0') {
        copy_slice(id->lot, sizeof(id->lot), value, value_len);
        id->role = PHX_ID_ROLE_CARTRIDGE;
    } else if (ai_len == 2u && ai[0] == '1' && ai[1] == '7') {
        (void)set_expiry_yymmdd(id, value, value_len);
        id->role = PHX_ID_ROLE_CARTRIDGE;
    } else if (ai_len == 2u && ai[0] == '2' && ai[1] == '1') {
        copy_slice(id->serial, sizeof(id->serial), value, value_len);
    } else if (ai_len == 3u && ai[0] == '2' && ai[1] == '4' && ai[2] == '0') {
        copy_slice(id->ref, sizeof(id->ref), value, value_len);
        id->role = PHX_ID_ROLE_CARTRIDGE;
    }
}

static bool parse_gs1_parenthesized(phx_identity_t *id, const char *payload) {
    bool any = false;
    const char *p = payload;
    while (p && *p) {
        if (*p != '(') {
            ++p;
            continue;
        }
        const char *close = strchr(p, ')');
        if (!close) break;
        const char *ai = p + 1;
        size_t ai_len = (size_t)(close - ai);
        const char *value = close + 1;
        const char *end = value;
        while (*end && *end != '(' && *end != GS1_SEP) ++end;
        if (end > value) {
            apply_ai(id, ai, ai_len, value, (size_t)(end - value));
            any = true;
        }
        p = end;
    }
    return any;
}

static bool known_ai_at(const char *p, size_t remain, size_t *ai_len) {
    if (remain >= 2u) {
        if ((p[0] == '0' && p[1] == '1') ||
            (p[0] == '1' && p[1] == '7') ||
            (p[0] == '1' && p[1] == '0') ||
            (p[0] == '2' && p[1] == '1')) {
            *ai_len = 2u;
            return true;
        }
    }
    if (remain >= 3u && p[0] == '2' && p[1] == '4' && p[2] == '0') {
        *ai_len = 3u;
        return true;
    }
    return false;
}

static size_t compact_var_len(const char *p, size_t remain) {
    size_t i = 0u;
    while (i < remain && p[i] != GS1_SEP) {
        size_t ai_len = 0u;
        if (i > 0u && known_ai_at(p + i, remain - i, &ai_len)) {
            if ((p[i] == '2' && p[i + 1] == '1') ||
                (p[i] == '1' && p[i + 1] == '7') ||
                (p[i] == '2' && p[i + 1] == '4')) {
                break;
            }
        }
        ++i;
    }
    return i;
}

static bool parse_gs1_compact(phx_identity_t *id, const char *payload) {
    const char *p = payload;
    if (starts_ci(p, "]D2") || starts_ci(p, "]C1")) p += 3;
    while (*p == GS1_SEP) ++p;

    bool any = false;
    size_t len = strlen(p);
    size_t pos = 0u;
    while (pos < len) {
        if (p[pos] == GS1_SEP) {
            ++pos;
            continue;
        }
        size_t ai_len = 0u;
        if (!known_ai_at(p + pos, len - pos, &ai_len)) break;
        const char *ai = p + pos;
        pos += ai_len;
        size_t value_len = 0u;
        if (ai_len == 2u && ai[0] == '0' && ai[1] == '1') {
            value_len = (len - pos >= 14u) ? 14u : 0u;
        } else if (ai_len == 2u && ai[0] == '1' && ai[1] == '7') {
            value_len = (len - pos >= 6u) ? 6u : 0u;
        } else {
            value_len = compact_var_len(p + pos, len - pos);
        }
        if (value_len == 0u || pos + value_len > len) break;
        apply_ai(id, ai, ai_len, p + pos, value_len);
        any = true;
        pos += value_len;
    }
    return any;
}

static void parse_factory_prefix(phx_identity_t *id, const char *payload) {
    struct prefix_map { const char *prefix; phx_identity_role_t role; };
    static const struct prefix_map maps[] = {
        { "PCB-BOTTOM", PHX_ID_ROLE_PCB_BOTTOM },
        { "BOTTOM-PCB", PHX_ID_ROLE_PCB_BOTTOM },
        { "PCB_BOTTOM", PHX_ID_ROLE_PCB_BOTTOM },
        { "PCB-TOP", PHX_ID_ROLE_PCB_TOP },
        { "TOP-PCB", PHX_ID_ROLE_PCB_TOP },
        { "PCB_TOP", PHX_ID_ROLE_PCB_TOP },
        { "DISPLAY-PCB", PHX_ID_ROLE_PCB_TOP },
        { "CAMERA-PCB", PHX_ID_ROLE_PCB_CAMERA },
        { "PCB-CAMERA", PHX_ID_ROLE_PCB_CAMERA },
        { "PCB_CAMERA", PHX_ID_ROLE_PCB_CAMERA },
        { "STICKER", PHX_ID_ROLE_READER_STICKER },
        { "READER", PHX_ID_ROLE_READER_STICKER },
        { "UDI", PHX_ID_ROLE_READER_STICKER },
        { "CARTRIDGE", PHX_ID_ROLE_CARTRIDGE },
        { "CART", PHX_ID_ROLE_CARTRIDGE },
    };

    for (size_t i = 0; i < sizeof(maps) / sizeof(maps[0]); ++i) {
        size_t plen = strlen(maps[i].prefix);
        if (!starts_ci(payload, maps[i].prefix)) continue;
        char sep = payload[plen];
        if (sep != ':' && sep != '=' && sep != '#') continue;
        id->role = maps[i].role;
        copy_cstr(id->serial, sizeof(id->serial), trim_left(payload + plen + 1u));
        return;
    }
}

phx_identity_status_t phx_identity_parse(phx_identity_symbology_t symbology,
                                         const char *payload,
                                         phx_identity_t *out) {
    if (!payload || !out) return PHX_ID_ERR_NULL;
    payload = trim_left(payload);
    if (!payload[0]) return PHX_ID_ERR_EMPTY;

    phx_identity_init(out);
    out->symbology = symbology;
    copy_cstr(out->raw, sizeof(out->raw), payload);

    parse_factory_prefix(out, payload);
    (void)parse_gs1_parenthesized(out, payload);
    (void)parse_gs1_compact(out, payload);
    parse_key_values(out, payload);

    if (out->role == PHX_ID_ROLE_UNKNOWN &&
        (out->gtin[0] || out->lot[0] || out->ref[0] || contains_ci(out->raw, "QC-"))) {
        out->role = PHX_ID_ROLE_CARTRIDGE;
    }
    infer_cartridge_type(out);
    return PHX_ID_OK;
}

phx_identity_status_t phx_identity_from_metadata(const phx_cart_metadata_t *meta,
                                                 phx_identity_t *out) {
    if (!meta || !out) return PHX_ID_ERR_NULL;
    phx_identity_init(out);
    out->symbology = PHX_ID_SYM_NFC_METADATA;
    out->role = PHX_ID_ROLE_CARTRIDGE;
    snprintf(out->raw, sizeof(out->raw), "metadata:%lu", (unsigned long)meta->metadata_id);
    copy_cstr(out->lot, sizeof(out->lot), meta->lot);
    copy_cstr(out->ref, sizeof(out->ref), meta->ref_number);
    if (meta->expiration_year > 0u && meta->expiration_month >= 1u &&
        meta->expiration_month <= 12u) {
        out->has_expiry = true;
        out->expiry_year = (uint16_t)(2000u + meta->expiration_year);
        out->expiry_month = meta->expiration_month;
        out->expiry_day = 0u;
    }
    infer_cartridge_type(out);
    return PHX_ID_OK;
}

bool phx_identity_is_expired_date(const phx_identity_t *id,
                                  uint16_t current_year,
                                  uint8_t current_month,
                                  uint8_t current_day) {
    if (!id || !id->has_expiry || current_year == 0u ||
        current_month < 1u || current_month > 12u) {
        return false;
    }
    if (current_year > id->expiry_year) return true;
    if (current_year < id->expiry_year) return false;
    if (current_month > id->expiry_month) return true;
    if (current_month < id->expiry_month) return false;
    if (id->expiry_day == 0u) return false;
    return current_day > id->expiry_day;
}

static bool expectation_matches(phx_identity_cartridge_type_t actual,
                                phx_identity_cartridge_expect_t expected) {
    switch (expected) {
        case PHX_ID_EXPECT_ANY:
            return actual != PHX_ID_CART_UNKNOWN;
        case PHX_ID_EXPECT_PATIENT:
            return actual == PHX_ID_CART_PATIENT;
        case PHX_ID_EXPECT_QC_ANY:
            return actual == PHX_ID_CART_QC_COLORIMETRIC ||
                   actual == PHX_ID_CART_QC_FLUORESCENT;
        case PHX_ID_EXPECT_QC_COLORIMETRIC:
            return actual == PHX_ID_CART_QC_COLORIMETRIC;
        case PHX_ID_EXPECT_QC_FLUORESCENT:
            return actual == PHX_ID_CART_QC_FLUORESCENT;
        default:
            return false;
    }
}

phx_identity_cartridge_check_t
phx_identity_check_cartridge(const phx_identity_t *id,
                             phx_identity_cartridge_expect_t expected,
                             uint16_t current_year,
                             uint8_t current_month,
                             uint8_t current_day) {
    phx_identity_cartridge_check_t c;
    memset(&c, 0, sizeof(c));
    c.expected = expected;
    c.acceptance = PHX_ID_ACCEPT_MISSING;
    if (!id) return c;

    c.actual_type = id->cartridge_type;
    c.qc_run = id->cartridge_type == PHX_ID_CART_QC_COLORIMETRIC ||
               id->cartridge_type == PHX_ID_CART_QC_FLUORESCENT;
    if (id->role != PHX_ID_ROLE_CARTRIDGE || id->cartridge_type == PHX_ID_CART_UNKNOWN) {
        c.acceptance = PHX_ID_ACCEPT_INVALID;
        return c;
    }
    c.expired = phx_identity_is_expired_date(id, current_year, current_month, current_day);
    if (c.expired) {
        c.acceptance = PHX_ID_ACCEPT_EXPIRED;
        return c;
    }
    if (!expectation_matches(id->cartridge_type, expected)) {
        c.acceptance = PHX_ID_ACCEPT_WRONG_TYPE;
        return c;
    }
    c.acceptance = PHX_ID_ACCEPT_OK;
    return c;
}

static size_t json_escape(const char *src, char *dst, size_t cap) {
    size_t need = 0u;
    if (!src) src = "";
    for (size_t i = 0; src[i]; ++i) {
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
            for (size_t j = 0; esc[j]; ++j) {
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

phx_identity_status_t phx_identity_to_json(const phx_identity_t *id,
                                           char *buf,
                                           size_t cap,
                                           size_t *written_out) {
    if (written_out) *written_out = 0u;
    if (!id || !buf || cap == 0u) return PHX_ID_ERR_NULL;

    char raw[PHX_ID_RAW_MAX * 6u + 1u];
    char gtin[PHX_ID_GTIN_MAX * 6u + 1u];
    char lot[PHX_ID_LOT_MAX * 6u + 1u];
    char serial[PHX_ID_SERIAL_MAX * 6u + 1u];
    char ref[PHX_ID_REF_MAX * 6u + 1u];
    (void)json_escape(id->raw, raw, sizeof(raw));
    (void)json_escape(id->gtin, gtin, sizeof(gtin));
    (void)json_escape(id->lot, lot, sizeof(lot));
    (void)json_escape(id->serial, serial, sizeof(serial));
    (void)json_escape(id->ref, ref, sizeof(ref));

    char expiry[16] = "";
    if (id->has_expiry) {
        if (id->expiry_day) {
            snprintf(expiry, sizeof(expiry), "%04u-%02u-%02u",
                     (unsigned)id->expiry_year, (unsigned)id->expiry_month,
                     (unsigned)id->expiry_day);
        } else {
            snprintf(expiry, sizeof(expiry), "%04u-%02u",
                     (unsigned)id->expiry_year, (unsigned)id->expiry_month);
        }
    }

    int n = snprintf(buf, cap,
        "{\"symbology\":\"%s\",\"role\":\"%s\",\"gs1\":%s,"
        "\"gtin\":\"%s\",\"lot\":\"%s\",\"serial\":\"%s\",\"ref\":\"%s\","
        "\"expiry\":\"%s\",\"cartridgeType\":\"%s\",\"raw\":\"%s\"}",
        phx_identity_symbology_str(id->symbology),
        phx_identity_role_str(id->role),
        id->gs1 ? "true" : "false",
        gtin, lot, serial, ref, expiry,
        phx_identity_cartridge_type_str(id->cartridge_type),
        raw);
    if (n < 0) return PHX_ID_ERR_FORMAT;
    if ((size_t)n >= cap) return PHX_ID_ERR_BUFFER_TOO_SMALL;
    if (written_out) *written_out = (size_t)n;
    return PHX_ID_OK;
}

phx_identity_status_t
phx_identity_cartridge_check_to_json(const phx_identity_cartridge_check_t *check,
                                     char *buf,
                                     size_t cap,
                                     size_t *written_out) {
    if (written_out) *written_out = 0u;
    if (!check || !buf || cap == 0u) return PHX_ID_ERR_NULL;
    int n = snprintf(buf, cap,
        "{\"acceptance\":\"%s\",\"expected\":\"%s\",\"actualType\":\"%s\","
        "\"expired\":%s,\"qcRun\":%s}",
        phx_identity_acceptance_str(check->acceptance),
        phx_identity_expect_str(check->expected),
        phx_identity_cartridge_type_str(check->actual_type),
        check->expired ? "true" : "false",
        check->qc_run ? "true" : "false");
    if (n < 0) return PHX_ID_ERR_FORMAT;
    if ((size_t)n >= cap) return PHX_ID_ERR_BUFFER_TOO_SMALL;
    if (written_out) *written_out = (size_t)n;
    return PHX_ID_OK;
}

const char *phx_identity_status_str(phx_identity_status_t s) {
    switch (s) {
        case PHX_ID_OK: return "ok";
        case PHX_ID_ERR_NULL: return "null";
        case PHX_ID_ERR_EMPTY: return "empty";
        case PHX_ID_ERR_FORMAT: return "format";
        case PHX_ID_ERR_BUFFER_TOO_SMALL: return "buffer_too_small";
        default: return "unknown";
    }
}

const char *phx_identity_symbology_str(phx_identity_symbology_t s) {
    switch (s) {
        case PHX_ID_SYM_UNKNOWN: return "unknown";
        case PHX_ID_SYM_CODE128: return "code128";
        case PHX_ID_SYM_DATAMATRIX: return "datamatrix";
        case PHX_ID_SYM_QR: return "qr";
        case PHX_ID_SYM_NFC_METADATA: return "nfc_metadata";
        default: return "unknown";
    }
}

const char *phx_identity_role_str(phx_identity_role_t r) {
    switch (r) {
        case PHX_ID_ROLE_UNKNOWN: return "unknown";
        case PHX_ID_ROLE_READER_STICKER: return "reader_sticker";
        case PHX_ID_ROLE_PCB_BOTTOM: return "pcb_bottom";
        case PHX_ID_ROLE_PCB_TOP: return "pcb_top";
        case PHX_ID_ROLE_PCB_CAMERA: return "pcb_camera";
        case PHX_ID_ROLE_CARTRIDGE: return "cartridge";
        default: return "unknown";
    }
}

const char *phx_identity_cartridge_type_str(phx_identity_cartridge_type_t t) {
    switch (t) {
        case PHX_ID_CART_UNKNOWN: return "unknown";
        case PHX_ID_CART_PATIENT: return "patient";
        case PHX_ID_CART_QC_COLORIMETRIC: return "qc_colorimetric";
        case PHX_ID_CART_QC_FLUORESCENT: return "qc_fluorescent";
        default: return "unknown";
    }
}

const char *phx_identity_expect_str(phx_identity_cartridge_expect_t e) {
    switch (e) {
        case PHX_ID_EXPECT_ANY: return "any";
        case PHX_ID_EXPECT_PATIENT: return "patient";
        case PHX_ID_EXPECT_QC_ANY: return "qc_any";
        case PHX_ID_EXPECT_QC_COLORIMETRIC: return "qc_colorimetric";
        case PHX_ID_EXPECT_QC_FLUORESCENT: return "qc_fluorescent";
        default: return "unknown";
    }
}

const char *phx_identity_acceptance_str(phx_identity_acceptance_t a) {
    switch (a) {
        case PHX_ID_ACCEPT_OK: return "ok";
        case PHX_ID_ACCEPT_MISSING: return "missing";
        case PHX_ID_ACCEPT_INVALID: return "invalid";
        case PHX_ID_ACCEPT_EXPIRED: return "expired";
        case PHX_ID_ACCEPT_WRONG_TYPE: return "wrong_type";
        default: return "unknown";
    }
}
