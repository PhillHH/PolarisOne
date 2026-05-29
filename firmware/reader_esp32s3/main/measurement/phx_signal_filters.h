#pragma once

/*
 * Polaris One — selectable 1D signal filters for the measurement profile
 * (clean-room).
 *
 * The base measurement pipeline (phx_measurement.c) ships with one fixed
 * smoothing method (moving average) and one fixed baseline method (rolling
 * high-percentile "bright background"). Real assay chemistries differ:
 * some strips have curved illumination that a median baseline removes
 * cleanly, some need shape-preserving Gaussian smoothing rather than a box
 * average. The predecessor instrument exposed these as per-assay algorithm
 * options; this module gives Polaris One the same flexibility with plain,
 * auditable DSP.
 *
 * All functions are deterministic, single precision (ESP32-S3 FPU), and
 * allocate nothing on the heap. They operate on a generic 1D float profile
 * so they are independent of the line-polarity convention used by the
 * measurement engine (it detects dark dips; these filters do not care).
 *
 * Regulatory note: this is signal conditioning, not interpretation. It
 * never produces or grades a diagnostic result, so it does not affect the
 * IVDR Class A classification of the instrument (see COORDINATION.md
 * Ground Rule 7). The mathematics — moving average, Gaussian kernel,
 * rolling median — are textbook public-domain DSP.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Upper bound on profile length these filters will process in place.
 * Matches PHX_MAX_PROFILE_LEN in phx_measurement.h. */
#define PHX_FILTER_MAX_LEN 2048

/* Largest odd window the rolling baseline will honour (kept small so the
 * per-sample sort stays cheap on the MCU). */
#define PHX_FILTER_MAX_WINDOW 63

typedef enum {
    PHX_SMOOTH_MOVING_AVERAGE = 0, /* box filter (same as the base pipeline) */
    PHX_SMOOTH_GAUSSIAN,           /* normalised Gaussian, sigma = window/6 */
} phx_smooth_mode_t;

typedef enum {
    PHX_BASELINE_NONE = 0,         /* baseline is all zeros (no correction) */
    PHX_BASELINE_MEDIAN,           /* rolling median — robust to outliers */
    PHX_BASELINE_MOVING_AVERAGE,   /* rolling mean — smooth, fast */
} phx_baseline_mode_t;

/* Smooth `profile[0..len)` in place using the chosen mode.
 *   - kernel_width is forced odd and >= 3; values < 3 are no-ops.
 *   - edges use a shrinking, renormalised window (no wrap, no padding).
 *   - len > PHX_FILTER_MAX_LEN is a no-op (cannot stage the copy).
 * Moving-average is bit-for-bit equivalent to phx_smooth_profile() so the
 * base pipeline keeps identical behaviour when this mode is selected. */
void phx_smooth_modal(float *profile, uint16_t len,
                      uint8_t kernel_width, phx_smooth_mode_t mode);

/* Compute a baseline for `profile[0..len)` into `baseline_out[0..len)`.
 *   - window is forced odd and clamped to [5, PHX_FILTER_MAX_WINDOW].
 *   - PHX_BASELINE_NONE writes zeros.
 *   - NULL inputs or len == 0 are no-ops. */
void phx_baseline_modal(const float *profile, uint16_t len,
                        uint8_t window, phx_baseline_mode_t mode,
                        float *baseline_out);

const char *phx_smooth_mode_str(phx_smooth_mode_t m);
const char *phx_baseline_mode_str(phx_baseline_mode_t m);

#ifdef __cplusplus
}
#endif
