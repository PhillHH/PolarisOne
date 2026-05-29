#pragma once

/*
 * Polaris One — multi-stage calibration correction (clean-room).
 *
 * A lot-specific 5PL curve converts a raw signal into a first-pass
 * concentration X_raw. Real instruments still drift from that ideal:
 * the individual optical bench has a systematic offset/gain, and each
 * assay lot can show a residual non-linearity the 5PL alone does not
 * capture. This module layers two DETERMINISTIC correction stages on
 * top of the 5PL result:
 *
 *   Stage 1 — device correction:
 *     A factory/service-derived low-order polynomial that compensates
 *     the individual optical system:  X1 = poly(X_raw).
 *
 *   Stage 2 — assay validation-point correction:
 *     The device stores validation points {signal-derived X_raw_i,
 *     expected_x_i} spanning the measuring range. A least-squares fit
 *     (linear or quadratic) of expected_x against X_raw_i yields a
 *     correction that is applied in normal operation:  X2 = poly(X1).
 *
 * Both stages are plain polynomial regression / evaluation — fully
 * auditable, no learning, no model that adapts at runtime. This is the
 * Class-A-safe subset of the predecessor's "adaptive calibration"
 * concept: the optional on-device ML-correction variant is intentionally
 * NOT implemented, because an adaptive/learning corrector would
 * jeopardise the IVDR Class A classification (COORDINATION.md Ground
 * Rule 7). The quantitative result remains owned by deterministic math.
 *
 * Single precision throughout (ESP32-S3 FPU). The regression solves the
 * normal equations for degree 1 or 2 directly — no heap, no BLAS.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_CAL_MAX_DEGREE        2      /* linear or quadratic */
#define PHX_CAL_MAX_VALID_POINTS  16

typedef struct {
    /* y = c0 + c1*x + c2*x^2 ; unused high terms are 0, so a linear
     * correction is just c2 == 0. degree records the intended order. */
    float   c[PHX_CAL_MAX_DEGREE + 1];
    uint8_t degree;     /* 1 or 2 */
    bool    valid;
} phx_cal_poly_t;

typedef struct {
    float raw_x;        /* X_raw (or X after stage 1) for this standard */
    float expected_x;   /* the true concentration of the standard */
} phx_cal_valid_point_t;

typedef struct {
    phx_cal_poly_t device;   /* stage 1 (optional) */
    phx_cal_poly_t assay;    /* stage 2 (optional) */
} phx_cal_correction_t;

/* Identity polynomial: y = x (degree 1, c1 = 1). */
phx_cal_poly_t phx_cal_poly_identity(void);

/* Evaluate y = c0 + c1*x + c2*x^2. A poly with valid == false acts as
 * the identity (returns x), so an absent stage is a clean pass-through. */
float phx_cal_poly_eval(const phx_cal_poly_t *p, float x);

/* Least-squares fit of `expected_x` against `raw_x` over n points.
 * degree must be 1 or 2 and n must be >= degree+1. Returns true on a
 * numerically valid fit (writes `out`); false leaves out->valid = false.
 * On a perfectly singular system (e.g. all raw_x identical) returns
 * false. */
bool phx_cal_fit(const phx_cal_valid_point_t *points, uint8_t n,
                 uint8_t degree, phx_cal_poly_t *out);

/* Apply the full chain: X2 = assay(device(x_raw)). Absent/invalid stages
 * pass through unchanged. */
float phx_cal_apply(const phx_cal_correction_t *corr, float x_raw);

/* Convenience: build the assay stage from validation points and store it
 * into `corr->assay`. The device stage is left untouched. Returns the
 * fit success. */
bool phx_cal_build_assay_stage(phx_cal_correction_t *corr,
                               const phx_cal_valid_point_t *points,
                               uint8_t n, uint8_t degree);

#ifdef __cplusplus
}
#endif
