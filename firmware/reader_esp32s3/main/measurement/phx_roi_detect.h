#pragma once

/*
 * Polaris One — adaptive test-strip / ROI auto-detection (clean-room).
 *
 * Instead of relying on a fixed pixel rectangle, this module finds the
 * test strip in the captured grayscale frame and derives the
 * line-analysis ROI automatically, so small shifts or rotations of the
 * cartridge do not break the measurement.
 *
 * The predecessor did this with OpenCV (adaptive edge detection,
 * findContours, approxPolyDP, contour filtering). Polaris One firmware
 * is plain C with no OpenCV, so we reach the SAME goal with a lighter,
 * deterministic method that needs no contour library:
 *
 *   1. Estimate the background level from the image border.
 *   2. Build row and column "saliency" projections = how far each
 *      row/column mean deviates from the background, in the configured
 *      polarity (strip brighter or darker than its surroundings).
 *   3. Threshold each projection adaptively (a fraction of its own peak)
 *      and take the largest contiguous run — that band is the strip
 *      extent on that axis. The two runs give the strip bounding box.
 *   4. Validate the box against expected aspect ratio and area fraction,
 *      and score a detection confidence.
 *   5. Derive the line-analysis ROI as the central fraction of the strip
 *      along the flow axis, spanning the full strip across it — ready to
 *      hand to phx_run_measurement().
 *
 * O(W·H), single pass for the projections, no heap (bounded static
 * buffers). Deterministic. ROI detection is non-diagnostic image
 * pre-processing and does not affect the IVDR Class A classification
 * (Ground Rule 7).
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_lens.h"
#include "phx_measurement.h"   /* phx_image_t, phx_strip_roi_t, phx_axis_t */

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_ROI_MAX_DIM 2048   /* max width or height handled */

typedef struct {
    phx_axis_t flow_axis;          /* long axis of the strip */
    bool   strip_brighter_than_bg; /* polarity vs. background */
    float  min_area_fraction;      /* strip-area / image-area lower bound */
    float  max_area_fraction;      /* upper bound */
    float  min_aspect;             /* long/short ratio lower bound */
    float  max_aspect;             /* upper bound */
    float  roi_center_fraction;    /* portion of strip length used as line ROI */
    float  saliency_threshold_frac;/* threshold as fraction of peak saliency */
} phx_roi_config_t;

typedef struct {
    bool     detected;
    uint16_t x, y, w, h;     /* detected strip bounding box */
    phx_strip_roi_t line_roi;/* ROI for line analysis (feeds the pipeline) */
    float    confidence;     /* 0..1 */
    float    aspect;         /* measured long/short ratio */
    float    area_fraction;  /* strip area / image area */
    bool     lens_compensated;
} phx_roi_result_t;

phx_roi_config_t phx_roi_config_default(void);

/* Detect the strip and ROI. Never allocates; on any failure (null/empty
 * image, oversized dimensions, no salient band, failed validation) it
 * returns a result with detected == false. */
phx_roi_result_t phx_roi_detect(const phx_image_t *image,
                                const phx_roi_config_t *cfg);

phx_roi_result_t phx_roi_detect_with_lens(const phx_image_t *image,
                                          const phx_lens_config_t *lens,
                                          uint8_t *scratch,
                                          uint32_t scratch_capacity,
                                          const phx_roi_config_t *cfg);

#ifdef __cplusplus
}
#endif
