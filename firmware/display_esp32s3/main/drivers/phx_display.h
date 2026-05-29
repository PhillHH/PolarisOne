#pragma once

/*
 * Phoenix display driver — clean-room skeleton for the ST7701S
 * round 480x480 IPS panel.
 *
 * The ST7701S accepts configuration over a 3-line / 4-line SPI command
 * channel and pumps pixels over a parallel RGB18 (or RGB16 / RGB24)
 * data bus. Init sequence values come from the public Sitronix
 * ST7701S datasheet (rev 1.4). The pixel pump path (LCD_CAM on
 * ESP32-S3) is delegated to a backend hook so the driver stays
 * board-agnostic.
 *
 * No proprietary init sequences from the original firmware were
 * carried over.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_DISPLAY_WIDTH   480u
#define PHX_DISPLAY_HEIGHT  480u

typedef enum {
    PHX_DISPLAY_BUS_RGB18 = 0,
    PHX_DISPLAY_BUS_RGB16,
    PHX_DISPLAY_BUS_RGB24,
} phx_display_bus_t;

typedef struct {
    /* SPI command channel (low rate, used at init). */
    int spi_host;       /* SPI host index */
    int spi_clk_hz;     /* typically 1_000_000 */
    int cs_gpio;
    int sck_gpio;
    int sda_gpio;
    int reset_gpio;
    int backlight_gpio; /* -1 if not gated by GPIO */

    /* Parallel data bus (configured by backend). */
    phx_display_bus_t bus;
} phx_display_config_t;

/* Backend hook for pumping framebuffer pixels to the panel. */
typedef esp_err_t (*phx_display_pump_fn)(const uint16_t *framebuffer_rgb565,
                                         uint16_t width, uint16_t height, void *user);

typedef struct {
    phx_display_pump_fn pump;
    void               *user;
} phx_display_backend_t;

void phx_display_set_backend(const phx_display_backend_t *backend);

esp_err_t phx_display_init(const phx_display_config_t *cfg);
esp_err_t phx_display_deinit(void);

esp_err_t phx_display_send_command(uint8_t cmd, const uint8_t *args, size_t arg_len);
esp_err_t phx_display_reset(void);
esp_err_t phx_display_set_backlight(bool on);

/* Push the framebuffer to the panel. Backend implements the LCD_CAM /
 * DMA path; this is a no-op when no backend is installed. */
esp_err_t phx_display_present(const uint16_t *fb_rgb565);

bool phx_display_is_initialized(void);

#ifdef __cplusplus
}
#endif
