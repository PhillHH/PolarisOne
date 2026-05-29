/*
 * Polaris One — measurement frame acquisition policy (clean-room).
 * See phx_acquire.h for the contract and the Class A note.
 */

#include "phx_acquire.h"

#include <math.h>
#include <stddef.h>

phx_acquire_config_t phx_acquire_config_default(void) {
    phx_acquire_config_t c = {
        .camera = NULL,
        .camera_user = NULL,
        .synth = NULL,
        .synth_user = NULL,
        .retries = 2,
        .allow_synthetic_fallback = true,  /* bring-up default; set false for production */
        .min_mean = 10.0f,
        .max_mean = 250.0f,
        .min_stddev = 3.0f,
    };
    return c;
}

/* Single-pass mean + population std-dev over the grayscale buffer. */
static void frame_stats(const uint8_t *buf, uint32_t n, float *mean_out, float *sd_out) {
    if (!buf || n == 0) { *mean_out = 0.0f; *sd_out = 0.0f; return; }
    uint64_t sum = 0, sum_sq = 0;
    for (uint32_t i = 0; i < n; ++i) {
        sum += buf[i];
        sum_sq += (uint32_t)buf[i] * (uint32_t)buf[i];
    }
    float mean = (float)sum / (float)n;
    float var = (float)sum_sq / (float)n - mean * mean;
    if (var < 0.0f) var = 0.0f;
    *mean_out = mean;
    *sd_out = sqrtf(var);
}

static bool frame_valid(const phx_acquire_config_t *cfg, float mean, float sd) {
    return mean >= cfg->min_mean && mean <= cfg->max_mean && sd >= cfg->min_stddev;
}

phx_acquire_result_t phx_acquire(const phx_acquire_config_t *cfg,
                                 uint8_t *buf, uint16_t width, uint16_t height) {
    phx_acquire_result_t r = {0};
    r.source = PHX_ACQUIRE_SOURCE_NONE;
    if (!cfg || !buf || width == 0 || height == 0) return r;

    const uint32_t n = (uint32_t)width * (uint32_t)height;
    uint16_t attempts_allowed = (uint16_t)cfg->retries + 1u;

    /* ---- real camera, with retries + validation ---- */
    if (cfg->camera) {
        for (uint16_t a = 0; a < attempts_allowed; ++a) {
            r.camera_attempts = (uint8_t)(a + 1);
            if (cfg->camera(buf, width, height, cfg->camera_user)) {
                float mean, sd;
                frame_stats(buf, n, &mean, &sd);
                if (frame_valid(cfg, mean, sd)) {
                    r.source = PHX_ACQUIRE_SOURCE_CAMERA;
                    r.ok = true;
                    r.mean = mean;
                    r.stddev = sd;
                    return r;
                }
                /* captured but unusable (blank / dark / blown) — retry */
            }
        }
    }

    /* ---- synthetic fallback (bring-up only) ---- */
    if (cfg->allow_synthetic_fallback && cfg->synth) {
        cfg->synth(buf, width, height, cfg->synth_user);
        float mean, sd;
        frame_stats(buf, n, &mean, &sd);
        r.source = PHX_ACQUIRE_SOURCE_SYNTHETIC;
        r.ok = true;          /* usable for bring-up, but flagged as synthetic */
        r.mean = mean;
        r.stddev = sd;
        return r;
    }

    /* no usable frame */
    return r;
}

const char *phx_acquire_source_str(phx_acquire_source_t s) {
    switch (s) {
        case PHX_ACQUIRE_SOURCE_CAMERA:    return "camera";
        case PHX_ACQUIRE_SOURCE_SYNTHETIC: return "synthetic";
        default:                           return "none";
    }
}
