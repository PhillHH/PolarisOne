#pragma once

/*
 * Phoenix camera capture backend — ESP32-S3 LCD_CAM DVP slave.
 *
 * Provides the frame-capture half of phx_camera (the SCCB control half
 * already lives in phx_camera.c). On ESP32-S3 the LCD_CAM peripheral
 * can run in CAM mode and pull 8-bit parallel data from the OV9281
 * over an 8-bit DVP bus with HSYNC / VSYNC / PCLK.
 *
 * The backend wires:
 *
 *      DVP D0..D7 → LCD_CAM camera input data lines
 *      VSYNC      → camera VSYNC
 *      HREF       → camera HREF (line valid)
 *      PCLK       → camera pixel clock
 *      XCLK       → MCLK out (24 MHz typical) — sourced via LEDC PWM
 *
 * Frames are received into a DMA-backed buffer in PSRAM. The user
 * supplies the buffer size; the backend allocates one or two ping-pong
 * buffers and signals frame-complete via a callback.
 *
 * Public datasheet references only — ESP32-S3 TRM section "LCD/CAM
 * controller" and OV9281 datasheet rev 2.04 timing diagrams.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "phx_camera.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int      data_gpio[8];     /* D0..D7 */
    int      pclk_gpio;
    int      vsync_gpio;
    int      href_gpio;
    int      xclk_gpio;        /* -1 if external clock */
    uint32_t xclk_hz;          /* typically 24_000_000 */
    uint16_t width;
    uint16_t height;
    uint32_t frame_buf_bytes;  /* width*height for GRAY8 */
    bool     double_buffer;
} phx_camera_lcdcam_config_t;

typedef void (*phx_camera_lcdcam_frame_cb_t)(const phx_camera_frame_t *frame, void *user);

esp_err_t phx_camera_lcdcam_init(const phx_camera_lcdcam_config_t *cfg);
esp_err_t phx_camera_lcdcam_deinit(void);

esp_err_t phx_camera_lcdcam_start(phx_camera_lcdcam_frame_cb_t cb, void *user);
esp_err_t phx_camera_lcdcam_stop(void);

/* Synchronous capture: blocks until next complete frame, copies into
 * the user-provided frame_out (must be backed by a buffer of the
 * configured size). */
esp_err_t phx_camera_lcdcam_capture(phx_camera_frame_t *frame_out, uint32_t timeout_ms);

/* Plug this module into phx_camera as the capture backend. */
esp_err_t phx_camera_lcdcam_install_as_backend(void);

bool phx_camera_lcdcam_is_running(void);

#ifdef __cplusplus
}
#endif
