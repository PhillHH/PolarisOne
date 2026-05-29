#pragma once

/*
 * Polaris One — measurement-frame image quality gate (clean-room).
 *
 * PURPOSE
 *   Before the deterministic 5PL / line-detection pipeline runs on a
 *   captured frame, this module screens the frame for basic capture
 *   defects: under-exposure, over-exposure, insufficient contrast, and
 *   glare/saturation. If the frame fails, the operator is told to
 *   recapture with a concrete, actionable hint. This raises first-pass
 *   yield and prevents the measurement engine from quantifying a frame
 *   that was never readable in the first place.
 *
 * REGULATORY NOTE — why this is NOT "AI" and why Polaris One stays Class A
 *   The predecessor instrument shipped an "Light AI" service for the
 *   same job. That service was, in fact, a set of fixed image-statistic
 *   thresholds (mean brightness, normalised std-dev) — no trained model,
 *   no inference, no adaptation. We reimplement the same *function* with
 *   plain, auditable arithmetic and deliberately do NOT brand it as AI:
 *
 *     1. This is a deterministic QUALITY-CONTROL gate, not a diagnostic
 *        interpreter. It never produces, alters, or grades a patient
 *        result. The quantitative result is owned entirely by the
 *        deterministic measurement + assay-cutoff path.
 *     2. Because the output carries no diagnostic meaning, it does not
 *        move the instrument under IVDR Annex VIII Rules 1-4. The reader
 *        instrument remains a Class A instrument under Rule 5.
 *     3. A fixed-threshold operator on image statistics is not a
 *        learning / inferring "AI system" in the sense of the EU AI Act,
 *        so it does not pull a Class A IVD instrument into the high-risk
 *        AI regime. Keeping the wording and the implementation free of
 *        model/inference language is an intentional compliance choice.
 *
 *   What we deliberately did NOT port from the predecessor:
 *     - Cloud AI (image upload to a remote endpoint): GDPR exposure plus
 *       a possible reclassification trigger. Out of scope for Class A.
 *     - "Feedback collection" (storing operator-corrected images to
 *       improve a model): implies an adaptive system and creates a
 *       data-retention liability. Out of scope.
 *     - The peak "suggestion" (global-max guess): Polaris One already has
 *       a far stronger deterministic peak finder (phx_find_peak), so the
 *       heuristic guess adds nothing.
 *
 * The thresholds are configurable so factory bring-up can tune them to
 * the final optical stack. The math is single precision for the
 * ESP32-S3 FPU and runs in one pass over the frame.
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_measurement.h"   /* phx_image_t (grayscale frame) */

#ifdef __cplusplus
extern "C" {
#endif

/* Tunable acceptance thresholds. All on the 8-bit grayscale domain. */
typedef struct {
    float min_brightness;          /* mean must be >= this (0..255) */
    float max_brightness;          /* mean must be <= this (0..255) */
    float min_contrast;            /* normalised std-dev must be >= this (0..1) */
    float max_saturated_fraction;  /* fraction of clipped pixels allowed (0..1) */
    uint8_t bright_clip_level;     /* pixel >= this counts as over-exposed */
    uint8_t dark_clip_level;       /* pixel <= this counts as crushed-black */
} phx_img_quality_cfg_t;

/* Bit flags describing what (if anything) is wrong with the frame. */
typedef enum {
    PHX_IMG_FLAG_TOO_DARK     = 1u << 0,
    PHX_IMG_FLAG_TOO_BRIGHT   = 1u << 1,
    PHX_IMG_FLAG_LOW_CONTRAST = 1u << 2,
    PHX_IMG_FLAG_SATURATED    = 1u << 3,
    PHX_IMG_FLAG_EMPTY        = 1u << 4,
} phx_img_quality_flag_t;

/* Single most-actionable hint for the operator. */
typedef enum {
    PHX_IMG_RECO_NONE = 0,
    PHX_IMG_RECO_MORE_LIGHT,
    PHX_IMG_RECO_LESS_LIGHT,
    PHX_IMG_RECO_REDUCE_GLARE,
    PHX_IMG_RECO_IMPROVE_FOCUS,
    PHX_IMG_RECO_RECAPTURE,
} phx_img_recommendation_t;

typedef struct {
    bool     passed;             /* true when flags == 0 */
    float    brightness;         /* mean pixel value, 0..255 */
    float    contrast;           /* std-dev / 255, 0..1 */
    float    saturated_fraction; /* clipped-pixel fraction, 0..1 */
    float    quality_score;      /* heuristic operator aid, 0..1 */
    uint32_t flags;              /* OR of phx_img_quality_flag_t */
    phx_img_recommendation_t recommendation;
} phx_img_quality_result_t;

/* Sensible defaults for an optical-bench LFT reader. Re-tune per board
 * at factory bring-up. */
phx_img_quality_cfg_t phx_img_quality_cfg_default(void);

/* Evaluate a grayscale frame. Never allocates, never fails: a NULL or
 * empty image returns a result with PHX_IMG_FLAG_EMPTY set and
 * passed == false. If cfg is NULL, defaults are used. */
phx_img_quality_result_t phx_img_quality_eval(const phx_image_t *image,
                                              const phx_img_quality_cfg_t *cfg);

/* Human-readable, locale-neutral recommendation string. */
const char *phx_img_recommendation_str(phx_img_recommendation_t r);

#ifdef __cplusplus
}
#endif
