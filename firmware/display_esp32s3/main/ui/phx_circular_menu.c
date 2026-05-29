/*
 * Polaris One — circular touch menu (clean-room).
 * See phx_circular_menu.h for the contract and the callback-ownership note.
 */

#include "phx_circular_menu.h"

#include <math.h>
#include <stddef.h>

void phx_cmenu_init(phx_cmenu_t *m, int16_t cx, int16_t cy, int16_t radius) {
    if (!m) return;
    m->cx = cx;
    m->cy = cy;
    m->radius = radius;
    m->count = 0;
    m->focus = 0;
    m->wrap = true;
    for (uint8_t i = 0; i < PHX_CMENU_MAX_ITEMS; ++i) {
        m->items[i] = (phx_cmenu_item_t){0};
    }
}

bool phx_cmenu_add(phx_cmenu_t *m, const phx_cmenu_item_t *item) {
    if (!m || !item) return false;
    if (m->count >= PHX_CMENU_MAX_ITEMS) return false;
    m->items[m->count] = *item;     /* by value — no heap, no ownership transfer */
    ++m->count;
    return true;
}

static bool any_enabled(const phx_cmenu_t *m) {
    for (uint8_t i = 0; i < m->count; ++i) {
        if (m->items[i].enabled) return true;
    }
    return false;
}

/* Step focus by +1 or -1, skipping disabled items, honouring wrap. */
static void focus_step(phx_cmenu_t *m, int dir) {
    if (!m || m->count == 0 || !any_enabled(m)) return;
    int n = (int)m->count;
    int idx = (int)m->focus;
    for (int tries = 0; tries < n; ++tries) {
        idx += dir;
        if (idx < 0) {
            if (!m->wrap) { idx = 0; }
            else idx = n - 1;
        } else if (idx >= n) {
            if (!m->wrap) { idx = n - 1; }
            else idx = 0;
        }
        if (m->items[idx].enabled) {
            m->focus = (uint8_t)idx;
            return;
        }
    }
}

void phx_cmenu_focus_next(phx_cmenu_t *m) { focus_step(m, +1); }
void phx_cmenu_focus_prev(phx_cmenu_t *m) { focus_step(m, -1); }

bool phx_cmenu_focus_set(phx_cmenu_t *m, uint8_t index) {
    if (!m || index >= m->count) return false;
    if (!m->items[index].enabled) return false;
    m->focus = index;
    return true;
}

phx_cmenu_point_t phx_cmenu_item_position(const phx_cmenu_t *m, uint8_t index) {
    phx_cmenu_point_t p = { 0, 0 };
    if (!m) return p;
    p.x = m->cx;
    p.y = m->cy;
    if (index >= m->count || m->count == 0) return p;   /* centre fallback */

    /* Evenly spaced, starting at 12 o'clock (-90 deg), going clockwise. */
    float step = 2.0f * (float)M_PI / (float)m->count;
    float ang = -((float)M_PI / 2.0f) + (float)index * step;
    p.x = (int16_t)lrintf((float)m->cx + (float)m->radius * cosf(ang));
    p.y = (int16_t)lrintf((float)m->cy + (float)m->radius * sinf(ang));
    return p;
}

int phx_cmenu_hit_test(const phx_cmenu_t *m, int16_t x, int16_t y,
                       int16_t hit_radius) {
    if (!m || m->count == 0 || hit_radius <= 0) return -1;
    int best = -1;
    long best_d2 = (long)hit_radius * (long)hit_radius;
    for (uint8_t i = 0; i < m->count; ++i) {
        phx_cmenu_point_t p = phx_cmenu_item_position(m, i);
        long dx = (long)x - p.x;
        long dy = (long)y - p.y;
        long d2 = dx * dx + dy * dy;
        if (d2 <= best_d2) {
            best_d2 = d2;
            best = (int)i;
        }
    }
    return best;
}

bool phx_cmenu_activate_index(const phx_cmenu_t *m, uint8_t index) {
    if (!m || index >= m->count) return false;
    const phx_cmenu_item_t *it = &m->items[index];
    if (!it->enabled || !it->on_select) return false;
    it->on_select(it->id, it->user);
    return true;
}

bool phx_cmenu_activate(const phx_cmenu_t *m) {
    if (!m) return false;
    return phx_cmenu_activate_index(m, m->focus);
}

const phx_cmenu_item_t *phx_cmenu_focused(const phx_cmenu_t *m) {
    if (!m || m->count == 0 || m->focus >= m->count) return NULL;
    return &m->items[m->focus];
}
