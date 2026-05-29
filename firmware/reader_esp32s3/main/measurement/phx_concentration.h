#pragma once

/*
 * Phoenix concentration math — clean-room implementation.
 *
 * The 5-parameter logistic (5PL) curve is the standard quantitative
 * binding-curve model used in lateral-flow and ELISA immunoassay
 * analysis. The general form is from open scientific literature:
 *
 *      y = D + (A - D) / (1 + (x / C)^B)^G
 *
 *   A  upper asymptote
 *   D  lower asymptote
 *   C  inflection / EC50
 *   B  Hill slope
 *   G  asymmetry factor (G = 1 collapses to 4PL)
 *
 * The inverse, used to compute analyte concentration from a measured
 * signal, is the closed form:
 *
 *      x = C * ( ((A - D) / (y - D))^(1/G) - 1 )^(1/B)
 *
 * Phoenix exposes:
 *   - forward and inverse evaluation,
 *   - per-line signal models (control alone, test/control ratio,
 *     test-minus-control),
 *   - cutoff classification against an ordered range table.
 *
 * No proprietary code or coefficients were carried over; values are
 * supplied at runtime by the cartridge metadata or a project file.
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_cal_correct.h"
#include "phx_measurement.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float a;   /* upper asymptote */
    float b;   /* Hill slope */
    float c;   /* EC50 / inflection */
    float d;   /* lower asymptote */
    float g;   /* asymmetry, 1.0 = 4PL */
} phx_5pl_coeff_t;

typedef enum {
    PHX_SIGNAL_TEST_ONLY = 0,     /* y = test_line.area */
    PHX_SIGNAL_TEST_DIV_CTRL,     /* y = test/control area ratio */
    PHX_SIGNAL_TEST_MINUS_CTRL,   /* y = test - control */
    PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL, /* y = test/control passed through div5PL */
    PHX_SIGNAL_TEST_DIV_BLANK,    /* y = BL > 0 ? (BL - test) / BL : 0 */
} phx_signal_type_t;

typedef enum {
    PHX_SIGNAL_CHANNEL_ALL = 0,
    PHX_SIGNAL_CHANNEL_RED,
    PHX_SIGNAL_CHANNEL_GREEN,
    PHX_SIGNAL_CHANNEL_BLUE,
} phx_signal_channel_t;

typedef enum {
    PHX_CUTOFF_AVERAGE = 0,
    PHX_CUTOFF_THRESHOLD,
    PHX_CUTOFF_NONE,
} phx_cutoff_mode_t;

typedef struct {
    float   high_boundary;      /* exclusive upper bound; the matching range is
                                   the first whose high_boundary is above concentration */
    uint8_t result_code;        /* 0..63 application-defined classification */
    bool    is_normal;
    bool    hide_concentration;
} phx_range_t;

typedef struct {
    phx_5pl_coeff_t all;
    phx_5pl_coeff_t red;
    phx_5pl_coeff_t green;
    phx_5pl_coeff_t blue;
    bool has_all;
    bool has_red;
    bool has_green;
    bool has_blue;
} phx_5pl_channel_set_t;

typedef struct {
    phx_5pl_channel_set_t test;
    phx_5pl_channel_set_t control;
    phx_5pl_channel_set_t div;
    phx_5pl_channel_set_t blank_div;
} phx_5pl_signal_sets_t;

typedef struct {
    float r; /* dry-chem height channel */
    float g; /* dry-chem raw value channel */
    float b; /* dry-chem integral channel */
} phx_rgb_signal_t;

typedef struct {
    phx_5pl_coeff_t   test_coeff;
    phx_5pl_coeff_t   control_coeff;
    phx_5pl_coeff_t   div_coeff;       /* used when signal_type == DIV_CTRL_RATIO_5PL */
    phx_5pl_signal_sets_t channel_coeffs;
    phx_signal_type_t signal_type;
    phx_signal_channel_t signal_channel;
    phx_cutoff_mode_t cutoff_mode;
    float             cutoff_threshold;
    uint8_t           range_count;
    phx_range_t       ranges[8];
    float             low_boundary;     /* values below clamp to 0 with code 0 */
    bool              has_control_coeff;
    bool              has_div_coeff;
    bool              has_channel_coeffs;
    bool              has_cal_correction;
    phx_cal_correction_t cal_correction;
} phx_assay_model_t;

typedef struct {
    float   raw_signal;
    float   concentration;
    uint8_t result_code;
    bool    is_normal;
    bool    hide_concentration;
    bool    below_low_boundary;
    bool    above_curve;
    bool    blank_required;
    bool    blank_missing;
    float   blank_signal;
    bool    valid;
} phx_quant_result_t;

typedef struct {
    uint32_t measured_at_ms;
    float    signal;
    bool     valid;
} phx_blank_reference_t;

typedef struct {
    bool     found;
    uint8_t  index;
    uint32_t age_ms;
    float    signal;
} phx_blank_match_t;

