#pragma once

/*
 * Phoenix touch event router — clean-room.
 *
 * Translates raw touch points from phx_touch into UI-level events
 * (taps, swipes, long-press) and dispatches them to UI regions
 * registered by the display state machine. Sits between the touch
 * driver and the UI render module so phx_ui can stay pure (state →
 * pixels) while phx_touch_router owns the event semantics.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "phx_touch.h"
#include "phx_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_TOUCH_ROUTER_MAX_REGIONS 8

typedef enum {
    PHX_TOUCH_EVT_TAP = 0,
    PHX_TOUCH_EVT_LONG_PRESS,
    PHX_TOUCH_EVT_SWIPE_LEFT,
    PHX_TOUCH_EVT_SWIPE_RIGHT,
    PHX_TOUCH_EVT_SWIPE_UP,
    PHX_TOUCH_EVT_SWIPE_DOWN,
} phx_touch_evt_kind_t;

typedef struct {
    uint16_t x;
    uint16_t y;
    uint16_t w;
    uint16_t h;
    uint16_t region_id;
    bool     enabled;
} phx_touch_region_t;

typedef void (*phx_touch_region_cb_t)(uint16_t region_id,
                                      phx_touch_evt_kind_t evt,
                                      uint16_t x, uint16_t y,
                                      void *user);

esp_err_t phx_touch_router_init(uint32_t long_press_ms, uint16_t swipe_min_px);

esp_err_t phx_touch_router_set_callback(phx_touch_region_cb_t cb, void *user);

/* Replace the active region set in one shot when the UI state changes. */
esp_err_t phx_touch_router_set_regions(const phx_touch_region_t *regions,
                                       uint8_t count);

/* Convenience: install per-state default region sets for the bring-up UI. */
esp_err_t phx_touch_router_apply_state_regions(phx_ui_state_t state);

/* Feed one frame of touch points (typically from phx_touch_poll). */
esp_err_t phx_touch_router_feed(const phx_touch_point_t *points, uint8_t count,
                                uint32_t now_ms);

#ifdef __cplusplus
}
#endif
