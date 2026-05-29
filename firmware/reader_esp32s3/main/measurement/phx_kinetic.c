/*
 * Phoenix kinetic LFT framework — clean-room implementation.
 *
 * Linear regression for slope. Trapezoidal integration for AUC.
 * Plateau detection: variance over the last 10% of samples below
 * a threshold. Time-to-half-plateau: first sample whose ratio
 * crosses 0.5 * plateau_value.
 */

#include "phx_kinetic.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

struct phx_kinetic {
    uint32_t              sample_interval_ms;
    uint16_t              sample_count;
    phx_kinetic_sample_t  samples[PHX_KINETIC_MAX_SAMPLES];
};

phx_kinetic_t *phx_kinetic_create(uint32_t sample_interval_ms) {
    phx_kinetic_t *k = (phx_kinetic_t *)calloc(1, sizeof(*k));
    if (!k) return NULL;
    k->sample_interval_ms = sample_interval_ms;
    return k;
}

void phx_kinetic_destroy(phx_kinetic_t *k) { free(k); }

void phx_kinetic_reset(phx_kinetic_t *k) {
    if (!k) return;
    k->sample_count = 0;
    memset(k->samples, 0, sizeof(k->samples));
}

uint16_t phx_kinetic_sample_count(const phx_kinetic_t *k) {
    return k ? k->sample_count : 0;
}

phx_kinetic_err_t phx_kinetic_push_sample(phx_kinetic_t *k,
                                          uint32_t t_ms,
                                          const phx_strip_result_t *m) {
    if (!k || !m) return PHX_KINETIC_ERR_NULL;
    if (k->sample_count >= PHX_KINETIC_MAX_SAMPLES) return PHX_KINETIC_ERR_FULL;
    phx_kinetic_sample_t *s = &k->samples[k->sample_count++];
    s->t_ms = t_ms;
    s->control_area = m->control.detected ? m->control.area : 0.0f;
    s->test_area = m->test.detected ? m->test.area : 0.0f;
    s->ratio = m->ratio;
    s->quality = m->quality;
    return PHX_KINETIC_OK;
}

static void linear_fit(const phx_kinetic_sample_t *s, uint16_t n,
                       float *slope, float *intercept, float *r2) {
    if (n < 2) {
        *slope = 0.0f; *intercept = 0.0f; *r2 = 0.0f;
        return;
    }
    double sum_x = 0, sum_y = 0, sum_xx = 0, sum_xy = 0, sum_yy = 0;
    for (uint16_t i = 0; i < n; ++i) {
        double x = (double)s[i].t_ms;
        double y = (double)s[i].ratio;
        sum_x += x; sum_y += y;
        sum_xx += x * x; sum_yy += y * y; sum_xy += x * y;
    }
    double mean_x = sum_x / n, mean_y = sum_y / n;
    double sxx = sum_xx - n * mean_x * mean_x;
    double syy = sum_yy - n * mean_y * mean_y;
    double sxy = sum_xy - n * mean_x * mean_y;
    if (fabs(sxx) < 1e-12) {
        *slope = 0.0f; *intercept = (float)mean_y; *r2 = 0.0f;
        return;
    }
    double sl = sxy / sxx;
    double it = mean_y - sl * mean_x;
    double r2v = (syy > 0.0) ? (sxy * sxy) / (sxx * syy) : 0.0;
    *slope = (float)sl;
    *intercept = (float)it;
    *r2 = (float)r2v;
}

phx_kinetic_err_t phx_kinetic_analyze(const phx_kinetic_t *k,
                                      phx_kinetic_summary_t *out) {
    if (!k || !out) return PHX_KINETIC_ERR_NULL;
    memset(out, 0, sizeof(*out));
    if (k->sample_count < 4) return PHX_KINETIC_ERR_NOT_ENOUGH;

    out->sample_count = k->sample_count;
    out->total_duration_ms = k->samples[k->sample_count - 1].t_ms
                           - k->samples[0].t_ms;

    /* Control-marker dropout detection. */
    uint16_t dropouts = 0;
    for (uint16_t i = 0; i < k->sample_count; ++i) {
        if (k->samples[i].control_area <= 0.0f) dropouts++;
    }
    if (dropouts > k->sample_count / 4) {
        out->control_marker_dropped = true;
        return PHX_KINETIC_ERR_NO_CONTROL;
    }

    /* Linear regression over full series. */
    linear_fit(k->samples, k->sample_count,
               &out->fit_slope, &out->fit_intercept, &out->fit_r_squared);

    /* Initial slope: first 25% of samples. */
    uint16_t seg = k->sample_count / 4;
    if (seg >= 2) {
        float a, b, c;
        linear_fit(k->samples, seg, &a, &b, &c);
        out->initial_slope = a;
    }

    /* Plateau detection: variance of last 10%. */
    uint16_t tail_start = k->sample_count - k->sample_count / 10;
    if (tail_start < k->sample_count - 1) {
        double sum = 0, sum_sq = 0;
        uint16_t n = k->sample_count - tail_start;
        for (uint16_t i = tail_start; i < k->sample_count; ++i) {
            sum += k->samples[i].ratio;
            sum_sq += (double)k->samples[i].ratio * k->samples[i].ratio;
        }
        double mean = sum / n;
        double var = sum_sq / n - mean * mean;
        if (var < 0.0005) {
            out->plateau_reached = true;
            out->plateau_value = (float)mean;
        }
    }

    /* Time-to-half-plateau. */
    if (out->plateau_reached && out->plateau_value > 0.0f) {
        float half = 0.5f * out->plateau_value;
        for (uint16_t i = 0; i < k->sample_count; ++i) {
            if (k->samples[i].ratio >= half) {
                out->time_to_half_plateau_ms = (float)(k->samples[i].t_ms
                                                       - k->samples[0].t_ms);
                break;
            }
        }
    }

    /* AUC via trapezoidal rule (in ratio · ms). */
    double auc = 0.0;
    for (uint16_t i = 1; i < k->sample_count; ++i) {
        double dt = (double)(k->samples[i].t_ms - k->samples[i - 1].t_ms);
        double avg = 0.5 * (k->samples[i].ratio + k->samples[i - 1].ratio);
        auc += avg * dt;
    }
    out->auc = (float)auc;
    out->valid = true;
    return PHX_KINETIC_OK;
}

const char *phx_kinetic_err_str(phx_kinetic_err_t e) {
    switch (e) {
        case PHX_KINETIC_OK:                return "OK";
        case PHX_KINETIC_ERR_FULL:          return "FULL";
        case PHX_KINETIC_ERR_NOT_ENOUGH:    return "NOT_ENOUGH";
        case PHX_KINETIC_ERR_NULL:          return "NULL";
        case PHX_KINETIC_ERR_NO_CONTROL:    return "NO_CONTROL";
        default:                            return "UNKNOWN";
    }
}
