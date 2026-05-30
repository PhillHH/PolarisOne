#pragma once

/*
 * Phoenix measurement pipeline — clean-room implementation.
 *
 * Analyzes a grayscale strip image and produces control/test line
 * intensities and a ratio. Implemented from first principles of lateral
 * flow image analysis (transmitted-light dip detection on a 1D profile).
 * No proprietary code was ported into this file.
 */

#include <stdbool.h>
#include <stdint.h>

#include "phoenix_model.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_MAX_PROFILE_LEN 2048
#define PHX_MAX_PEAKS_PER_STRIP 8

typedef enum {
    PHX_AXIS_HORIZONTAL = 0,
    PHX_AXIS_VERTICAL = 1,
} phx_axis_t;

typedef enum {
    PHX_MEAS_OK = 0,
    PHX_MEAS_ERR_BAD_ROI = 1,
    PHX_MEAS_ERR_NULL_INPUT = 2,
    PHX_MEAS_ERR_NO_CONTROL = 3,
    PHX_MEAS_ERR_LOW_SNR = 4,
    PHX_MEAS_ERR_SATURATED = 5,
    PHX_MEAS_ERR_TOO_FEW_PIXELS = 6,
    PHX_MEAS_ERR_PROFILE_OVERFLOW = 7,
    PHX_MEAS_ERR_BAD_IMAGE = 8,
} phx_measurement_error_t;

typedef struct {
    const uint8_t *pixels;
    uint16_t width;
    uint16_t height;
} phx_image_t;

typedef struct {
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    phx_axis_t axis;
} phx_strip_roi_t;

typedef struct {
    uint16_t expected_control_pos;
    uint16_t expected_test_pos;
    uint16_t search_window;
    uint8_t  smoothing_kernel;
    uint8_t  baseline_window;
    float    snr_threshold;
    float    saturation_fraction;
} phx_measurement_params_t;

typedef struct {
    bool     detected;
    uint16_t position;
    float    depth;
    float    area;
    float    snr;
    float    fwhm;
    float    baseline_at_peak;
} phx_peak_t;

typedef struct {
    uint16_t min_position;
    uint16_t max_position; /* 0 means profile_len - 2 */
    uint16_t min_spacing;
    uint8_t  max_peaks;
    float    snr_threshold;
    bool     deconvolve_overlaps;
    float    deconv_overlap_factor; /* run deconv if spacing < factor * FWHM */
} phx_peak_scan_params_t;

typedef struct {
    uint16_t min_position;
    uint16_t max_position; /* 0 means profile_len - 2 */
    uint16_t min_spacing;
    uint8_t  max_peaks;
    uint8_t  median_window;
    uint8_t  derivative_smoothing;
    float    snr_threshold;
    float    min_depth;
    float    boundary_fraction;
} phx_derivative_peak_params_t;

typedef struct {
    uint8_t count;
    phx_peak_t peaks[PHX_MAX_PEAKS_PER_STRIP];
} phx_peak_set_t;

typedef struct {
    phx_peak_t control;
    phx_peak_t test;
    float      ratio;
    float      concentration;
    uint8_t    quality;
    phx_measurement_error_t error_code;
} phx_strip_result_t;

phx_measurement_params_t phx_measurement_params_default(void);

phx_peak_scan_params_t phx_peak_scan_params_default(void);

phx_derivative_peak_params_t phx_derivative_peak_params_default(void);

phx_measurement_error_t phx_extract_profile(
    const phx_image_t *image,
    const phx_strip_roi_t *roi,
    float *profile_out,
    uint16_t profile_capacity,
    uint16_t *profile_len_out);

void phx_smooth_profile(
    float *profile,
    uint16_t len,
    uint8_t kernel_width);

void phx_estimate_baseline(
    const float *profile,
    uint16_t len,
    uint8_t window,
    float *baseline_out);

void phx_estimate_median_baseline(
    const float *profile,
    uint16_t len,
    uint8_t window,
    float *baseline_out);

phx_peak_t phx_find_peak(
    const float *profile,
    const float *baseline,
    uint16_t len,
    uint16_t expected_pos,
    uint16_t search_window,
    float snr_threshold);

phx_measurement_error_t phx_find_peaks(
    const float *profile,
    const float *baseline,
    uint16_t len,
    const phx_peak_scan_params_t *params,
    phx_peak_set_t *peaks_out);

phx_measurement_error_t phx_find_peaks_median_derivative(
    const float *profile,
    uint16_t len,
    const phx_derivative_peak_params_t *params,
    float *baseline_out,
    phx_peak_set_t *peaks_out);

phx_strip_result_t phx_run_measurement(
    const phx_image_t *image,
    const phx_strip_roi_t *roi,
    const phx_measurement_params_t *params,
    const phx_calibration_t *calibration);

void phx_synthesize_strip_image(
    uint8_t *pixels,
    uint16_t width,
    uint16_t height,
    uint16_t control_pos,
    uint16_t test_pos,
    float    control_strength,
    float    test_strength,
    uint8_t  baseline_level,
    uint8_t  noise_amplitude);

const char *phx_measurement_error_str(phx_measurement_error_t code);

#ifdef __cplusplus
}
#endif
