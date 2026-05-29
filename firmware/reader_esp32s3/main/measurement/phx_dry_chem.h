#pragma once

/*
 * Phoenix dry-chemistry two-stage measurement framework.
 *
 * Dry-chemistry strips work by depositing a sample drop on a reagent
 * pad and waiting for a fixed reaction window during which a colored
 * product forms. Phoenix implements this as a two-stage flow:
 *
 *   Stage 1 — BASELINE  : capture the pad immediately after sample
 *                         application; serves as the per-strip background.
 *   Stage 2 — END_POINT : capture the pad after the reagent incubation
 *                         window; the result is the reflectance delta
 *                         vs. baseline.
 *
 * Compared to LFT this requires no test/control line geometry —
 * the whole pad is the ROI. Reflectance is computed against the
 * calibrated white reference embedded in the cartridge metadata.
 *
 * Math from open dry-chemistry literature on Kubelka-Munk transforms.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "phx_measurement.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_DRYCHEM_STAGE_IDLE = 0,
    PHX_DRYCHEM_STAGE_BASELINE_PENDING,
    PHX_DRYCHEM_STAGE_INCUBATING,
    PHX_DRYCHEM_STAGE_ENDPOINT_PENDING,
    PHX_DRYCHEM_STAGE_DONE,
    PHX_DRYCHEM_STAGE_FAILED,
} phx_drychem_stage_t;

typedef struct {
    uint32_t incubation_ms;       /* fixed reaction time, e.g. 60000 */
    uint16_t pad_x;               /* ROI in image pixels */
    uint16_t pad_y;
    uint16_t pad_w;
    uint16_t pad_h;
    uint8_t  white_reference;     /* expected pad gray-value if no reaction */
} phx_drychem_params_t;

typedef struct {
    float    reflectance;         /* 0..1 */
    float    absorbance;          /* -log10(reflectance) */
    float    km_remission;        /* Kubelka-Munk f(R) */
    uint8_t  mean_gray;
    uint8_t  std_gray;
    bool     saturated;
} phx_drychem_capture_t;

typedef struct {
    phx_drychem_capture_t baseline;
    phx_drychem_capture_t endpoint;
    float                 delta_reflectance;
    float                 delta_absorbance;
    bool                  valid;
} phx_drychem_result_t;

typedef struct phx_drychem phx_drychem_t;

phx_drychem_t      *phx_drychem_create(const phx_drychem_params_t *params);
void                phx_drychem_destroy(phx_drychem_t *d);

phx_drychem_stage_t phx_drychem_stage(const phx_drychem_t *d);

/* Begin baseline capture: caller invokes after sample applied. */
esp_err_t phx_drychem_begin_baseline(phx_drychem_t *d);

/* Submit a captured frame for the current stage. The pad ROI must
 * match the params supplied at create. */
esp_err_t phx_drychem_submit_frame(phx_drychem_t *d,
                                   const phx_image_t *image);

/* Tick once per loop iteration with current uptime_ms; the stage
 * machine advances PRE -> INCUBATING -> END_POINT_PENDING at the
 * configured time. */
esp_err_t phx_drychem_tick(phx_drychem_t *d, uint32_t now_ms);

esp_err_t phx_drychem_get_result(const phx_drychem_t *d,
                                 phx_drychem_result_t *out);

const char *phx_drychem_stage_str(phx_drychem_stage_t s);

#ifdef __cplusplus
}
#endif
