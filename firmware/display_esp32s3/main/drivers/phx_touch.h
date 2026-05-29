#pragma once

/*
 * Phoenix capacitive touch driver — clean-room.
 *
 * Targets the two most common capacitive touch controllers used
 * with ST7701S round panels:
 *
 *   FocalTech FT6x36 / FT6336U  (I2C addr 0x38, ~250 Hz max)
 *   Goodix     GT911 / GT911L   (I2C addr 0x14 or 0x5D)
 *
 * The driver auto-detects which chip is present at init.
 * Register maps come from the public chip datasheets.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_TOUCH_MAX_POINTS 5

typedef enum {
    PHX_TOUCH_CHIP_UNKNOWN = 0,
    PHX_TOUCH_CHIP_FT6X36,
    PHX_TOUCH_CHIP_GT911,
} phx_touch_chip_t;

typedef enum {
    PHX_TOUCH_EVENT_DOWN = 0,
    PHX_TOUCH_EVENT_UP,
    PHX_TOUCH_EVENT_MOVE,
} phx_touch_event_t;

typedef struct {
    uint8_t  id;
    uint16_t x;
    uint16_t y;
    uint8_t  weight;
    uint8_t  area;
    phx_touch_event_t event;
} phx_touch_point_t;

typedef struct {
    int      i2c_port;
    int      sda_gpio;
    int      scl_gpio;
    int      irq_gpio;        /* -1 if polled */
    int      reset_gpio;
    uint32_t freq_hz;          /* typically 400_000 */
    uint16_t panel_width;
    uint16_t panel_height;
} phx_touch_config_t;

typedef void (*phx_touch_cb_t)(const phx_touch_point_t *points,
                               uint8_t count, void *user);

esp_err_t phx_touch_init(const phx_touch_config_t *cfg);
esp_err_t phx_touch_deinit(void);

esp_err_t phx_touch_set_callback(phx_touch_cb_t cb, void *user);

/* Synchronous poll. Returns the number of active points (0..N). */
int phx_touch_poll(phx_touch_point_t *out, uint8_t cap);

phx_touch_chip_t phx_touch_active_chip(void);
const char      *phx_touch_chip_str(phx_touch_chip_t c);

#ifdef __cplusplus
}
#endif
