#pragma once

/*
 * Polaris One — deterministic lens distortion compensation.
 *
 * The DX365-derived requirement list includes a useLensCompensation stage before
 * ROI extraction. This module implements a small clean-room radial/tangential
 * undistortion step for grayscale frames. It is optical pre-processing only;
 * assay interpretation remains in the deterministic measurement pipeline.
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_measurement.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool  enabled;
    float cx;     /* optical center in pixels */
    float cy;
    float k1;     /* radial coefficients */
    float k2;
    float p1;     /* tangential coefficients */
    float p2;
    float scale;  /* normalization radius in pixels */
} phx_lens_config_t;

typedef struct {
    bool     valid;
    bool     applied;
    uint16_t width;
    uint16_t height;
    uint32_t pixels_written;
} phx_lens_result_t;

phx_lens_config_t phx_lens_config_identity(uint16_t width, uint16_t height);

bool phx_lens_config_is_valid(const phx_lens_config_t *cfg,
                              uint16_t width,
                              uint16_t height);

bool phx_lens_undistort_point(const phx_lens_config_t *cfg,
                              float x_corrected,
                              float y_corrected,
                              float *x_source,
                              float *y_source);

phx_lens_result_t phx_lens_undistort_image(const phx_image_t *src,
                                           const phx_lens_config_t *cfg,
                                           uint8_t *dst,
                                           uint32_t dst_capacity);

#ifdef __cplusplus
}
#endif