/* Math primitives. Both work in single precision for ESP32-S3 FPU. */
float phx_5pl_eval(const phx_5pl_coeff_t *c, float x);
float phx_5pl_invert(const phx_5pl_coeff_t *c, float y);

const phx_5pl_coeff_t *phx_5pl_channel_select(
    const phx_5pl_channel_set_t *set,
    phx_signal_channel_t channel);

void phx_5pl_channel_set_all(phx_5pl_channel_set_t *set,
                             const phx_5pl_coeff_t *coeff);

void phx_5pl_channel_set_one(phx_5pl_channel_set_t *set,
                             phx_signal_channel_t channel,
                             const phx_5pl_coeff_t *coeff);

phx_rgb_signal_t phx_dry_chem_rgb_signal(float height,
                                         float value,
                                         float integral);

phx_rgb_signal_t phx_dry_chem_rgb_signal_from_peak(const phx_peak_t *peak);

float phx_compute_signal(const phx_assay_model_t *model,
                         const phx_strip_result_t *measurement);

float phx_compute_signal_with_blank(const phx_assay_model_t *model,
                                    const phx_strip_result_t *measurement,
                                    const phx_blank_reference_t *blank);

float phx_compute_tl_div_bl(float test_signal, float blank_signal);

phx_blank_match_t phx_find_corresponding_blank(
    const phx_blank_reference_t *blanks,
    uint8_t count,
    uint32_t test_measured_at_ms,
    uint32_t max_age_ms);

phx_quant_result_t phx_classify_concentration(const phx_assay_model_t *model,
                                              float concentration);

phx_quant_result_t phx_quantify(const phx_assay_model_t *model,
                                const phx_strip_result_t *measurement);

phx_quant_result_t phx_quantify_with_blank(const phx_assay_model_t *model,
                                           const phx_strip_result_t *measurement,
                                           const phx_blank_reference_t *blank);

/* ------------------------------------------------------------------ *
 * On-device 5PL curve fitter (Levenberg-Marquardt).
 *
 * Used by factory bring-up and by lot-specific recalibration when the
 * cartridge metadata exposes per-lot calibration points instead of a
 * fully-specified 5PL coefficient set. The algorithm is the textbook
 * Levenberg-Marquardt non-linear least-squares fit (Marquardt, 1963;
 * Numerical Recipes §15.5) with a numerical Jacobian. No proprietary
 * code or constants are carried over.
 *
 * The fitter operates in single precision because the ESP32-S3 FPU is
 * single-precision; for the 4..12 calibration points typical of a
 * lateral-flow lot, that is sufficient. If a future host-side tool
 * needs higher precision, it can compile the same source with
 * PHX_5PL_FIT_USE_DOUBLE defined.
 * ------------------------------------------------------------------ */

#define PHX_5PL_MAX_FIT_POINTS 12
#define PHX_5PL_DXSTUDIO_MIN_FIT_POINTS 6
#define PHX_BLANK_MAX_AGE_MS (7u * 60u * 1000u)
#define PHX_BLANK_NO_MATCH_INDEX 0xFFu

typedef struct {
    float concentration;   /* x — known analyte concentration of the standard */
    float signal;          /* y — measured signal for that standard */
} phx_5pl_cal_point_t;

typedef struct {
    phx_5pl_coeff_t coeff;     /* fitted curve */
    float           r_squared; /* coefficient of determination */
    float           rss;       /* residual sum of squares */
    uint16_t        iterations;
    bool            converged;
} phx_5pl_fit_result_t;

/* Fit a 5PL curve to `n` calibration points (4..PHX_5PL_MAX_FIT_POINTS).
 * Returns true if a numerically valid curve was produced (regardless of
 * R² — the caller decides what quality bar to enforce). On false, the
 * output struct is zero-initialised. `max_iter` is typically 50..200. */
bool phx_5pl_fit(const phx_5pl_cal_point_t *points,
                 uint8_t                    n,
                 uint16_t                   max_iter,
                 phx_5pl_fit_result_t      *out);

/* DX Studio-compatible policy gate: the observed host workflow only
 * materializes 5PL coefficients after at least six distinct concentration
 * groups. Use this wrapper for lot/project coefficient generation; keep
 * phx_5pl_fit() available for diagnostics and engineering experiments. */
bool phx_5pl_fit_dxstudio_policy(const phx_5pl_cal_point_t *points,
                                 uint8_t                    n,
                                 uint16_t                   max_iter,
                                 phx_5pl_fit_result_t      *out);

/* Sum of squared residuals for an existing coefficient set against a
 * point set. Exposed for diagnostics / lot-acceptance gates. */
float phx_5pl_residual_ss(const phx_5pl_coeff_t      *coeff,
                          const phx_5pl_cal_point_t  *points,
                          uint8_t                     n);

#ifdef __cplusplus
}
#endif
