#pragma once

/*
 * Phoenix kinetic LFT framework — clean-room implementation.
 *
 * Kinetic (real-time) lateral-flow analysis captures the strip
 * brightness profile repeatedly during the assay reaction and analyzes
 * the time-series for slope, time-to-onset, plateau, and saturation.
 * Compared to endpoint measurement this gives:
 *
 *  - earlier qualitative result (above-cutoff decision before reaction
 *    completes);
 *  - dynamic-range extension via slope/AUC instead of static depth;
 *  - rejection of strip motion or air-bubble artifacts.
 *
 * The framework is hardware-independent: it accepts pre-computed
 * phx_strip_result_t samples (one per capture) and tracks the time
 * series. The host commits samples via phx_kinetic_push_sample(), and
 * phx_kinetic_analyze() returns the slope/plateau/onset summary.
 *
 * Math from open scientific literature on enzyme-kinetic analysis.
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_measurement.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_KINETIC_MAX_SAMPLES 240u   /* 240 samples × ~1 s = ~4 min */

typedef enum {
    PHX_KINETIC_OK = 0,
    PHX_KINETIC_ERR_FULL,
    PHX_KINETIC_ERR_NOT_ENOUGH,
    PHX_KINETIC_ERR_NULL,
    PHX_KINETIC_ERR_NO_CONTROL,
} phx_kinetic_err_t;

typedef struct {
    uint32_t t_ms;            /* milliseconds since start */
    float    control_area;
    float    test_area;
    float    ratio;
    uint8_t  quality;
} phx_kinetic_sample_t;

typedef struct {
    bool     valid;
    uint16_t sample_count;
    uint32_t total_duration_ms;

    float    initial_slope;            /* dY/dt at first reliable segment */
    float    plateau_value;            /* asymptote in normalized units */
    float    time_to_half_plateau_ms;
    float    auc;                      /* area under ratio curve */
    bool     plateau_reached;
    bool     control_marker_dropped;   /* control vanished mid-run */

    /* Linear-regression details for diagnostic export. */
    float    fit_slope;
    float    fit_intercept;
    float    fit_r_squared;
} phx_kinetic_summary_t;

typedef struct phx_kinetic phx_kinetic_t;

phx_kinetic_t *phx_kinetic_create(uint32_t sample_interval_ms);
void           phx_kinetic_destroy(phx_kinetic_t *k);
void           phx_kinetic_reset(phx_kinetic_t *k);

phx_kinetic_err_t phx_kinetic_push_sample(phx_kinetic_t *k,
                                          uint32_t t_ms,
                                          const phx_strip_result_t *measurement);

phx_kinetic_err_t phx_kinetic_analyze(const phx_kinetic_t *k,
                                      phx_kinetic_summary_t *summary_out);

uint16_t phx_kinetic_sample_count(const phx_kinetic_t *k);

const char *phx_kinetic_err_str(phx_kinetic_err_t e);

#ifdef __cplusplus
}
#endif
