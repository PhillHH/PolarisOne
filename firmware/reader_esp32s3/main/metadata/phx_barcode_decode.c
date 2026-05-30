#include "phx_barcode_decode.h"

#include <stdio.h>
#include <string.h>

/* ---- injectable backend (single static seam) ----------------------------- */

static const phx_decode_backend_t *s_backend;

void phx_decode_backend_set(const phx_decode_backend_t *backend) {
    s_backend = backend;
}

bool phx_decode_backend_available(void) {
    return s_backend != NULL && s_backend->decode != NULL;
}

/* ---- helpers ------------------------------------------------------------- */

static void copy_cstr(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0u) return;
    if (!src) src = "";
    size_t i = 0u;
    for (; src[i] && i + 1u < cap; ++i) dst[i] = src[i];
    dst[i] = '\0';
}

/* Minimal JSON string escaper for short diagnostic tokens (source names). */
static size_t json_escape(const char *src, char *dst, size_t cap) {
    size_t need = 0u;
    if (!src) src = "";
    for (size_t i = 0u; src[i]; ++i) {
        unsigned char c = (unsigned char)src[i];
        char tmp[7];
        const char *esc = NULL;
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

static phx_barcode_scan_input_t candidate_to_input(const phx_decode_candidate_t *c,
                                                   const phx_decode_request_t *req) {
    phx_barcode_scan_input_t in;
    memset(&in, 0, sizeof(in));
    in.payload = c->payload;
    in.symbology = c->symbology;
    in.confidence_pct = c->confidence_pct;
    in.min_confidence_pct = req->min_confidence_pct;
    in.purpose = req->purpose;
    in.source = c->source;
    in.mirrored = c->mirrored;
    in.inverted = c->inverted;
    in.image_width = req->width;
    in.image_height = req->height;
    in.bbox_x = c->bbox_x;
    in.bbox_y = c->bbox_y;
    in.bbox_w = c->bbox_w;
    in.bbox_h = c->bbox_h;
    return in;
}

/* ---- decode + selection -------------------------------------------------- */

phx_decode_result_t phx_barcode_decode_run(const phx_decode_request_t *req) {
    phx_decode_result_t r;
    memset(&r, 0, sizeof(r));
    r.selected_index = -1;
    phx_identity_init(&r.selected.identity);

    if (!req) {
        r.status = PHX_DECODE_ERR_NULL;
        return r;
    }
    r.purpose = req->purpose;

    /* 1. Gather candidates: host-provided first, then the backend (if any). */
    phx_decode_candidate_t cands[PHX_DECODE_MAX_CANDIDATES];
    /* Host-provided (already-decoded) candidates take precedence. The pixel-
     * decoder backend is a fallback, used only when NO host candidates were
     * supplied. */
    int n = 0;
    bool backend = phx_decode_backend_available();
    if (req->host_candidates && req->host_candidate_count > 0) {
        for (int i = 0; i < req->host_candidate_count &&
                        n < PHX_DECODE_MAX_CANDIDATES; ++i) {
            cands[n++] = req->host_candidates[i];
        }
    } else if (backend) {
        int got = s_backend->decode(req->roi, req->width, req->height,
                                    req->channels, cands,
                                    PHX_DECODE_MAX_CANDIDATES, s_backend->user);
        if (got > 0) {
            n = (got > PHX_DECODE_MAX_CANDIDATES) ? PHX_DECODE_MAX_CANDIDATES : got;
        }
    }

    if (n == 0) {
        /* Nothing to evaluate. Distinguish "no decoder path at all" from
         * "a decoder/host ran but found nothing" — both are fail-closed. */
        r.status = (!backend && req->host_candidate_count <= 0)
                       ? PHX_DECODE_NOT_AVAILABLE
                       : PHX_DECODE_NO_CANDIDATES;
        return r;
    }

    /* 2. Evaluate each candidate; pick the highest-confidence accepted one. */
    int best = -1;
    uint8_t best_conf = 0u;
    for (int i = 0; i < n; ++i) {
        phx_barcode_scan_input_t in = candidate_to_input(&cands[i], req);
        phx_barcode_scan_result_t ev = phx_barcode_scan_evaluate(&in);

        copy_cstr(r.entries[i].source, sizeof(r.entries[i].source), cands[i].source);
        r.entries[i].symbology = cands[i].symbology;
        r.entries[i].confidence_pct = ev.confidence_pct;
        r.entries[i].status = ev.status;
        r.entries[i].accepted = ev.accepted;

        if (ev.accepted) {
            r.accepted_count++;
            bool take = (best < 0) || (ev.confidence_pct > best_conf);
            if (!take && ev.confidence_pct == best_conf) {
                /* Tie on confidence -> prefer the longer payload; if equal
                 * length too, keep the earlier (first-order) candidate. */
                take = strlen(cands[i].payload) > strlen(cands[best].payload);
            }
            if (take) {
                best = i;
                best_conf = ev.confidence_pct;
                r.selected = ev;
            }
        }
    }

    r.candidate_count = n;
    r.rejected_count = n - r.accepted_count;

    if (best >= 0) {
        r.selected_index = best;
        r.accepted = true;
        r.status = PHX_DECODE_OK;
    } else {
        r.accepted = false;
        r.status = PHX_DECODE_NONE_ACCEPTED;
        /* selected stays zero/identity-initialised; selected_index = -1 */
    }
    return r;
}

/* ---- JSON ---------------------------------------------------------------- */

int phx_barcode_decode_to_json(const phx_decode_result_t *r, char *buf, int cap) {
    if (!r || !buf || cap <= 0) return -1;

    int off = 0;
    int w = snprintf(buf, (size_t)cap,
        "{\"status\":\"%s\",\"accepted\":%s,\"purpose\":\"%s\","
        "\"candidateCount\":%d,\"acceptedCount\":%d,\"rejectedCount\":%d,"
        "\"selectedIndex\":%d,\"selected\":",
        phx_decode_status_str(r->status),
        r->accepted ? "true" : "false",
        phx_barcode_purpose_str(r->purpose),
        r->candidate_count, r->accepted_count, r->rejected_count,
        r->selected_index);
    if (w < 0 || w >= cap) { buf[cap - 1] = '\0'; return -1; }
    off = w;

    if (r->accepted) {
        int m = phx_barcode_scan_to_json(&r->selected, buf + off, (size_t)(cap - off));
        if (m < 0) { buf[cap - 1] = '\0'; return -1; }
        off += m;
    } else {
        if (off + 4 >= cap) { buf[cap - 1] = '\0'; return -1; }
        memcpy(buf + off, "null", 4u);
        off += 4;
    }

    w = snprintf(buf + off, (size_t)(cap - off), ",\"rejected\":[");
    if (w < 0 || w >= cap - off) { buf[cap - 1] = '\0'; return -1; }
    off += w;

    bool first = true;
    for (int i = 0; i < r->candidate_count; ++i) {
        if (r->entries[i].accepted) continue;
        char src[PHX_DECODE_SOURCE_MAX * 6u + 1u];
        (void)json_escape(r->entries[i].source, src, sizeof(src));
        w = snprintf(buf + off, (size_t)(cap - off),
            "%s{\"source\":\"%s\",\"symbology\":\"%s\",\"confidencePct\":%u,"
            "\"status\":\"%s\"}",
            first ? "" : ",",
            src,
            phx_identity_symbology_str(r->entries[i].symbology),
            (unsigned)r->entries[i].confidence_pct,
            phx_barcode_status_str(r->entries[i].status));
        if (w < 0 || w >= cap - off) { buf[cap - 1] = '\0'; return -1; }
        off += w;
        first = false;
    }

    w = snprintf(buf + off, (size_t)(cap - off), "],\"patientData\":false}");
    if (w < 0 || w >= cap - off) { buf[cap - 1] = '\0'; return -1; }
    off += w;
    return off;
}

const char *phx_decode_status_str(phx_decode_status_t s) {
    switch (s) {
        case PHX_DECODE_OK:            return "ok";
        case PHX_DECODE_NONE_ACCEPTED: return "none_accepted";
        case PHX_DECODE_NO_CANDIDATES: return "no_candidates";
        case PHX_DECODE_NOT_AVAILABLE: return "not_available";
        case PHX_DECODE_ERR_NULL:      return "null";
        default:                       return "unknown";
    }
}
