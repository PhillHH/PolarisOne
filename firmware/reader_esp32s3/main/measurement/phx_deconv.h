#pragma once

/*
 * Polaris One — Gaussian-mixture peak deconvolution (clean-room).
 *
 * Some strips put the test and control lines close together, or run a
 * multiplex panel where several lines overlap. A single-minimum peak
 * finder then mis-attributes area between neighbouring lines, and very
 * weak lines sink into the baseline noise. This module fits the profile
 * as a SUM OF GAUSSIANS — one component per expected line — by
 * stochastic optimisation (simulated annealing), then reconstructs a
 * clean, model-based profile and reports each component's amplitude,
 * centre and width.
 *
 * This is the honest, working core of the predecessor's "Quantum Signal
 * Processing" idea. We deliberately DROP the so-called "quantum
 * modulation" term (an arbitrary `1 + k·sin(...)` factor on each
 * Gaussian): it has no physical or statistical justification, can
 * distort the signal, and exists only as marketing. What remains —
 * Gaussian-mixture fitting via simulated annealing — is textbook and
 * effective. For the same reason we do NOT brand this "quantum".
 *
 * Determinism: the optimiser is seeded by the caller, so a given input
 * always yields the same output (important for a diagnostic instrument
 * and for reproducible validation). The result is signal conditioning
 * feeding the existing deterministic peak/5PL path, so it does not
 * affect the IVDR Class A classification (Ground Rule 7).
 *
 * Single precision, no heap; fixed component cap.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_DECONV_MAX_COMPONENTS 6
#define PHX_DECONV_MAX_LEN        2048

typedef struct {
    float amplitude;  /* peak height of this Gaussian (>= 0) */
    float center;     /* position in samples [0, len) */
    float sigma;      /* width (> 0) */
} phx_gauss_comp_t;

typedef struct {
    uint16_t max_iter;      /* annealing iterations (e.g. 2000..20000) */
    float    initial_temp;  /* starting temperature, typically 1.0 */
    float    cooling;       /* per-iteration multiplier, e.g. 0.999 */
    uint32_t seed;          /* RNG seed — makes the fit reproducible */
} phx_deconv_config_t;

typedef struct {
    phx_gauss_comp_t comp[PHX_DECONV_MAX_COMPONENTS];
    uint8_t          n;
    float            rss;       /* residual sum of squares of the best fit */
    float            r_squared; /* informational */
    bool             ok;
} phx_deconv_result_t;

phx_deconv_config_t phx_deconv_config_default(void);

/* Evaluate the mixture sum_i amp_i * exp(-(x-center_i)^2 / (2 sigma_i^2)). */
float phx_deconv_eval(const phx_gauss_comp_t *comp, uint8_t n, float x);

/* Write the reconstructed profile (mixture sampled at 0..len-1). */
void phx_deconv_reconstruct(const phx_gauss_comp_t *comp, uint8_t n,
                            float *out_profile, uint16_t len);

/* Fit `n` Gaussian components to `profile[0..len)` starting from `init`
 * (rough amplitudes/centres/widths — e.g. from a coarse peak finder).
 * On success writes the optimised components, RSS and R² into `out` and
 * returns true. Returns false on invalid arguments. */
bool phx_deconv_fit(const float *profile, uint16_t len,
                    const phx_gauss_comp_t *init, uint8_t n,
                    const phx_deconv_config_t *cfg,
                    phx_deconv_result_t *out);

#ifdef __cplusplus
}
#endif
