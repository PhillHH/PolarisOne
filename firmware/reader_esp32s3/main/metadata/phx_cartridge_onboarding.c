#include "phx_cartridge_onboarding.h"

#include <stdio.h>
#include <string.h>

static void copy_hint(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0u) return;
    if (!src) src = "";
    size_t i = 0u;
    for (; src[i] && i + 1u < cap; ++i) dst[i] = src[i];
    dst[i] = '\0';
}

static phx_onboard_result_t make_result(phx_onboard_resolution_t resolution,
                                        const char *hint) {
    phx_onboard_result_t r;
    memset(&r, 0, sizeof(r));
    r.resolution = resolution;
    r.can_measure = resolution == PHX_ONBOARD_READY_OFFLINE;
    r.needs_metadata_import = resolution == PHX_ONBOARD_NEED_METADATA_IMPORT;
    copy_hint(r.hint, sizeof(r.hint), hint);
    return r;
}

phx_onboard_result_t phx_cartridge_onboarding_evaluate(const phx_onboard_input_t *input) {
    if (!input || !input->cache || !input->identity ||
        !input->test_name || input->test_name[0] == '\0') {
        return make_result(PHX_ONBOARD_BLOCK_BAD_IDENTITY,
                           "missing cartridge identity or test");
    }

    phx_identity_cartridge_check_t id_check =
        phx_identity_check_cartridge(input->identity,
                                     input->expected,
                                     input->current_year,
                                     input->current_month,
                                     input->current_day);

    phx_onboard_result_t out;
    if (id_check.acceptance == PHX_ID_ACCEPT_MISSING ||
        id_check.acceptance == PHX_ID_ACCEPT_INVALID) {
        out = make_result(PHX_ONBOARD_BLOCK_BAD_IDENTITY,
                          "scan a valid cartridge barcode");
        out.identity_check = id_check;
        return out;
    }
    if (id_check.acceptance == PHX_ID_ACCEPT_EXPIRED) {
        out = make_result(PHX_ONBOARD_BLOCK_EXPIRED_CARTRIDGE,
                          "cartridge expired");
        out.identity_check = id_check;
        return out;
    }
    if (id_check.acceptance == PHX_ID_ACCEPT_WRONG_TYPE) {
        out = make_result(PHX_ONBOARD_BLOCK_WRONG_TYPE,
                          "wrong cartridge type for this run");
        out.identity_check = id_check;
        return out;
    }

    phx_meta_decision_t meta =
        phx_meta_cache_lookup(input->cache,
                              input->identity,
                              input->test_name,
                              input->current_year,
                              input->current_month,
                              input->current_day);

    switch (meta.resolution) {
        case PHX_META_RES_CACHE_HIT:
            out = make_result(PHX_ONBOARD_READY_OFFLINE,
                              "cartridge ready; local metadata found");
            break;
        case PHX_META_RES_CACHE_MISS_NEED_CLOUD:
            out = make_result(PHX_ONBOARD_NEED_METADATA_IMPORT,
                              "import metadata for this LOT/REF before measuring");
            break;
        case PHX_META_RES_UNSUPPORTED_TEST:
            out = make_result(PHX_ONBOARD_BLOCK_METADATA_UNSUPPORTED,
                              "unsupported test metadata");
            break;
        case PHX_META_RES_EXPIRED_METADATA:
            out = make_result(PHX_ONBOARD_BLOCK_METADATA_EXPIRED,
                              "metadata expired; refresh required");
            break;
        case PHX_META_RES_IDENTITY_MISMATCH:
            out = make_result(PHX_ONBOARD_BLOCK_METADATA_MISMATCH,
                              "metadata does not match cartridge identity");
            break;
        case PHX_META_RES_INVALID_METADATA:
        default:
            out = make_result(PHX_ONBOARD_BLOCK_METADATA_INVALID,
                              "invalid metadata or cartridge identity");
            break;
    }

    out.identity_check = id_check;
    out.metadata_decision = meta;
    out.qc_run = id_check.qc_run;
    return out;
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

int phx_cartridge_onboarding_to_json(const phx_onboard_result_t *result,
                                     char *buf,
                                     size_t cap) {
    if (!result || !buf || cap == 0u) return -1;

    char identity_json[192];
    char metadata_json[512];
    char hint[PHX_ONBOARD_HINT_MAX * 6u + 1u];
    size_t written = 0u;
    if (phx_identity_cartridge_check_to_json(&result->identity_check,
                                             identity_json,
                                             sizeof(identity_json),
                                             &written) != PHX_ID_OK) {
        return -1;
    }
    if (phx_meta_decision_to_json(&result->metadata_decision,
                                  metadata_json,
                                  sizeof(metadata_json),
                                  &written) != PHX_META_OK) {
        return -1;
    }
    (void)json_escape(result->hint, hint, sizeof(hint));

    int n = snprintf(buf, cap,
        "{\"resolution\":\"%s\",\"canMeasure\":%s,"
        "\"needsMetadataImport\":%s,\"qcRun\":%s,"
        "\"identity\":%s,\"metadata\":%s,\"hint\":\"%s\","
        "\"patientData\":false}",
        phx_onboard_resolution_str(result->resolution),
        result->can_measure ? "true" : "false",
        result->needs_metadata_import ? "true" : "false",
        result->qc_run ? "true" : "false",
        identity_json,
        metadata_json,
        hint);
    if (n < 0 || (size_t)n >= cap) {
        buf[cap - 1u] = '\0';
        return -1;
    }
    return n;
}

const char *phx_onboard_resolution_str(phx_onboard_resolution_t resolution) {
    switch (resolution) {
        case PHX_ONBOARD_READY_OFFLINE: return "ready_offline";
        case PHX_ONBOARD_NEED_METADATA_IMPORT: return "need_metadata_import";
        case PHX_ONBOARD_BLOCK_BAD_IDENTITY: return "blocked_bad_identity";
        case PHX_ONBOARD_BLOCK_EXPIRED_CARTRIDGE: return "blocked_expired_cartridge";
        case PHX_ONBOARD_BLOCK_WRONG_TYPE: return "blocked_wrong_type";
        case PHX_ONBOARD_BLOCK_METADATA_UNSUPPORTED: return "blocked_metadata_unsupported";
        case PHX_ONBOARD_BLOCK_METADATA_EXPIRED: return "blocked_metadata_expired";
        case PHX_ONBOARD_BLOCK_METADATA_INVALID: return "blocked_metadata_invalid";
        case PHX_ONBOARD_BLOCK_METADATA_MISMATCH: return "blocked_metadata_mismatch";
        default: return "unknown";
    }
}
