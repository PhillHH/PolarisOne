/*
 * Polaris One — measurement-frame image quality gate (clean-room).
 *
 * Deterministic, single-pass image statistics. See phx_image_quality.h
 * for the regulatory rationale (Class A, non-diagnostic, not "AI").
 */

#include "phx_image_quality.h"

#include <math.h>

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

phx_img_quality_cfg_t phx_img_quality_cfg_default(void) {
    phx_img_quality_cfg_t c = {
        .min_brightness         = 45.0f,
        .max_brightness         = 205.0f,
        .min_contrast           = 0.05f,
        .max_saturated_fraction = 0.10f,
        .bright_clip_level      = 250,
        .dark_clip_level        = 5,
    };
    return c;
}

phx_img_quality_result_t phx_img_quality_eval(const phx_image_t *image,
                                              const phx_img_quality_cfg_t *cfg) {
    phx_img_quality_result_t r = {0};
    phx_img_quality_cfg_t c = cfg ? *cfg : phx_img_quality_cfg_default();

    if (!image || !image->pixels || image->width == 0 || image->height == 0) {
        r.flags = PHX_IMG_FLAG_EMPTY;
        r.passed = false;
        r.recommendation = PHX_IMG_RECO_RECAPTURE;
        return r;
    }

    const uint32_t n = (uint32_t)image->width * (uint32_t)image->height;

    /* One pass: running sum, sum-of-squares, and clip counts.
     * sum_sq fits in uint64 (max ~ n * 255^2). */
    uint64_t sum = 0, sum_sq = 0;
    uint32_t bright_clipped = 0, dark_clipped = 0;
    for (uint32_t i = 0; i < n; ++i) {
        uint8_t p = image->pixels[i];
        sum    += p;
        sum_sq += (uint32_t)p * (uint32_t)p;
        if (p >= c.bright_clip_level) ++bright_clipped;
        if (p <= c.dark_clip_level)   ++dark_clipped;
    }

    float mean = (float)sum / (float)n;
    /* Population variance = E[x^2] - E[x]^2, guarded against tiny
     * negatives from float rounding. */
    float mean_sq = (float)sum_sq / (float)n;
    float variance = mean_sq - mean * mean;
    if (variance < 0.0f) variance = 0.0f;
    float stddev = sqrtf(variance);

    r.brightness         = mean;
    r.contrast           = stddev / 255.0f;
    /* "Saturated" here means over-exposed / glare — the bright clip. */
    r.saturated_fraction = (float)bright_clipped / (float)n;

    /* ---- Acceptance flags ---- */
    if (mean < c.min_brightness)            r.flags |= PHX_IMG_FLAG_TOO_DARK;
    if (mean > c.max_brightness)            r.flags |= PHX_IMG_FLAG_TOO_BRIGHT;
    if (r.contrast < c.min_contrast)        r.flags |= PHX_IMG_FLAG_LOW_CONTRAST;
    if (r.saturated_fraction > c.max_saturated_fraction)
                                            r.flags |= PHX_IMG_FLAG_SATURATED;
    r.passed = (r.flags == 0);

    /* ---- Quality score (operator aid only, never diagnostic) ----
     * Blend three bounded terms:
     *   bright_term   1.0 at the band centre, decaying to 0 at the edges
     *   contrast_term reaches 1.0 at twice the contrast floor
     *   sat_term      1.0 with no glare, 0 at the glare limit
     */
    float center = 0.5f * (c.min_brightness + c.max_brightness);
    float half   = 0.5f * (c.max_brightness - c.min_brightness);
    float bright_term = (half > 1e-3f)
        ? clampf(1.0f - fabsf(mean - center) / half, 0.0f, 1.0f)
        : 0.0f;
    float contrast_term = (c.min_contrast > 1e-6f)
        ? clampf(r.contrast / (2.0f * c.min_contrast), 0.0f, 1.0f)
        : clampf(r.contrast, 0.0f, 1.0f);
    /* Both clipping extremes (glare AND crushed shadows) waste dynamic
     * range, so the score penalises the combined clip fraction. The
     * SATURATED *flag* and the operator hint stay bright-only, because
     * glare is the defect the operator can act on directly. */
    float clip_fraction = (float)(bright_clipped + dark_clipped) / (float)n;
    float sat_term = (c.max_saturated_fraction > 1e-6f)
        ? clampf(1.0f - clip_fraction / c.max_saturated_fraction, 0.0f, 1.0f)
        : 1.0f;
    r.quality_score = clampf(0.45f * bright_term
                           + 0.40f * contrast_term
                           + 0.15f * sat_term, 0.0f, 1.0f);

    /* ---- Single most-actionable recommendation ----
     * Priority order chosen so the operator fixes the dominant defect
     * first: exposure extremes, then glare, then contrast/focus. */
    if (r.passed) {
        r.recommendation = PHX_IMG_RECO_NONE;
    } else if (r.flags & PHX_IMG_FLAG_TOO_DARK) {
        r.recommendation = PHX_IMG_RECO_MORE_LIGHT;
    } else if (r.flags & PHX_IMG_FLAG_TOO_BRIGHT) {
        r.recommendation = PHX_IMG_RECO_LESS_LIGHT;
    } else if (r.flags & PHX_IMG_FLAG_SATURATED) {
        r.recommendation = PHX_IMG_RECO_REDUCE_GLARE;
    } else if (r.flags & PHX_IMG_FLAG_LOW_CONTRAST) {
        r.recommendation = PHX_IMG_RECO_IMPROVE_FOCUS;
    } else {
        r.recommendation = PHX_IMG_RECO_RECAPTURE;
    }
    return r;
}

const char *phx_img_recommendation_str(phx_img_recommendation_t r) {
    switch (r) {
        case PHX_IMG_RECO_NONE:          return "ok";
        case PHX_IMG_RECO_MORE_LIGHT:    return "increase illumination";
        case PHX_IMG_RECO_LESS_LIGHT:    return "reduce illumination";
        case PHX_IMG_RECO_REDUCE_GLARE:  return "reduce glare / reflection";
        case PHX_IMG_RECO_IMPROVE_FOCUS: return "improve focus / contrast";
        case PHX_IMG_RECO_RECAPTURE:     return "recapture image";
        default:                         return "recapture image";
    }
}
