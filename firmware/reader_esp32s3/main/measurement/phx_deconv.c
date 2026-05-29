/*
 * Polaris One — Gaussian-mixture peak deconvolution (clean-room).
 * See phx_deconv.h for the contract and regulatory note.
 */

#include "phx_deconv.h"

#include <math.h>
#include <string.h>

phx_deconv_config_t phx_deconv_config_default(void) {
    phx_deconv_config_t c = {
        .max_iter     = 6000,
        .initial_temp = 1.0f,
        .cooling      = 0.9990f,
        .seed         = 0x5eed1234u,
    };
    return c;
}

/* Deterministic LCG (Numerical Recipes constants) -> uniform [0,1). */
static float lcg_unit(uint32_t *state) {
    *state = (*state) * 1664525u + 1013904223u;
    return (float)((*state) >> 8) / (float)(1u << 24);
}
/* Uniform in [-1, 1). */
static float lcg_sym(uint32_t *state) {
    return 2.0f * lcg_unit(state) - 1.0f;
}

float phx_deconv_eval(const phx_gauss_comp_t *comp, uint8_t n, float x) {
    if (!comp) return 0.0f;
    float y = 0.0f;
    for (uint8_t i = 0; i < n; ++i) {
        float s = comp[i].sigma;
        if (s < 1e-3f) s = 1e-3f;
        float d = x - comp[i].center;
        y += comp[i].amplitude * expf(-(d * d) / (2.0f * s * s));
    }
    return y;
}

void phx_deconv_reconstruct(const phx_gauss_comp_t *comp, uint8_t n,
                            float *out_profile, uint16_t len) {
    if (!comp || !out_profile) return;
    for (uint16_t x = 0; x < len; ++x) {
        out_profile[x] = phx_deconv_eval(comp, n, (float)x);
    }
}

static float mixture_cost(const phx_gauss_comp_t *comp, uint8_t n,
                          const float *profile, uint16_t len) {
    float sse = 0.0f;
    for (uint16_t x = 0; x < len; ++x) {
        float diff = profile[x] - phx_deconv_eval(comp, n, (float)x);
        sse += diff * diff;
    }
    return sse / (float)len;   /* MSE */
}

bool phx_deconv_fit(const float *profile, uint16_t len,
                    const phx_gauss_comp_t *init, uint8_t n,
                    const phx_deconv_config_t *cfg,
                    phx_deconv_result_t *out) {
    if (!profile || !init || !out) return false;
    if (n == 0 || n > PHX_DECONV_MAX_COMPONENTS) return false;
    if (len < 4 || len > PHX_DECONV_MAX_LEN) return false;

    phx_deconv_config_t c = cfg ? *cfg : phx_deconv_config_default();
    if (c.max_iter == 0) c.max_iter = 4000;
    if (c.cooling <= 0.0f || c.cooling >= 1.0f) c.cooling = 0.999f;
    if (c.initial_temp <= 0.0f) c.initial_temp = 1.0f;

    /* Profile statistics for perturbation scaling. */
    float pmax = profile[0], pmean = 0.0f, ptot = 0.0f;
    for (uint16_t x = 0; x < len; ++x) {
        if (profile[x] > pmax) pmax = profile[x];
        pmean += profile[x];
    }
    pmean /= (float)len;
    for (uint16_t x = 0; x < len; ++x) {
        float d = profile[x] - pmean;
        ptot += d * d;
    }
    if (pmax <= 0.0f) pmax = 1.0f;

    float amp_step    = 0.30f * pmax;
    float center_step = 0.06f * (float)len;
    float sigma_step  = 0.10f * (float)len;
    if (sigma_step < 1.0f) sigma_step = 1.0f;

    phx_gauss_comp_t cur[PHX_DECONV_MAX_COMPONENTS];
    phx_gauss_comp_t best[PHX_DECONV_MAX_COMPONENTS];
    memcpy(cur, init, sizeof(phx_gauss_comp_t) * n);
    for (uint8_t i = 0; i < n; ++i) {
        if (cur[i].sigma < 1e-2f) cur[i].sigma = 1.0f;
        if (cur[i].amplitude < 0.0f) cur[i].amplitude = 0.0f;
    }
    memcpy(best, cur, sizeof(phx_gauss_comp_t) * n);

    float cur_cost = mixture_cost(cur, n, profile, len);
    float best_cost = cur_cost;

    uint32_t rng = c.seed ? c.seed : 1u;
    float T = c.initial_temp;

    for (uint16_t it = 0; it < c.max_iter; ++it) {
        phx_gauss_comp_t trial[PHX_DECONV_MAX_COMPONENTS];
        memcpy(trial, cur, sizeof(phx_gauss_comp_t) * n);

        uint8_t ci = (uint8_t)((uint32_t)(lcg_unit(&rng) * n) % n);

        /* Occasionally perturb all three parameters of the component
         * jointly (helps escape couplings where one Gaussian tries to
         * absorb a neighbour); otherwise nudge a single parameter. A rare
         * large "tunneling" kick escapes local minima. */
        bool joint = (lcg_unit(&rng) < 0.30f);
        float tunnel = (lcg_unit(&rng) < 0.05f) ? 5.0f : 1.0f;

        for (int which = 0; which < 3; ++which) {
            if (!joint) { which = (int)(lcg_unit(&rng) * 3.0f); }
            float kick = T * tunnel * lcg_sym(&rng);
            if (which == 0) {
                trial[ci].amplitude += kick * amp_step;
                if (trial[ci].amplitude < 0.0f) trial[ci].amplitude = 0.0f;
            } else if (which == 1) {
                trial[ci].center += kick * center_step;
                if (trial[ci].center < 0.0f) trial[ci].center = 0.0f;
                if (trial[ci].center > (float)(len - 1)) trial[ci].center = (float)(len - 1);
            } else {
                trial[ci].sigma += kick * sigma_step;
                if (trial[ci].sigma < 0.5f) trial[ci].sigma = 0.5f;
                if (trial[ci].sigma > (float)len) trial[ci].sigma = (float)len;
            }
            if (!joint) break;
        }

        float trial_cost = mixture_cost(trial, n, profile, len);
        bool accept;
        if (trial_cost < cur_cost) {
            accept = true;
        } else {
            /* Metropolis acceptance, relative to the current cost so the
             * tolerance for worse moves shrinks as the fit improves. */
            float rel = (trial_cost - cur_cost) / (cur_cost + 1e-9f);
            float p = expf(-rel / (T + 1e-9f));
            accept = (lcg_unit(&rng) < p);
        }
        if (accept) {
            memcpy(cur, trial, sizeof(phx_gauss_comp_t) * n);
            cur_cost = trial_cost;
            if (cur_cost < best_cost) {
                best_cost = cur_cost;
                memcpy(best, cur, sizeof(phx_gauss_comp_t) * n);
            }
        }
        T *= c.cooling;
        if (best_cost < 1e-9f) break;
    }

    memcpy(out->comp, best, sizeof(phx_gauss_comp_t) * n);
    out->n = n;
    out->rss = best_cost * (float)len;   /* MSE -> SSE */
    out->r_squared = (ptot > 1e-9f) ? (1.0f - out->rss / ptot) : 0.0f;
    out->ok = true;
    return true;
}
