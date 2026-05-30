#pragma once

/*
 * Polaris One barcode scan bridge (clean-room).
 *
 * This module is the seam between a future image/ZXing-class decoder backend
 * and the existing identity/onboarding policy. It consumes already-decoded
 * Code128/DataMatrix/QR payload strings plus scan quality metadata, verifies
 * that the decoded identity fits the intended workflow, and emits a
 * patient-data-free JSON summary.
 *
 * It does not decode pixels and does not access camera/NVS/network hardware.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "phx_identity.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_BARCODE_HINT_MAX    80u
#define PHX_BARCODE_SOURCE_MAX  24u

typedef enum {
    PHX_BARCODE_OK = 0,
    PHX_BARCODE_ERR_NULL,
    PHX_BARCODE_ERR_EMPTY,
    PHX_BARCODE_ERR_UNSUPPORTED_SYMBOLOGY,
    PHX_BARCODE_ERR_LOW_CONFIDENCE,
    PHX_BARCODE_ERR_IDENTITY,
    PHX_BARCODE_ERR_WRONG_ROLE,
    PHX_BARCODE_ERR_BUFFER_TOO_SMALL,
    PHX_BARCODE_ERR_FORMAT,
} phx_barcode_status_t;

typedef enum {
    PHX_BARCODE_PURPOSE_ANY = 0,
    PHX_BARCODE_PURPOSE_CARTRIDGE,
    PHX_BARCODE_PURPOSE_FACTORY_PCB,
    PHX_BARCODE_PURPOSE_READER_STICKER,
} phx_barcode_purpose_t;

typedef struct {
    const char *payload;
    phx_identity_symbology_t symbology;
    uint8_t confidence_pct;
    uint8_t min_confidence_pct;
    phx_barcode_purpose_t purpose;
    const char *source;
    bool mirrored;
    bool inverted;
    uint16_t image_width;
    uint16_t image_height;
    uint16_t bbox_x;
    uint16_t bbox_y;
    uint16_t bbox_w;
    uint16_t bbox_h;
} phx_barcode_scan_input_t;

typedef struct {
    phx_barcode_status_t status;
    bool accepted;
    phx_barcode_purpose_t purpose;
    phx_identity_t identity;
    uint8_t confidence_pct;
    uint8_t min_confidence_pct;
    char source[PHX_BARCODE_SOURCE_MAX + 1u];
    bool mirrored;
    bool inverted;
    uint16_t image_width;
    uint16_t image_height;
    uint16_t bbox_x;
    uint16_t bbox_y;
    uint16_t bbox_w;
    uint16_t bbox_h;
    char hint[PHX_BARCODE_HINT_MAX];
} phx_barcode_scan_result_t;

phx_barcode_scan_result_t
phx_barcode_scan_evaluate(const phx_barcode_scan_input_t *input);

int phx_barcode_scan_to_json(const phx_barcode_scan_result_t *result,
                             char *buf,
                             size_t cap);

bool phx_barcode_purpose_from_str(const char *text,
                                  phx_barcode_purpose_t *out);

const char *phx_barcode_status_str(phx_barcode_status_t status);
const char *phx_barcode_purpose_str(phx_barcode_purpose_t purpose);

#ifdef __cplusplus
}
#endif
