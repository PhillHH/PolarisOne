#pragma once

/*
 * Polaris One — 2-point linear runtime quantitation (clean-room, A18).
 *
 * The predecessor's QC procedure quantifies at runtime with a simple 2-point
 * linear fit taken from a LOW and a HIGH QC-anchor cartridge: read the raw
 * signal y at each known concentration x, fit
 *
 *     slope  = (x_high - x_low) / (y_high - y_low)
 *     offset = x_low - slope * y_low
 *     x      = clamp(slope * y_raw + offset, >= 0)
 *
 * The full 5PL coefficients in the lot/project file are LOT characterization
 * metadata; the runtime path can be one of three selectable modes:
 *   - 5PL_RAW       : invert the lot 5PL on the raw signal (phx_concentration)
 *   - 5PL_ADAPTIVE  : 5PL + validation-point correction (phx_cal_correct)
 *   - LINEAR_2POINT : this module — robust fallback when only two anchors exist
 *
 * This module provides the LINEAR mode and the selectable-mode enum so the
 * assay/catalog can record which path to use; the 5PL modes live in
 * phx_concentration. Pure, deterministic — no AI, IVDR Class A safe.
 */

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Runtime quantitation method selector (recorded per assay). */
typedef enum {
    PHX_QUANT_MODE_5PL_RAW = 0,    /* invert the lot 5PL on the raw signal */
    PHX_QUANT_MODE_5PL_ADAPTIVE,   /* 5PL then validation-point correction */
    PHX_QUANT_MODE_LINEAR_2POINT,  /* 2-point linear from low/high QC anchors */
} phx_quant_mode_t;

/* One (raw signal, known concentration) anchor. */
typedef struct {
    float y;   /* raw signal at the anchor */
    float x;   /* known concentration at the anchor */
} phx_linear_anchor_t;

typedef struct {
    float slope;
    float offset;
    bool  valid;
} phx_linear_cal_t;

/* Fit slope/offset from a low and a high anchor. valid == false when an input
 * is non-finite or the two anchors share the same signal (slope undefined). */
phx_linear_cal_t phx_linear_fit_2point(phx_linear_anchor_t low,
                                       phx_linear_anchor_t high);

/* Apply the linear calibration to a raw signal. Returns the concentration
 * clamped to >= 0, or -1.0f (invalid sentinel) when the calibration is invalid
 * or y_raw is non-finite — mirrors phx_5pl_invert's invalid convention. */
float phx_linear_apply(const phx_linear_cal_t *cal, float y_raw);

const char *phx_quant_mode_str(phx_quant_mode_t mode);

#ifdef __cplusplus
}
#endif
