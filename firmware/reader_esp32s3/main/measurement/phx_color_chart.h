#pragma once

/*
 * Phoenix color chart detection and 3x3 correction matrix solver.
 *
 * Clean-room implementation of the camera color calibration step.
 * The cartridge ships with N reference patches of known RGB values.
 * The camera captures these patches through the same optical path
 * used for measurement. We extract the mean R/G/B per patch, then
 * solve the least-squares system to find the 3x3 correction matrix M
 * such that:
 *
 *      [r_ref]      [r_measured]
 *      [g_ref] = M  [g_measured]
 *      [b_ref]      [b_measured]
 *
 * The least-squares solution comes from M = (R_ref * R_m^T) *
 * inv(R_m * R_m^T). Math from open numerical-methods literature.
 *
 * No proprietary chart layout or vendor patch values are carried over.
 * The expected reference colors are supplied at runtime from the
 * calibration profile.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "phx_measurement.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_COLOR_CHART_MAX_PATCHES 16u

typedef struct {
    uint16_t x;       /* top-left in image pixels */
    uint16_t y;
    uint16_t w;
    uint16_t h;
} phx_chart_rect_t;

typedef struct {
    phx_chart_rect_t rect;
    uint8_t          ref_r;   /* expected RGB */
    uint8_t          ref_g;
    uint8_t          ref_b;
} phx_chart_patch_def_t;

typedef struct {
    uint8_t          ref_r;
    uint8_t          ref_g;
    uint8_t          ref_b;
    uint8_t          measured_r;
    uint8_t          measured_g;
    uint8_t          measured_b;
    bool             saturated;
    bool             too_few_pixels;
} phx_chart_patch_result_t;

typedef struct {
    uint8_t                   patch_count;
    phx_chart_patch_def_t     patches[PHX_COLOR_CHART_MAX_PATCHES];
} phx_chart_layout_t;

typedef struct {
    uint8_t                   patch_count;
    phx_chart_patch_result_t  patches[PHX_COLOR_CHART_MAX_PATCHES];
    float                     correction_matrix[9]; /* row-major */
    float                     residual_rms;          /* RMS error after fit */
    bool                      matrix_valid;
} phx_chart_calibration_t;

typedef struct {
    float slope_r;
    float offset_r;
    float r2_r;
    float slope_g;
    float offset_g;
    float r2_g;
    float slope_b;
    float offset_b;
    float r2_b;
    float min_r2;
    uint8_t used_patches;
    bool valid;
} phx_chart_linear_rgb_cal_t;

/* Extract per-patch RGB means from a packed RGB888 image (3 bytes per
 * pixel, row-major). The grayscale phx_image_t used elsewhere is for
 * the measurement strip; here we need color. */
esp_err_t phx_chart_extract_means(const uint8_t *rgb888,
                                  uint16_t width, uint16_t height,
                                  const phx_chart_layout_t *layout,
                                  phx_chart_calibration_t *out);

/* Given measured/expected RGB triples in the calibration struct,
 * solve for the 3x3 correction matrix. Returns ESP_OK + writes the
 * matrix; ESP_ERR_INVALID_STATE if the linear system is singular. */
esp_err_t phx_chart_solve_matrix(phx_chart_calibration_t *cal);

/* Apply a 3x3 correction matrix to a single RGB pixel. */
void phx_chart_apply_matrix(const float matrix[9],
                            uint8_t in_r, uint8_t in_g, uint8_t in_b,
                            uint8_t *out_r, uint8_t *out_g, uint8_t *out_b);

/* Convenience: take a layout + image, extract, solve, fill calibration. */
esp_err_t phx_chart_calibrate(const uint8_t *rgb888,
                              uint16_t width, uint16_t height,
                              const phx_chart_layout_t *layout,
                              phx_chart_calibration_t *out);

/* Solve an independent y = slope*x + offset fit for R/G/B channels, where
 * x is measured channel intensity and y is the reference channel intensity.
 * This complements the 3x3 matrix solver with the factory-style per-channel
 * linearity check used for chart acceptance. `min_r2` defaults to 0.98 when
 * passed as <= 0. */
esp_err_t phx_chart_solve_linear_rgb(const phx_chart_calibration_t *cal,
                                     float min_r2,
                                     phx_chart_linear_rgb_cal_t *out);

void phx_chart_apply_linear_rgb(const phx_chart_linear_rgb_cal_t *cal,
                                uint8_t in_r, uint8_t in_g, uint8_t in_b,
                                uint8_t *out_r, uint8_t *out_g, uint8_t *out_b);

/* ------------------------------------------------------------------ *
 * Chart quality metrics.
 *
 * Phoenix's canonical 11-strip color chart (see PHX_COLOR_CHART in
 * phoenix_model.c) repeats the dark patch twice (#0, #5) and the
 * white patch three times (#1, #6, #10). Comparing the repeats lets
 * us detect drift across the plate; comparing the gold-nanoparticle
 * patch (#2) against the white reference gives the absolute LFT
 * signal reference; the red patch (#9) is the hemoglobin reference.
 *
 * These metrics are independent of the 3x3 correction matrix and
 * are checked as a quality gate after extraction.
 *
 * The role assignments (which indices are dark / white / gold /
 * hemoglobin) are passed in by the caller — the function is generic
 * over any chart layout. The convenience helper
 * `phx_chart_quality_11strip()` plugs in the canonical assignment.
 * ------------------------------------------------------------------ */

typedef struct {
    float dark_drift;            /* max-normalised drift across dark patches, 0..1 */
    float white_drift;           /* max-normalised drift across white patches, 0..1 */
    float gold_np_reference;     /* mean greyscale intensity of the gold patch */
    float gold_np_to_white_ratio;/* gold mean / white mean — LFT signal anchor */
    float hemoglobin_reference;  /* red-channel intensity of the hemoglobin patch */
    float linearity_r_squared;   /* R² of measured vs reference greyscale */
    bool  is_valid;              /* drift below thresholds and R² > 0.95 */
} phx_chart_quality_t;

/* Compute quality metrics from a populated calibration struct.
 * `dark_indices` / `white_indices` may each list up to 4 entries.
 * `gold_index` / `hemoglobin_index` are single indices (use 0xFF to
 * skip either). Returns ESP_OK on success; ESP_ERR_INVALID_ARG on
 * out-of-range indices or missing patches. */
esp_err_t phx_chart_compute_quality(const phx_chart_calibration_t *cal,
                                    const uint8_t *dark_indices, uint8_t n_dark,
                                    const uint8_t *white_indices, uint8_t n_white,
                                    uint8_t gold_index,
                                    uint8_t hemoglobin_index,
                                    phx_chart_quality_t *out);

/* Convenience for the canonical 11-strip plate:
 *   dark   = strips 0, 5
 *   white  = strips 1, 6, 10
 *   gold   = strip 2
 *   hemo   = strip 9
 * The calibration struct must have exactly 11 patches. */
esp_err_t phx_chart_quality_11strip(const phx_chart_calibration_t *cal,
                                    phx_chart_quality_t *out);

#ifdef __cplusplus
}
#endif
