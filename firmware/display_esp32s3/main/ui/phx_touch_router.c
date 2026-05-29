/*
 * Phoenix touch event router — clean-room.
 */

#include "phx_touch_router.h"

#include <stdlib.h>
#include <string.h>

static phx_touch_region_t      s_regions[PHX_TOUCH_ROUTER_MAX_REGIONS];
static uint8_t                 s_region_count;
static phx_touch_region_cb_t   s_cb;
static void                   *s_cb_user;
static uint32_t                s_long_press_ms = 800;
static uint16_t                s_swipe_min_px = 80;

/* Touch tracking state — one slot per touch ID. */
typedef struct {
    bool     active;
    uint8_t  id;
    uint16_t start_x;
    uint16_t start_y;
    uint32_t start_ms;
    bool     long_press_fired;
} touch_track_t;

static touch_track_t s_tracks[PHX_TOUCH_MAX_POINTS];

static int find_region(uint16_t x, uint16_t y) {
    for (uint8_t i = 0; i < s_region_count; ++i) {
        if (!s_regions[i].enabled) continue;
        if (x >= s_regions[i].x && x < s_regions[i].x + s_regions[i].w &&
            y >= s_regions[i].y && y < s_regions[i].y + s_regions[i].h) {
            return i;
        }
    }
    return -1;
}

static touch_track_t *find_or_alloc_track(uint8_t id) {
    for (int i = 0; i < PHX_TOUCH_MAX_POINTS; ++i) {
        if (s_tracks[i].active && s_tracks[i].id == id) return &s_tracks[i];
    }
    for (int i = 0; i < PHX_TOUCH_MAX_POINTS; ++i) {
        if (!s_tracks[i].active) return &s_tracks[i];
    }
    return NULL;
}

esp_err_t phx_touch_router_init(uint32_t long_press_ms, uint16_t swipe_min_px) {
    memset(s_regions, 0, sizeof(s_regions));
    memset(s_tracks,  0, sizeof(s_tracks));
    s_region_count = 0;
    s_long_press_ms = long_press_ms ? long_press_ms : 800;
    s_swipe_min_px = swipe_min_px ? swipe_min_px : 80;
    return ESP_OK;
}

esp_err_t phx_touch_router_set_callback(phx_touch_region_cb_t cb, void *user) {
    s_cb = cb;
    s_cb_user = user;
    return ESP_OK;
}

esp_err_t phx_touch_router_set_regions(const phx_touch_region_t *regions,
                                       uint8_t count) {
    if (count > PHX_TOUCH_ROUTER_MAX_REGIONS) return ESP_ERR_NO_MEM;
    if (regions && count) memcpy(s_regions, regions, sizeof(s_regions[0]) * count);
    else                  memset(s_regions, 0, sizeof(s_regions));
    s_region_count = count;
    return ESP_OK;
}

esp_err_t phx_touch_router_apply_state_regions(phx_ui_state_t state) {
    /* Bring-up default: single full-screen tap region per state. The
     * production UI will instantiate per-state buttons (start, eject,
     * back, settings) once the visual design is finalized. */
    phx_touch_region_t r = {
        .x = 0, .y = 0,
        .w = PHX_UI_FB_WIDTH, .h = PHX_UI_FB_HEIGHT,
        .region_id = (uint16_t)state,
        .enabled = true,
    };
    return phx_touch_router_set_regions(&r, 1);
}

static void emit(uint16_t region_id, phx_touch_evt_kind_t evt,
                 uint16_t x, uint16_t y) {
    if (s_cb) s_cb(region_id, evt, x, y, s_cb_user);
}

esp_err_t phx_touch_router_feed(const phx_touch_point_t *points, uint8_t count,
                                uint32_t now_ms) {
    if (!points) return ESP_ERR_INVALID_ARG;

    /* Mark all tracks as "candidate inactive" then re-activate from input. */
    bool track_seen[PHX_TOUCH_MAX_POINTS] = {0};

    for (uint8_t i = 0; i < count; ++i) {
        const phx_touch_point_t *p = &points[i];
        touch_track_t *tr = find_or_alloc_track(p->id);
        if (!tr) continue;

        if (!tr->active) {
            tr->active = true;
            tr->id = p->id;
            tr->start_x = p->x;
            tr->start_y = p->y;
            tr->start_ms = now_ms;
            tr->long_press_fired = false;
        }

        if (p->event == PHX_TOUCH_EVENT_UP) {
            int dx = (int)p->x - (int)tr->start_x;
            int dy = (int)p->y - (int)tr->start_y;
            int abs_dx = dx < 0 ? -dx : dx;
            int abs_dy = dy < 0 ? -dy : dy;

            if (abs_dx >= (int)s_swipe_min_px && abs_dx > abs_dy) {
                emit(0xFFFF,
                     dx > 0 ? PHX_TOUCH_EVT_SWIPE_RIGHT : PHX_TOUCH_EVT_SWIPE_LEFT,
                     p->x, p->y);
            } else if (abs_dy >= (int)s_swipe_min_px && abs_dy > abs_dx) {
                emit(0xFFFF,
                     dy > 0 ? PHX_TOUCH_EVT_SWIPE_DOWN : PHX_TOUCH_EVT_SWIPE_UP,
                     p->x, p->y);
            } else if (!tr->long_press_fired) {
                int region = find_region(p->x, p->y);
                if (region >= 0) {
                    emit(s_regions[region].region_id, PHX_TOUCH_EVT_TAP,
                         p->x, p->y);
                }
            }

            tr->active = false;
        } else {
            /* DOWN or MOVE — check for long-press elapsed. */
            track_seen[tr - s_tracks] = true;
            if (!tr->long_press_fired &&
                now_ms - tr->start_ms >= s_long_press_ms) {
                int region = find_region(p->x, p->y);
                if (region >= 0) {
                    emit(s_regions[region].region_id, PHX_TOUCH_EVT_LONG_PRESS,
                         p->x, p->y);
                    tr->long_press_fired = true;
                }
            }
        }
    }

    /* Tracks not seen in this frame are treated as lifted. */
    for (int i = 0; i < PHX_TOUCH_MAX_POINTS; ++i) {
        if (s_tracks[i].active && !track_seen[i]) {
            s_tracks[i].active = false;
        }
    }
    return ESP_OK;
}
