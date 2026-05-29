#pragma once

/*
 * Polaris One — measurement frame acquisition policy (clean-room).
 *
 * Sits between MEASURE and the camera: it asks the real OV9281 / LCD_CAM
 * capture backend for a frame, VALIDATES it (not all-black, not blown-out,
 * not flat/blank), RETRIES on failure, and — only when explicitly allowed
 * for bring-up — falls back to a synthetic frame. Crucially it reports the
 * SOURCE of the frame (camera vs synthetic), so a result derived from a
 * synthetic/bring-up frame can be flagged as non-clinical.
 *
 * This is the seam that "arms" the real capture path: production installs
 * the camera backend with fallback disabled (real frames only); bring-up
 * enables the synthetic fallback. The capture/synthesise functions are
 * passed in as callbacks, so this policy is hardware-free and fully
 * host-testable; reader_main wraps phx_camera_capture() as the camera
 * callback and phx_synthesize_strip_image() as the synthetic one.
 *
 * Class A: a real, reportable result must originate from a real optical
 * read. The source flag lets QC/result refuse to report a synthetic frame
 * in production (Ground Rule 7 — the reader does not fabricate results).
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_ACQUIRE_SOURCE_NONE = 0,   /* no usable frame produced */
    PHX_ACQUIRE_SOURCE_CAMERA,     /* real optical capture */
    PHX_ACQUIRE_SOURCE_SYNTHETIC,  /* bring-up fallback (NOT a real read) */
} phx_acquire_source_t;

/* Fill a width*height grayscale buffer. Returns true on a complete frame. */
typedef bool (*phx_acquire_capture_fn)(uint8_t *buf, uint16_t width,
                                       uint16_t height, void *user);
/* Generate a synthetic bring-up frame into the buffer. */
typedef void (*phx_acquire_synth_fn)(uint8_t *buf, uint16_t width,
                                     uint16_t height, void *user);

typedef struct {
    phx_acquire_capture_fn camera;        /* real capture (NULL = no camera) */
    void                  *camera_user;
    phx_acquire_synth_fn   synth;         /* synthetic generator (NULL = none) */
    void                  *synth_user;
    uint8_t                retries;        /* extra camera attempts before giving up */
    bool                   allow_synthetic_fallback; /* bring-up: true; production: false */
    /* Frame validity gate (grayscale 0..255). */
    float                  min_mean;       /* reject near-black (dead sensor / cap on) */
    float                  max_mean;       /* reject blown-out */
    float                  min_stddev;     /* reject flat/blank (no strip structure) */
} phx_acquire_config_t;

typedef struct {
    phx_acquire_source_t source;
    bool                 ok;            /* a usable frame is in the buffer */
    uint8_t              camera_attempts;
    float                mean;
    float                stddev;
} phx_acquire_result_t;

/* Sensible bring-up defaults (camera+synthetic fallback enabled). */
phx_acquire_config_t phx_acquire_config_default(void);

/* Acquire a frame into `buf` (must be width*height bytes). Tries the
 * camera (with retries + validation), then the synthetic fallback if
 * allowed. Reports the source and frame stats. */
phx_acquire_result_t phx_acquire(const phx_acquire_config_t *cfg,
                                 uint8_t *buf, uint16_t width, uint16_t height);

const char *phx_acquire_source_str(phx_acquire_source_t s);

#ifdef __cplusplus
}
#endif
