#pragma once

/*
 * Phoenix microarray / microfluidic spot quantification.
 *
 * Some cartridge families are not single lateral-flow strips: they expose a
 * spotted assay field or a small microfluidic chamber that is imaged as a 2D
 * grid. This module provides a clean-room spot reader: circular foreground
 * mean, local annular background, optional control-spot normalization, and
 * per-spot 5PL concentration using Phoenix-owned assay models.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "phx_concentration.h"
#include "phx_measurement.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_MICROARRAY_MAX_SPOTS 64u

typedef enum {
    PHX_MICROARRAY_SPOT_ASSAY = 0,
    PHX_MICROARRAY_SPOT_CONTROL,
    PHX_MICROARRAY_SPOT_BLANK,
} phx_microarray_spot_role_t;

typedef struct {
    uint16_t x;
    uint16_t y;
    uint16_t radius;
    uint16_t bg_inner_radius;
    uint16_t bg_outer_radius;
    phx_microarray_spot_role_t role;
    phx_assay_model_t assay_model;
    bool has_assay_model;
    bool enabled;
} phx_microarray_spot_t;

typedef struct {
    phx_microarray_spot_t spots[PHX_MICROARRAY_MAX_SPOTS];
    uint16_t spot_count;
    float min_control_signal;
    float max_background_cv;
} phx_microarray_layout_t;

typedef struct {
    float foreground_mean;
    float background_mean;
    float background_cv;
    float net_signal;
    float normalized_signal;
    phx_quant_result_t quant;
    bool valid;
} phx_microarray_spot_result_t;

typedef struct {
    phx_microarray_spot_result_t spots[PHX_MICROARRAY_MAX_SPOTS];
    uint16_t spot_count;
    float control_mean;
    bool controls_valid;
    bool valid;
} phx_microarray_result_t;

phx_microarray_layout_t phx_microarray_layout_default(void);

esp_err_t phx_microarray_analyze(const phx_image_t *image,
                                 const phx_microarray_layout_t *layout,
                                 phx_microarray_result_t *out);

#ifdef __cplusplus
}
#endif
