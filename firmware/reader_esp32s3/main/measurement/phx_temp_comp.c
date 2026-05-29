/*
 * Polaris One — temperature & exposure compensation + environmental
 * validity gate (clean-room). See phx_temp_comp.h for the contract and
 * regulatory scope.
 */

#include "phx_temp_comp.h"

#include <math.h>

#define FACTOR_MIN 0.1f
#define FACTOR_MAX 10.0f

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static bool finite_f(float v) {
    /* isfinite() is C99; rejects NaN and +/-Inf. */
    return isfinite(v) != 0;
}

phx_temp_comp_cfg_t phx_temp_comp_cfg_default(void) {
    phx_temp_comp_cfg_t cfg = {0};
    cfg.temp_comp_enabled     = false;
    cfg.t_ref_c               = 25.0f;
    cfg.temp_coeff_per_c      = 0.0f;
    cfg.exposure_norm_enabled = false;
    cfg.exposure_ref          = 0.0f;
    cfg.t_warn_min_c          = 15.0f;
    cfg.t_warn_max_c          = 30.0f;
    cfg.t_fail_min_c          = 10.0f;
    cfg.t_fail_max_c          = 40.0f;
    return cfg;
}

phx_temp_env_status_t phx_temp_comp_classify_env(const phx_temp_comp_cfg_t *cfg,
                                                 float t_meas_c) {
    if (!cfg || !finite_f(t_meas_c)) {
        return PHX_TEMP_ENV_FAIL;
    }
    /* Outside the absolute range -> untrustworthy. */
    if (t_meas_c < cfg->t_fail_min_c || t_meas_c > cfg->t_fail_max_c) {
        return PHX_TEMP_ENV_FAIL;
    }
    /* Inside absolute but outside recommended -> marginal. */
    if (t_meas_c < cfg->t_warn_min_c || t_meas_c > cfg->t_warn_max_c) {
        return PHX_TEMP_ENV_WARN;
    }
    return PHX_TEMP_ENV_OK;
}

phx_temp_comp_result_t phx_temp_comp_apply(const phx_temp_comp_cfg_t *cfg,
                                           float raw_signal,
                                           float t_meas_c,
                                           float exposure_meas) {
    phx_temp_comp_result_t r;
    r.corrected_signal = raw_signal;
    r.temp_factor      = 1.0f;
    r.exposure_factor  = 1.0f;
    r.env_status       = PHX_TEMP_ENV_FAIL;
    r.valid            = false;

    if (!cfg || !finite_f(raw_signal) || !finite_f(t_meas_c)) {
        return r;
    }

    r.env_status = phx_temp_comp_classify_env(cfg, t_meas_c);

    /* ---- temperature factor ---- */
    if (cfg->temp_comp_enabled && cfg->temp_coeff_per_c != 0.0f) {
        float denom = 1.0f + cfg->temp_coeff_per_c * (t_meas_c - cfg->t_ref_c);
        /* A pathological coeff/delta can drive the denominator toward 0 or
         * negative, which would invert or blow up the signal. Clamp the
         * resulting factor to a physically sane band rather than trusting
         * the raw division. */
        if (denom > 0.0f && finite_f(denom)) {
            r.temp_factor = clampf(1.0f / denom, FACTOR_MIN, FACTOR_MAX);
        } else {
            r.temp_factor = FACTOR_MAX;
        }
    }

    /* ---- exposure factor ---- */
    if (cfg->exposure_norm_enabled) {
        if (!finite_f(exposure_meas) || exposure_meas <= 0.0f ||
            !finite_f(cfg->exposure_ref) || cfg->exposure_ref <= 0.0f) {
            /* Cannot normalise: report invalid, apply no exposure scaling. */
            r.exposure_factor = 1.0f;
            r.corrected_signal = raw_signal * r.temp_factor;
            r.valid = false;
            return r;
        }
        r.exposure_factor = clampf(cfg->exposure_ref / exposure_meas,
                                   FACTOR_MIN, FACTOR_MAX);
    }

    r.corrected_signal = raw_signal * r.temp_factor * r.exposure_factor;
    r.valid = finite_f(r.corrected_signal);
    return r;
}

const char *phx_temp_env_status_str(phx_temp_env_status_t s) {
    switch (s) {
        case PHX_TEMP_ENV_OK:   return "ok";
        case PHX_TEMP_ENV_WARN: return "warn";
        case PHX_TEMP_ENV_FAIL: return "fail";
        default:           return "unknown";
    }
}
