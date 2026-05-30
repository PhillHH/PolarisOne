#pragma once

/*
 * Polaris One barcode/image decode bridge (clean-room, C-152).
 *
 * This is the multi-candidate decode layer that sits ABOVE phx_barcode_scan
 * (C-150). It collects barcode decode candidates from either an injectable
 * pixel-decoder backend (a future ZXing-class library, given a camera/host ROI)
 * or from host-provided already-decoded candidates, then:
 *
 *   - runs every candidate through phx_barcode_scan_evaluate() (symbology,
 *     confidence, identity parse, workflow-role match);
 *   - selects the best ACCEPTED candidate (highest confidence, non-empty
 *     payload, role matching the requested purpose);
 *   - reports the rejected candidates and why, plus the normalized identity of
 *     the selected one.
 *
 * It does NOT decode pixels itself and it never touches camera/NVS/network
 * hardware. Without a backend AND without host candidates it returns
 * `not_available` (fail-closed, no crash). Output JSON is patient-data-free.
 *
 * Regulatory scope (IVDR Class A): traceability plumbing only. No diagnosis,
 * no AI, no clinical interpretation, no patient data.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "phx_barcode_scan.h"
#include "phx_identity.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_DECODE_MAX_CANDIDATES  8
#define PHX_DECODE_PAYLOAD_MAX     PHX_ID_RAW_MAX          /* 128 */
#define PHX_DECODE_SOURCE_MAX      PHX_BARCODE_SOURCE_MAX  /* 24  */

typedef enum {
    PHX_DECODE_OK = 0,          /* at least one candidate accepted */
    PHX_DECODE_NONE_ACCEPTED,   /* candidates produced, none passed evaluate */
    PHX_DECODE_NO_CANDIDATES,   /* a decoder/host ran but produced nothing */
    PHX_DECODE_NOT_AVAILABLE,   /* no backend and no host candidates */
    PHX_DECODE_ERR_NULL,        /* NULL request */
} phx_decode_status_t;

/* One raw decode candidate, before evaluation. Owns its payload/source bytes so
 * the backend can fill a caller-provided array without lifetime concerns. */
typedef struct {
    char                     payload[PHX_DECODE_PAYLOAD_MAX + 1u];
    phx_identity_symbology_t symbology;
    uint8_t                  confidence_pct;       /* 0..100; 0 -> evaluator default */
    char                     source[PHX_DECODE_SOURCE_MAX + 1u];
    bool                     mirrored;
    bool                     inverted;
    uint16_t                 bbox_x;
    uint16_t                 bbox_y;
    uint16_t                 bbox_w;
    uint16_t                 bbox_h;
} phx_decode_candidate_t;

/* Injectable pixel-decoder backend seam. `decode` is handed an ROI and fills up
 * to `max_out` candidates, returning the count written (0..max_out) or -1 if it
 * cannot decode. A real implementation (ZXing-class) is out of scope here; the
 * host tests register a mock. */
typedef struct {
    int (*decode)(const uint8_t *roi, uint16_t width, uint16_t height,
                  uint8_t channels, phx_decode_candidate_t *out, int max_out,
                  void *user);
    void *user;
} phx_decode_backend_t;

/* Register / clear the backend. NULL clears it (back to not_available). */
void phx_decode_backend_set(const phx_decode_backend_t *backend);
bool phx_decode_backend_available(void);

/* A decode request. `roi` may be NULL for the host-candidate-only path. */
typedef struct {
    const uint8_t        *roi;          /* optional ROI for the backend */
    uint16_t              width;
    uint16_t              height;
    uint8_t               channels;     /* 1 = grayscale, 3 = RGB */
    phx_barcode_purpose_t purpose;      /* cartridge / factory_pcb / sticker / any */
    uint8_t               min_confidence_pct;        /* 0 -> evaluator default (60) */
    const phx_decode_candidate_t *host_candidates;   /* optional injected candidates */
    int                   host_candidate_count;
} phx_decode_request_t;

/* Compact per-candidate summary (drives the rejected list / audit trail). */
typedef struct {
    char                     source[PHX_DECODE_SOURCE_MAX + 1u];
    phx_identity_symbology_t symbology;
    uint8_t                  confidence_pct;
    phx_barcode_status_t     status;    /* phx_barcode_scan_evaluate() verdict */
    bool                     accepted;
} phx_decode_entry_t;

typedef struct {
    phx_decode_status_t       status;
    bool                      accepted;
    phx_barcode_purpose_t     purpose;
    int                       candidate_count;
    int                       accepted_count;
    int                       rejected_count;
    int                       selected_index;   /* into entries[]; -1 if none */
    phx_barcode_scan_result_t selected;         /* valid only when accepted */
    phx_decode_entry_t        entries[PHX_DECODE_MAX_CANDIDATES];
} phx_decode_result_t;

/* Pure, deterministic. Gathers candidates (host first, then backend), evaluates
 * each, selects the best accepted one. Never accesses hardware. */
phx_decode_result_t phx_barcode_decode_run(const phx_decode_request_t *req);

/* Serialise the result as a patient-data-free JSON object. Returns bytes
 * written (excluding NUL) or -1 on a bad argument / truncation. */
int phx_barcode_decode_to_json(const phx_decode_result_t *result, char *buf, int cap);

const char *phx_decode_status_str(phx_decode_status_t s);

#ifdef __cplusplus
}
#endif
