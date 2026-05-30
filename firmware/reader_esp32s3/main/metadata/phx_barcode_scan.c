#include "phx_barcode_scan.h"

#include <stdio.h>
#include <string.h>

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

static void copy_cstr(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0u) return;
    if (!src) src = "";
    size_t i = 0u;
    for (; src[i] && i + 1u < cap; ++i) dst[i] = src[i];
    dst[i] = '\0';
}

static bool payload_empty(const char *payload) {
    if (!payload) return true;
    while (*payload) {
        if (*payload != ' ' && *payload != '\t' &&
            *payload != '\r' && *payload != '\n') {
            return false;
        }
        ++payload;
    }
    return true;
}

static uint8_t sanitize_pct(uint8_t value, uint8_t fallback) {
    if (value == 0u) return fallback;
    return value > 100u ? 100u : value;
}

static bool scan_symbology_supported(phx_identity_symbology_t sym) {
    return sym == PHX_ID_SYM_CODE128 ||
           sym == PHX_ID_SYM_DATAMATRIX ||
           sym == PHX_ID_SYM_QR;
}

static bool role_matches_purpose(phx_identity_role_t role,
                                 phx_barcode_purpose_t purpose) {
    switch (purpose) {
        case PHX_BARCODE_PURPOSE_ANY:
            return role != PHX_ID_ROLE_UNKNOWN;
        case PHX_BARCODE_PURPOSE_CARTRIDGE:
            return role == PHX_ID_ROLE_CARTRIDGE;
        case PHX_BARCODE_PURPOSE_FACTORY_PCB:
            return role == PHX_ID_ROLE_PCB_BOTTOM ||
                   role == PHX_ID_ROLE_PCB_TOP ||
                   role == PHX_ID_ROLE_PCB_CAMERA;
        case PHX_BARCODE_PURPOSE_READER_STICKER:
            return role == PHX_ID_ROLE_READER_STICKER;
        default:
            return false;
    }
}

static phx_barcode_scan_result_t make_result(const phx_barcode_scan_input_t *input,
                                             phx_barcode_status_t status,
                                             const char *hint) {
    phx_barcode_scan_result_t r;
    memset(&r, 0, sizeof(r));
    r.status = status;
    r.accepted = status == PHX_BARCODE_OK;
    r.purpose = input ? input->purpose : PHX_BARCODE_PURPOSE_ANY;
    r.confidence_pct = input ? sanitize_pct(input->confidence_pct, 100u) : 0u;
    r.min_confidence_pct = input ? sanitize_pct(input->min_confidence_pct, 60u) : 60u;
    r.mirrored = input ? input->mirrored : false;
    r.inverted = input ? input->inverted : false;
    r.image_width = input ? input->image_width : 0u;
    r.image_height = input ? input->image_height : 0u;
    r.bbox_x = input ? input->bbox_x : 0u;
    r.bbox_y = input ? input->bbox_y : 0u;
    r.bbox_w = input ? input->bbox_w : 0u;
    r.bbox_h = input ? input->bbox_h : 0u;
    if (input) copy_cstr(r.source, sizeof(r.source), input->source);
    copy_cstr(r.hint, sizeof(r.hint), hint);
    phx_identity_init(&r.identity);
    return r;
}

