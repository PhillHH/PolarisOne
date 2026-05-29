#pragma once

/*
 * Phoenix UI render module — clean-room minimal renderer for bring-up.
 *
 * Maps the display state machine (boot, idle, busy, calibrating,
 * capturing, measuring, done, error, led_test) to a 480x480 RGB565
 * framebuffer. Real screens (typography, icons, animations) come later
 * once the hardware is in hand; this module gives the panel something
 * recognizable to show during PCB bring-up.
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_circular_menu.h"
#include "phx_results_view.h"
#include "phx_settings_view.h"
#include "phoenix_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_UI_BOOT = 0,
    PHX_UI_IDLE,
    PHX_UI_BUSY,
    PHX_UI_CALIBRATING,
    PHX_UI_CAPTURING,
    PHX_UI_MEASURING,
    PHX_UI_DONE,
    PHX_UI_ERROR,
    PHX_UI_LED_TEST,
    PHX_UI_STATE_COUNT,
} phx_ui_state_t;

#define PHX_UI_FB_WIDTH  480u
#define PHX_UI_FB_HEIGHT 480u
#define PHX_UI_FB_PIXELS (PHX_UI_FB_WIDTH * PHX_UI_FB_HEIGHT)

phx_ui_state_t phx_ui_state_from_str(const char *s);
const char    *phx_ui_state_str(phx_ui_state_t s);

void phx_ui_render(phx_ui_state_t state, uint16_t *fb, uint32_t tick_ms);

void phx_ui_render_circular_menu(const phx_cmenu_t *menu, uint16_t *fb);
void phx_ui_render_results_view(const phx_results_view_t *view, uint16_t *fb);
void phx_ui_render_settings_view(const phx_settings_view_t *view, uint16_t *fb);
void phx_ui_render_timer_overlay(uint16_t *fb,
                                 uint32_t remaining_ms,
                                 uint32_t duration_ms,
                                 bool fired);

/* Helpers for tests. */
uint16_t phx_ui_rgb565(uint8_t r, uint8_t g, uint8_t b);
void     phx_ui_fill_rect(uint16_t *fb, uint16_t x, uint16_t y,
                          uint16_t w, uint16_t h, uint16_t color);
void     phx_ui_clear(uint16_t *fb, uint16_t color);

#ifdef __cplusplus
}
#endif
