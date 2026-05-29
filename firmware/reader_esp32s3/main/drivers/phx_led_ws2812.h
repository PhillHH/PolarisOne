#pragma once

/*
 * Phoenix WS2812 / SK6812 RMT backend — clean-room implementation.
 *
 * Drives the addressable status ring with the ESP32-S3 RMT peripheral.
 * Plugs into the phx_led engine via phx_led_ws2812_apply (matches the
 * phx_led_apply_pixels_fn signature).
 *
 * GPIO and channel order (RGB vs GRB vs RGBW) are configurable at init
 * so the same module supports WS2812 (GRB), WS2812B (GRB), and SK6812
 * RGBW chips without code changes.
 *
 * Timing is taken from the public WS2812B datasheet (rev 2020-09):
 *   T0H = 400 ns ± 150 ns, T0L = 850 ns ± 150 ns
 *   T1H = 800 ns ± 150 ns, T1L = 450 ns ± 150 ns
 *   reset = >= 50 us low
 *
 * No proprietary timing values or LED driver code were carried over.
 */

#include <stdint.h>

#include "esp_err.h"
#include "phx_led.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_LED_ORDER_GRB = 0,   /* WS2812 / WS2812B / SK6812-RGB */
    PHX_LED_ORDER_RGB = 1,
    PHX_LED_ORDER_GRBW = 2,  /* SK6812 RGBW */
    PHX_LED_ORDER_RGBW = 3,
} phx_led_wire_order_t;

typedef struct {
    int                  gpio_num;
    uint16_t             pixel_count;
    phx_led_wire_order_t order;
} phx_led_ws2812_config_t;

esp_err_t phx_led_ws2812_init(const phx_led_ws2812_config_t *cfg);
esp_err_t phx_led_ws2812_deinit(void);

/* Compatible with phx_led_apply_pixels_fn (callback into engine). */
void phx_led_ws2812_apply(const phx_rgbw_t *pixels, uint16_t count, void *user);

#ifdef __cplusplus
}
#endif
