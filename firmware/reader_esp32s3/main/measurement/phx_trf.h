#pragma once

/*
 * Phoenix time-resolved fluorescence (TRF) measurement.
 *
 * TRF uses a fluorophore with a long Stokes shift and millisecond-scale
 * decay (typically lanthanide chelates like Eu3+, Tb3+) to separate
 * the analyte signal from short-lived sample autofluorescence.
 *
 *   1. Excite with a UV pulse (typically 340 nm, 100-1000 us pulse).
 *   2. Wait a delay (typically 50-400 us) for autofluorescence to decay.
 *   3. Open the integration gate for a window (typically 200-400 us).
 *   4. Close gate, wait for repetition period, repeat.
 *
 * The reader captures sensor counts during the gate over many cycles
 * to build an averaged signal. This module owns the timing-parameter
 * structure and the post-acquisition signal-extraction math; it does
 * not own the actual hardware-trigger code (that lives in the LED
 * driver / camera trigger backend).
 *
 * Math from open scientific literature on lanthanide fluorimetry.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t excitation_pulse_us;
    uint16_t initial_delay_us;
    uint16_t gate_width_us;
    uint16_t repetition_period_us;
    uint16_t cycles_per_capture;
    uint8_t  excitation_channel;     /* maps to phx_mled_channel_t (UV) */
    uint8_t  excitation_level;       /* 0..255 */
} phx_trf_params_t;

typedef struct {
    uint64_t integrated_signal;      /* sum of all in-gate samples */
    uint64_t integrated_baseline;    /* sum of all out-of-gate samples */
    uint32_t cycles_used;
    uint32_t bin_count_signal;
    uint32_t bin_count_baseline;
    bool     overflowed;             /* signal saturated */
    bool     valid;
} phx_trf_capture_t;

typedef struct {
    float    raw_intensity;          /* signal mean per cycle */
    float    background_corrected;   /* signal - baseline */
    float    snr;                    /* (signal - baseline) / sqrt(baseline) */
    uint32_t shot_noise_floor;       /* Poisson sqrt(N) */
    bool     above_lod;              /* above limit of detection */
} phx_trf_analysis_t;

esp_err_t phx_trf_params_default(phx_trf_params_t *out);

/* Accept binned samples from the camera/photodiode backend.
 *
 *   signal_bins[i]    = number of counts during gate of cycle i
 *   baseline_bins[i]  = counts during the matched out-of-gate window
 *
 * Returns aggregated capture statistics. */
esp_err_t phx_trf_aggregate(const uint32_t *signal_bins,
                            const uint32_t *baseline_bins,
                            uint32_t cycles,
                            phx_trf_capture_t *capture_out);

esp_err_t phx_trf_analyze(const phx_trf_capture_t *capture,
                          float lod_threshold,
                          phx_trf_analysis_t *analysis_out);

const char *phx_trf_describe(const phx_trf_params_t *p, char *buf, size_t cap);

#ifdef __cplusplus
}
#endif
