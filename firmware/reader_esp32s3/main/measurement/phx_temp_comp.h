#pragma once

/*
 * Polaris One — temperature & exposure compensation + environmental
 * validity gate (clean-room).
 *
 * A lateral-flow / immunoassay reader produces a raw optical signal that
 * is not invariant to the conditions under which the frame was captured:
 *
 *   1. Ambient temperature. The optical bench (LED drive, photodiode /
 *      sensor responsivity) and, for some chemistries, the assay itself
 *      drift with temperature. A lot is calibrated at a known reference
 *      temperature; reading far from that point introduces a systematic
 *      bias.
 *
 *   2. Exposure / integration time. If auto-exposure selects a different
 *      integration time than the one in force when the lot was calibrated,
 *      the raw counts scale accordingly and are no longer directly
 *      comparable to the calibration curve.
 *
 * This module applies DETERMINISTIC, first-order normalisations that bring a
 * freshly-captured signal back onto the calibration reference conditions, and
 * classifies the ambient temperature against an operating window:
 *
 *   temp_factor     = 1 / (1 + k * (t_meas - t_ref))      (k = coeff/°C)
 *   exposure_factor = exposure_ref / exposure_meas
 *   corrected       = raw * temp_factor * exposure_factor
 *
 * DX365-derived colorimetric assays may also supply per-channel R/G/B
 * coefficients and additive channel biases. Those use the same deterministic
 * factor per channel, never learning from patient runs.
 *
 * Both corrections are plain arithmetic — fully auditable, no learning, no
 * model that adapts at runtime. They are the Class-A-safe subset of the
 * predecessor's environmental-compensation concept (COORDINATION.md Ground
 * Rule 7): the quantitative result stays owned by deterministic math.
 *
 * REGULATORY SCOPE (IVDR Class A): this is a measurement-chain correction
 * and a TECHNICAL validity classification, not a diagnosis. It does not
 * interpret the analyte result and uses no AI / inference. It stores and
 * reads no patient data.
 *
 * The temperature sensor is OPTIONAL. When no ambient reading is available
 * the caller simply does not invoke the environmental gate (see phx_qc:
 * `environment_checked`), and results are unaffected — this module never
 * forces a reader without a temperature sensor to withhold results.
 *
 * Single precision throughout (ESP32-S3 FPU). No heap, no globals.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_TEMP_RGB_CHANNELS 3

/* Ambient-temperature verdict against the configured operating window. */
typedef enum {
    PHX_TEMP_ENV_OK = 0,   /* within the recommended range */
    PHX_TEMP_ENV_WARN,     /* outside recommended, still within the absolute range */
    PHX_TEMP_ENV_FAIL,     /* outside the absolute range — do not trust the result */
} phx_temp_env_status_t;

typedef enum {
    PHX_TEMP_RGB_RED = 0,
    PHX_TEMP_RGB_GREEN = 1,
    PHX_TEMP_RGB_BLUE = 2,
} phx_temp_rgb_channel_t;

typedef struct {
    /* ---- temperature compensation ---- */
    bool  temp_comp_enabled;   /* apply the temp_factor (default off until a lot supplies a coeff) */
    float t_ref_c;             /* temperature the lot was calibrated at (default 25 °C) */
    float temp_coeff_per_c;    /* fractional signal change per +1 °C; 0 => no effect */

    /* ---- per-channel colorimetric compensation (DX365-style) ---- */
    bool  rgb_temp_comp_enabled; /* apply rgb_temp_coeff_per_c[] + rgb_bias[] */
    float rgb_temp_coeff_per_c[PHX_TEMP_RGB_CHANNELS];
    float rgb_bias[PHX_TEMP_RGB_CHANNELS]; /* additive raw-signal offset before scaling */

    /* ---- exposure normalisation ---- */
    bool  exposure_norm_enabled; /* apply the exposure_factor (default off) */
    float exposure_ref;          /* exposure/integration time at calibration (a.u.); must be > 0 */

    /* ---- environmental validity window (°C) ---- */
    float t_warn_min_c, t_warn_max_c;   /* recommended operating range (OK inside) */
    float t_fail_min_c, t_fail_max_c;   /* absolute operating range (FAIL outside) */
} phx_temp_comp_cfg_t;

typedef struct {
    float            corrected_signal;  /* raw * temp_factor * exposure_factor */
    float            temp_factor;       /* multiplicative factor applied (1.0 = none) */
    float            exposure_factor;   /* multiplicative factor applied (1.0 = none) */
    phx_temp_env_status_t env_status;   /* classification of t_meas_c */
    bool             valid;             /* false if inputs were non-finite / unusable */
} phx_temp_comp_result_t;

typedef struct {
    float            corrected_rgb[PHX_TEMP_RGB_CHANNELS];
    float            temp_factor_rgb[PHX_TEMP_RGB_CHANNELS];
    float            exposure_factor;
    phx_temp_env_status_t env_status;
    bool             valid;
} phx_temp_comp_rgb_result_t;

/* A sane default: corrections OFF (so absent a lot coefficient the signal
 * passes through unchanged), reference 25 °C, recommended 15..30 °C,
 * absolute 10..40 °C. */
phx_temp_comp_cfg_t phx_temp_comp_cfg_default(void);

/* Classify an ambient temperature against the window. NULL cfg => FAIL. */
phx_temp_env_status_t phx_temp_comp_classify_env(const phx_temp_comp_cfg_t *cfg,
                                                 float t_meas_c);

/* Apply temperature + exposure normalisation to `raw_signal` and classify
 * the environment. Disabled stages contribute a factor of 1.0. The factors
 * are clamped to [0.1, 10] so a pathological coefficient can never produce
 * an infinite or sign-flipped signal. If `raw_signal` or `t_meas_c` is not
 * finite, or exposure normalisation is enabled with exposure_meas <= 0, the
 * result is marked valid == false and no correction is applied (factors 1). */
phx_temp_comp_result_t phx_temp_comp_apply(const phx_temp_comp_cfg_t *cfg,
                                           float raw_signal,
                                           float t_meas_c,
                                           float exposure_meas);

/* Apply per-channel R/G/B temperature compensation. If rgb_temp_comp_enabled
 * is false but scalar temp_comp_enabled is true, the scalar coefficient is
 * applied to all three channels. Exposure normalisation is shared across
 * channels. */
phx_temp_comp_rgb_result_t phx_temp_comp_apply_rgb(const phx_temp_comp_cfg_t *cfg,
                                                   const float raw_rgb[PHX_TEMP_RGB_CHANNELS],
                                                   float t_meas_c,
                                                   float exposure_meas);

const char *phx_temp_env_status_str(phx_temp_env_status_t s);

#ifdef __cplusplus
}
#endif
