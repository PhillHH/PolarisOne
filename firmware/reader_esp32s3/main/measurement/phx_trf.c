/*
 * Phoenix TRF measurement — clean-room signal extraction.
 */

#include "phx_trf.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

esp_err_t phx_trf_params_default(phx_trf_params_t *out) {
    if (!out) return ESP_ERR_INVALID_ARG;
    /* Typical Eu-chelate gate timing. */
    out->excitation_pulse_us = 500;
    out->initial_delay_us = 100;
    out->gate_width_us = 400;
    out->repetition_period_us = 2000;
    out->cycles_per_capture = 1000;
    out->excitation_channel = 4; /* PHX_MLED_UV in the driver enum */
    out->excitation_level = 200;
    return ESP_OK;
}

esp_err_t phx_trf_aggregate(const uint32_t *signal_bins,
                            const uint32_t *baseline_bins,
                            uint32_t cycles,
                            phx_trf_capture_t *out) {
    if (!signal_bins || !baseline_bins || !out || cycles == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(out, 0, sizeof(*out));

    const uint32_t saturation_per_bin = 0xFFFE; /* sensor-specific cap */
    uint64_t sig_sum = 0, base_sum = 0;
    for (uint32_t i = 0; i < cycles; ++i) {
        if (signal_bins[i] >= saturation_per_bin) {
            out->overflowed = true;
        }
        sig_sum += signal_bins[i];
        base_sum += baseline_bins[i];
    }
    out->integrated_signal = sig_sum;
    out->integrated_baseline = base_sum;
    out->cycles_used = cycles;
    out->bin_count_signal = cycles;
    out->bin_count_baseline = cycles;
    out->valid = !out->overflowed;
    return ESP_OK;
}

esp_err_t phx_trf_analyze(const phx_trf_capture_t *cap,
                          float lod_threshold,
                          phx_trf_analysis_t *out) {
    if (!cap || !out) return ESP_ERR_INVALID_ARG;
    memset(out, 0, sizeof(*out));
    if (cap->cycles_used == 0) return ESP_ERR_INVALID_STATE;

    float sig_mean = (float)cap->integrated_signal / (float)cap->cycles_used;
    float base_mean = (float)cap->integrated_baseline / (float)cap->cycles_used;
    out->raw_intensity = sig_mean;
    out->background_corrected = sig_mean - base_mean;

    /* Shot noise from baseline (Poisson). */
    float noise = (base_mean > 0.0f) ? sqrtf(base_mean) : 1.0f;
    out->shot_noise_floor = (uint32_t)noise;
    out->snr = (noise > 0.0f) ? (out->background_corrected / noise) : 0.0f;
    out->above_lod = (out->background_corrected > lod_threshold);
    return ESP_OK;
}

const char *phx_trf_describe(const phx_trf_params_t *p, char *buf, size_t cap) {
    if (!p || !buf || cap < 16) return "";
    snprintf(buf, cap,
             "TRF[exc=%uus,delay=%uus,gate=%uus,rep=%uus,cycles=%u]",
             p->excitation_pulse_us, p->initial_delay_us,
             p->gate_width_us, p->repetition_period_us, p->cycles_per_capture);
    return buf;
}
