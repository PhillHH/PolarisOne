#pragma once

/*
 * Polaris One — circular touch menu (clean-room, renderer-agnostic).
 *
 * A radial menu places its items evenly around a circle — a natural fit
 * for the round 480x480 panel and for thumb navigation. This module is
 * pure layout + selection LOGIC: it owns the item list, tracks focus,
 * computes each item's screen coordinate, hit-tests touches, and invokes
 * the focused item's action. The existing framebuffer renderer
 * (phx_ui) draws the items at the positions this module reports, and the
 * touch router feeds it tap/swipe events. No LVGL dependency.
 *
 * CALLBACK OWNERSHIP — deliberate fix of a defect in the predecessor:
 *   The predecessor heap-allocated each callback (`new std::function`)
 *   and handed the raw pointer to the UI toolkit as user_data, freeing
 *   it only in a delete event — an easy memory leak if the menu is torn
 *   down first (flagged as a critical risk for a Class C build). Here the
 *   action is a plain C function pointer + user context stored INSIDE the
 *   item array, so its lifetime is exactly the menu's lifetime. No heap,
 *   no leak, no delete-event juggling.
 *
 * Pure logic, no heap, host-testable. UI navigation is non-diagnostic and
 * does not affect the IVDR Class A classification (Ground Rule 7).
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_CMENU_MAX_ITEMS 12

/* Action invoked when an item is activated. The menu stores this by
 * value (pointer + user) — it does NOT take ownership of any heap. */
typedef void (*phx_cmenu_action_fn)(uint8_t item_id, void *user);

typedef struct {
    uint8_t             id;        /* application-defined id */
    const char         *label;     /* i18n key or literal (not copied) */
    int16_t             icon;      /* icon id, -1 = none */
    bool                enabled;
    phx_cmenu_action_fn on_select; /* may be NULL */
    void               *user;      /* passed back to on_select */
} phx_cmenu_item_t;

typedef struct { int16_t x, y; } phx_cmenu_point_t;

typedef struct {
    int16_t          cx, cy;       /* circle centre in framebuffer pixels */
    int16_t          radius;       /* layout radius */
    uint8_t          count;
    uint8_t          focus;        /* index of the focused item */
    bool             wrap;         /* wrap navigation at the ends */
    phx_cmenu_item_t items[PHX_CMENU_MAX_ITEMS];
} phx_cmenu_t;

/* Initialise an empty menu centred at (cx,cy) with the given layout
 * radius. wrap defaults to true. */
void phx_cmenu_init(phx_cmenu_t *m, int16_t cx, int16_t cy, int16_t radius);

/* Append an item (copied by value). Returns false if full or null. */
bool phx_cmenu_add(phx_cmenu_t *m, const phx_cmenu_item_t *item);

/* Move focus to the next/previous ENABLED item. Disabled items are
 * skipped. No-op if no enabled item exists. */
void phx_cmenu_focus_next(phx_cmenu_t *m);
void phx_cmenu_focus_prev(phx_cmenu_t *m);

/* Set focus to a specific index if it is enabled; returns success. */
bool phx_cmenu_focus_set(phx_cmenu_t *m, uint8_t index);

/* Screen position of item `index`, evenly spaced starting at the top
 * (12 o'clock) and going clockwise. Out-of-range returns the centre. */
phx_cmenu_point_t phx_cmenu_item_position(const phx_cmenu_t *m, uint8_t index);

/* Return the index of the item whose centre is within `hit_radius` of
 * (x,y) — the nearest such item — or -1 if none. */
int phx_cmenu_hit_test(const phx_cmenu_t *m, int16_t x, int16_t y,
                       int16_t hit_radius);

/* Invoke the focused item's action if it is enabled and has a callback.
 * Returns true if a callback was invoked. */
bool phx_cmenu_activate(const phx_cmenu_t *m);

/* Activate the item at `index` directly (e.g. from a tap hit-test). */
bool phx_cmenu_activate_index(const phx_cmenu_t *m, uint8_t index);

const phx_cmenu_item_t *phx_cmenu_focused(const phx_cmenu_t *m);

#ifdef __cplusplus
}
#endif
