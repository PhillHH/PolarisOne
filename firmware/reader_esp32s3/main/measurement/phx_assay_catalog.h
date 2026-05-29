#pragma once

/*
 * Phoenix assay catalog — clean-room registry of common immunoassay
 * types.
 *
 * This catalog lists assay *types* that the reader is designed to
 * support and provides default measurement-pipeline parameters for
 * each. It does **not** carry over any concrete 5PL coefficients,
 * cutoffs, or range definitions from any vendor cartridge — those
 * values must come from Phoenix's own clinical performance studies.
 *
 * Assay names are from public LOINC and clinical-lab nomenclature.
 *
 * Use:
 *
 *   const phx_assay_default_t *d = phx_assay_lookup_by_code("CRP");
 *   if (d) {
 *       model = d->build_model_template();
 *       // fill in Phoenix-calibrated 5PL coefficients later
 *   }
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_concentration.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_ASSAY_CODE_MAX_LEN  16
#define PHX_ASSAY_NAME_MAX_LEN  64
#define PHX_ASSAY_UNIT_MAX_LEN  16
#define PHX_ASSAY_LOINC_MAX_LEN 16

typedef enum {
    PHX_ASSAY_FAMILY_INFLAMMATION = 0,
    PHX_ASSAY_FAMILY_CARDIAC,
    PHX_ASSAY_FAMILY_HORMONE,
    PHX_ASSAY_FAMILY_TUMOR_MARKER,
    PHX_ASSAY_FAMILY_INFECTIOUS,
    PHX_ASSAY_FAMILY_METABOLIC,
    PHX_ASSAY_FAMILY_VITAMIN,
    PHX_ASSAY_FAMILY_FERTILITY,
    PHX_ASSAY_FAMILY_DIABETES,
    PHX_ASSAY_FAMILY_GI,
    PHX_ASSAY_FAMILY_OTHER,
} phx_assay_family_t;

typedef enum {
    PHX_ASSAY_INTENT_QUANTITATIVE = 0,
    PHX_ASSAY_INTENT_SEMI_QUANTITATIVE,
    PHX_ASSAY_INTENT_QUALITATIVE,
} phx_assay_intent_t;

typedef struct {
    char                 code[PHX_ASSAY_CODE_MAX_LEN];
    char                 name[PHX_ASSAY_NAME_MAX_LEN];
    char                 loinc[PHX_ASSAY_LOINC_MAX_LEN];
    char                 unit[PHX_ASSAY_UNIT_MAX_LEN];
    phx_assay_family_t   family;
    phx_assay_intent_t   intent;
    phx_signal_type_t    signal_type;
    /* Suggested measurement window (clinical Phoenix studies will
     * refine these). */
    uint16_t             typical_incubation_seconds;
    float                expected_low_boundary;
    float                expected_high_boundary;
    /* Placeholder 5PL coefficients — must be replaced by Phoenix
     * clinical calibration before use. */
    phx_5pl_coeff_t      placeholder_test_5pl;
} phx_assay_default_t;

const phx_assay_default_t *phx_assay_lookup_by_code(const char *code);
const phx_assay_default_t *phx_assay_by_index(uint16_t index);
uint16_t                   phx_assay_count(void);

const char *phx_assay_family_str(phx_assay_family_t f);
const char *phx_assay_intent_str(phx_assay_intent_t i);

/* ----- Calibrated assay entry + full-fidelity persistence (A9) ----------- *
 * A Phoenix calibration produces the COMPLETE per-channel 5PL coefficient
 * sets (test / control / div / blank_div, each with all/R/G/B) plus ranges,
 * cutoff and the measuring window. phx_assay_calibration_t carries them
 * WITHOUT truncation; the pack/unpack pair round-trips every field for
 * project import/export; build_model turns one into a runnable
 * phx_assay_model_t. Pure, deterministic, no AI. */

#define PHX_ASSAY_CAL_VERSION   1
#define PHX_ASSAY_CAL_PACK_MAX  512   /* upper bound for one packed calibration */

typedef struct {
    char                  code[PHX_ASSAY_CODE_MAX_LEN];
    char                  unit[PHX_ASSAY_UNIT_MAX_LEN];
    phx_signal_type_t     signal_type;
    phx_signal_channel_t  signal_channel;
    phx_cutoff_mode_t     cutoff_mode;
    float                 cutoff_threshold;
    float                 low_boundary;
    uint8_t               range_count;          /* 0..8 */
    phx_range_t           ranges[8];
    phx_5pl_signal_sets_t channel_coeffs;       /* the full triplet x RGB */
} phx_assay_calibration_t;

/* Build a runnable measurement model from a calibration: copies the full
 * per-channel coefficient sets, ranges, cutoff and window, and derives the
 * scalar test/control/div coeffs from each set's `all` for the scalar
 * pipeline paths. cal_correction is left absent (separate stage). Returns
 * false on NULL. */
bool phx_assay_build_model(const phx_assay_calibration_t *cal,
                           phx_assay_model_t *out);

/* Deterministic little-endian serialisation for project import/export.
 * pack:   returns bytes written (<= PHX_ASSAY_CAL_PACK_MAX), or -1 on bad
 *         args / insufficient capacity.
 * unpack: returns true on a valid, version-matched buffer, filling `out`. */
int  phx_assay_calibration_pack(const phx_assay_calibration_t *cal,
                                uint8_t *buf, int cap);
bool phx_assay_calibration_unpack(const uint8_t *buf, int len,
                                  phx_assay_calibration_t *out);

#ifdef __cplusplus
}
#endif