phx_barcode_scan_result_t
phx_barcode_scan_evaluate(const phx_barcode_scan_input_t *input) {
    if (!input) {
        return make_result(NULL, PHX_BARCODE_ERR_NULL, "missing scan input");
    }

    phx_barcode_scan_result_t r;
    if (payload_empty(input->payload)) {
        return make_result(input, PHX_BARCODE_ERR_EMPTY, "empty barcode payload");
    }
    if (!scan_symbology_supported(input->symbology)) {
        return make_result(input, PHX_BARCODE_ERR_UNSUPPORTED_SYMBOLOGY,
                           "unsupported barcode symbology");
    }

    uint8_t confidence = sanitize_pct(input->confidence_pct, 100u);
    uint8_t minimum = sanitize_pct(input->min_confidence_pct, 60u);
    if (confidence < minimum) {
        return make_result(input, PHX_BARCODE_ERR_LOW_CONFIDENCE,
                           "barcode confidence below acceptance threshold");
    }

    r = make_result(input, PHX_BARCODE_OK, "scan accepted");
    r.confidence_pct = confidence;
    r.min_confidence_pct = minimum;
    phx_identity_status_t id_status =
        phx_identity_parse(input->symbology, input->payload, &r.identity);
    if (id_status != PHX_ID_OK) {
        r.status = PHX_BARCODE_ERR_IDENTITY;
        r.accepted = false;
        snprintf(r.hint, sizeof(r.hint), "identity parse %s",
                 phx_identity_status_str(id_status));
        return r;
    }

    if (!role_matches_purpose(r.identity.role, input->purpose)) {
        r.status = PHX_BARCODE_ERR_WRONG_ROLE;
        r.accepted = false;
        copy_cstr(r.hint, sizeof(r.hint), "barcode role does not match workflow");
        return r;
    }

    return r;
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

int phx_barcode_scan_to_json(const phx_barcode_scan_result_t *result,
                             char *buf,
                             size_t cap) {
    if (!result || !buf || cap == 0u) return -1;

    char identity_json[1024];
    char source[PHX_BARCODE_SOURCE_MAX * 6u + 1u];
    char hint[PHX_BARCODE_HINT_MAX * 6u + 1u];
    size_t written = 0u;
    phx_identity_status_t id_json =
        phx_identity_to_json(&result->identity,
                             identity_json,
                             sizeof(identity_json),
                             &written);
    if (id_json != PHX_ID_OK) {
        identity_json[0] = '{';
        identity_json[1] = '}';
        identity_json[2] = '\0';
    }
    (void)json_escape(result->source, source, sizeof(source));
    (void)json_escape(result->hint, hint, sizeof(hint));

    int n = snprintf(buf, cap,
        "{\"accepted\":%s,\"status\":\"%s\",\"purpose\":\"%s\","
        "\"confidencePct\":%u,\"minConfidencePct\":%u,"
        "\"source\":\"%s\",\"mirrored\":%s,\"inverted\":%s,"
        "\"image\":{\"width\":%u,\"height\":%u},"
        "\"bbox\":{\"x\":%u,\"y\":%u,\"w\":%u,\"h\":%u},"
        "\"identity\":%s,\"hint\":\"%s\",\"patientData\":false}",
        result->accepted ? "true" : "false",
        phx_barcode_status_str(result->status),
        phx_barcode_purpose_str(result->purpose),
        (unsigned)result->confidence_pct,
        (unsigned)result->min_confidence_pct,
        source,
        result->mirrored ? "true" : "false",
        result->inverted ? "true" : "false",
        (unsigned)result->image_width,
        (unsigned)result->image_height,
        (unsigned)result->bbox_x,
        (unsigned)result->bbox_y,
        (unsigned)result->bbox_w,
        (unsigned)result->bbox_h,
        identity_json,
        hint);
    if (n < 0 || (size_t)n >= cap) {
        buf[cap - 1u] = '\0';
        return -1;
    }
    return n;
}

bool phx_barcode_purpose_from_str(const char *text,
                                  phx_barcode_purpose_t *out) {
    if (!out) return false;
    if (!text || !text[0] || eq_ci(text, "cartridge")) {
        *out = PHX_BARCODE_PURPOSE_CARTRIDGE;
        return true;
    }
    if (eq_ci(text, "any")) {
        *out = PHX_BARCODE_PURPOSE_ANY;
        return true;
    }
    if (eq_ci(text, "factory_pcb") || eq_ci(text, "factory-pcb") ||
        eq_ci(text, "pcb")) {
        *out = PHX_BARCODE_PURPOSE_FACTORY_PCB;
        return true;
    }
    if (eq_ci(text, "reader_sticker") || eq_ci(text, "reader-sticker") ||
        eq_ci(text, "sticker") || eq_ci(text, "udi")) {
        *out = PHX_BARCODE_PURPOSE_READER_STICKER;
        return true;
    }
    return false;
}

const char *phx_barcode_status_str(phx_barcode_status_t status) {
    switch (status) {
        case PHX_BARCODE_OK: return "ok";
        case PHX_BARCODE_ERR_NULL: return "null";
        case PHX_BARCODE_ERR_EMPTY: return "empty";
        case PHX_BARCODE_ERR_UNSUPPORTED_SYMBOLOGY: return "unsupported_symbology";
        case PHX_BARCODE_ERR_LOW_CONFIDENCE: return "low_confidence";
        case PHX_BARCODE_ERR_IDENTITY: return "identity_error";
        case PHX_BARCODE_ERR_WRONG_ROLE: return "wrong_role";
        case PHX_BARCODE_ERR_BUFFER_TOO_SMALL: return "buffer_too_small";
        case PHX_BARCODE_ERR_FORMAT: return "format";
        default: return "unknown";
    }
}

const char *phx_barcode_purpose_str(phx_barcode_purpose_t purpose) {
    switch (purpose) {
        case PHX_BARCODE_PURPOSE_ANY: return "any";
        case PHX_BARCODE_PURPOSE_CARTRIDGE: return "cartridge";
        case PHX_BARCODE_PURPOSE_FACTORY_PCB: return "factory_pcb";
        case PHX_BARCODE_PURPOSE_READER_STICKER: return "reader_sticker";
        default: return "unknown";
    }
}
