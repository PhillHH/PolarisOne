/*
 * Phoenix WS2812 / SK6812 RMT backend — clean-room implementation.
 *
 * See phx_led_ws2812.h. Uses the ESP-IDF v5 new RMT TX API:
 *   - 10 MHz tick resolution → 100 ns per RMT symbol unit.
 *   - One RMT symbol per WS2812 bit (level high then level low).
 *   - Reset pulse synthesized as a trailing symbol with 600+ tick low.
 *
 * If the IDF doesn't expose the new RMT headers (older sandbox / host
 * tests), the file compiles to no-op stubs so the engine still links.
 */

#include "phx_led_ws2812.h"

#include <stdlib.h>
#include <string.h>

#if __has_include("driver/rmt_tx.h")
#  include "driver/rmt_tx.h"
#  define PHX_LED_WS2812_HAVE_RMT 1
#else
#  define PHX_LED_WS2812_HAVE_RMT 0
#endif

#define WS2812_RESOLUTION_HZ  (10u * 1000u * 1000u)  /* 10 MHz, 100 ns/tick */
#define WS2812_T0H_TICKS      4u   /* 400 ns */
#define WS2812_T0L_TICKS      8u   /* 800 ns */
#define WS2812_T1H_TICKS      8u   /* 800 ns */
#define WS2812_T1L_TICKS      4u   /* 400 ns */
#define WS2812_RESET_TICKS    600u /* 60 us */

#define PHX_LED_WS2812_MAX_BYTES_PER_PIXEL 4u
#define PHX_LED_WS2812_MAX_SYMBOLS \
    (PHX_LED_MAX_PIXELS * PHX_LED_WS2812_MAX_BYTES_PER_PIXEL * 8u + 1u)

#if PHX_LED_WS2812_HAVE_RMT
static rmt_channel_handle_t s_chan;
static rmt_encoder_handle_t s_encoder;
static rmt_symbol_word_t    s_symbols[PHX_LED_WS2812_MAX_SYMBOLS];
#endif

static phx_led_ws2812_config_t s_cfg;
static bool                    s_initialized;

esp_err_t phx_led_ws2812_init(const phx_led_ws2812_config_t *cfg) {
    if (!cfg || cfg->pixel_count == 0 || cfg->pixel_count > PHX_LED_MAX_PIXELS) {
        return ESP_ERR_INVALID_ARG;
    }
    s_cfg = *cfg;
#if PHX_LED_WS2812_HAVE_RMT
    rmt_tx_channel_config_t tx_cfg = {
        .gpio_num = cfg->gpio_num,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = WS2812_RESOLUTION_HZ,
        .mem_block_symbols = 64,
        .trans_queue_depth = 4,
    };
    esp_err_t err = rmt_new_tx_channel(&tx_cfg, &s_chan);
    if (err != ESP_OK) return err;

    rmt_copy_encoder_config_t enc_cfg;
    err = rmt_new_copy_encoder(&enc_cfg, &s_encoder);
    if (err != ESP_OK) {
        rmt_del_channel(s_chan);
        s_chan = NULL;
        return err;
    }
    err = rmt_enable(s_chan);
    if (err != ESP_OK) return err;
#endif
    s_initialized = true;
    return ESP_OK;
}

esp_err_t phx_led_ws2812_deinit(void) {
    if (!s_initialized) return ESP_OK;
#if PHX_LED_WS2812_HAVE_RMT
    if (s_encoder) { rmt_del_encoder(s_encoder); s_encoder = NULL; }
    if (s_chan) {
        rmt_disable(s_chan);
        rmt_del_channel(s_chan);
        s_chan = NULL;
    }
#endif
    s_initialized = false;
    return ESP_OK;
}

#if PHX_LED_WS2812_HAVE_RMT
static rmt_symbol_word_t encode_bit(int bit) {
    rmt_symbol_word_t s = {
        .level0 = 1,
        .duration0 = bit ? WS2812_T1H_TICKS : WS2812_T0H_TICKS,
        .level1 = 0,
        .duration1 = bit ? WS2812_T1L_TICKS : WS2812_T0L_TICKS,
    };
    return s;
}
#endif

static uint8_t bytes_per_pixel(phx_led_wire_order_t o) {
    return (o == PHX_LED_ORDER_GRBW || o == PHX_LED_ORDER_RGBW) ? 4u : 3u;
}

static void pack_pixel(const phx_rgbw_t *p, phx_led_wire_order_t o, uint8_t out[4]) {
    switch (o) {
        case PHX_LED_ORDER_GRB:  out[0] = p->g; out[1] = p->r; out[2] = p->b; break;
        case PHX_LED_ORDER_RGB:  out[0] = p->r; out[1] = p->g; out[2] = p->b; break;
        case PHX_LED_ORDER_GRBW: out[0] = p->g; out[1] = p->r; out[2] = p->b; out[3] = p->w; break;
        case PHX_LED_ORDER_RGBW: out[0] = p->r; out[1] = p->g; out[2] = p->b; out[3] = p->w; break;
        default:                 out[0] = p->g; out[1] = p->r; out[2] = p->b; break;
    }
}

void phx_led_ws2812_apply(const phx_rgbw_t *pixels, uint16_t count, void *user) {
    (void)user;
    if (!s_initialized || !pixels || count == 0) return;
    if (count > s_cfg.pixel_count) count = s_cfg.pixel_count;

#if PHX_LED_WS2812_HAVE_RMT
    uint8_t bpp = bytes_per_pixel(s_cfg.order);
    size_t sym_idx = 0;
    for (uint16_t i = 0; i < count; ++i) {
        uint8_t ch[4] = {0};
        pack_pixel(&pixels[i], s_cfg.order, ch);
        for (uint8_t b = 0; b < bpp; ++b) {
            uint8_t byte = ch[b];
            for (int bit = 7; bit >= 0; --bit) {
                if (sym_idx >= PHX_LED_WS2812_MAX_SYMBOLS - 1) goto send;
                s_symbols[sym_idx++] = encode_bit((byte >> bit) & 1);
            }
        }
    }
send:
    /* Reset / latch low pulse. */
    s_symbols[sym_idx].level0 = 0;
    s_symbols[sym_idx].duration0 = WS2812_RESET_TICKS / 2;
    s_symbols[sym_idx].level1 = 0;
    s_symbols[sym_idx].duration1 = WS2812_RESET_TICKS / 2;
    sym_idx++;

    rmt_transmit_config_t tx_cfg = { .loop_count = 0 };
    rmt_transmit(s_chan, s_encoder, s_symbols, sym_idx * sizeof(s_symbols[0]), &tx_cfg);
    rmt_tx_wait_all_done(s_chan, 100);  /* 100 ms */
#else
    (void)bytes_per_pixel; (void)pack_pixel; (void)pixels; (void)count;
#endif
}
