#pragma once

/*
 * Phoenix display pixel pump backend — ESP32-S3 LCD_CAM RGB parallel.
 *
 * The ST7701S panel takes pixel data over an 18-bit parallel RGB bus
 * (R[5:0], G[5:0], B[5:0]) plus HSYNC, VSYNC, DE, and PCLK. ESP32-S3
 * LCD_CAM peripheral generates this bus directly via the esp_lcd
 * RGB panel driver.
 *
 * This module plugs into phx_display as the pump backend.
 */

#include <stdint.h>

#include "esp_err.h"
#include "phx_display.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int      data_gpio[18];   /* R0..R5, G0..G5, B0..B5 */
    int      hsync_gpio;
    int      vsync_gpio;
    int      de_gpio;
    int      pclk_gpio;
    uint32_t pclk_hz;          /* typically 30_000_000 */
    /* Timing in pixel clocks (per ST7701S datasheet defaults). */
    uint16_t hsync_pulse_width;
    uint16_t hsync_back_porch;
    uint16_t hsync_front_porch;
    uint16_t vsync_pulse_width;
    uint16_t vsync_back_porch;
    uint16_t vsync_front_porch;
    bool     hsync_idle_low;
    bool     vsync_idle_low;
    bool     pclk_active_neg;
} phx_display_lcdcam_config_t;

esp_err_t phx_display_lcdcam_init(const phx_display_lcdcam_config_t *cfg);
esp_err_t phx_display_lcdcam_deinit(void);

/* Sync push of one full framebuffer to the panel. */
esp_err_t phx_display_lcdcam_pump(const uint16_t *framebuffer_rgb565,
                                  uint16_t width, uint16_t height, void *user);

esp_err_t phx_display_lcdcam_install_as_backend(void);

#ifdef __cplusplus
}
#endif
