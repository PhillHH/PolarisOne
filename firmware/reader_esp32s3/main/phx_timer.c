/*
 * Polaris One — incubation timer (clean-room).
 * See phx_timer.h for the contract and regulatory note.
 */

#include "phx_timer.h"

void phx_timer_init(phx_timer_t *t, bool enabled) {
    if (!t) return;
    t->enabled = enabled;
    t->duration_ms = 0;
    t->start_ms = 0;
    t->state = enabled ? PHX_TIMER_IDLE : PHX_TIMER_DISABLED;
    t->fired_latched = false;
}

void phx_timer_set_enabled(phx_timer_t *t, bool enabled) {
    if (!t) return;
    t->enabled = enabled;
    if (!enabled) {
        t->state = PHX_TIMER_DISABLED;
        t->fired_latched = false;
    } else if (t->state == PHX_TIMER_DISABLED) {
        t->state = PHX_TIMER_IDLE;
    }
}

void phx_timer_configure(phx_timer_t *t, uint32_t incubation_seconds) {
    if (!t) return;
    t->duration_ms = incubation_seconds * 1000u;
}

bool phx_timer_start(phx_timer_t *t, uint32_t now_ms) {
    if (!t || !t->enabled || t->duration_ms == 0) return false;
    t->start_ms = now_ms;
    t->state = PHX_TIMER_RUNNING;
    t->fired_latched = false;
    return true;
}

void phx_timer_stop(phx_timer_t *t) {
    if (!t) return;
    t->fired_latched = false;
    t->state = t->enabled ? PHX_TIMER_IDLE : PHX_TIMER_DISABLED;
}

bool phx_timer_tick(phx_timer_t *t, uint32_t now_ms) {
    if (!t || t->state != PHX_TIMER_RUNNING) return false;
    /* Guard a backwards clock step (e.g. RTC adjust). */
    uint32_t elapsed = (now_ms >= t->start_ms) ? (now_ms - t->start_ms) : 0u;
    if (elapsed >= t->duration_ms) {
        t->state = PHX_TIMER_FIRED;
        t->fired_latched = true;
        return true;   /* fired exactly once on this crossing */
    }
    return false;
}

uint32_t phx_timer_remaining_ms(const phx_timer_t *t, uint32_t now_ms) {
    if (!t || t->state != PHX_TIMER_RUNNING) return 0u;
    uint32_t elapsed = (now_ms >= t->start_ms) ? (now_ms - t->start_ms) : 0u;
    return (elapsed >= t->duration_ms) ? 0u : (t->duration_ms - elapsed);
}

uint32_t phx_timer_elapsed_ms(const phx_timer_t *t, uint32_t now_ms) {
    if (!t || (t->state != PHX_TIMER_RUNNING && t->state != PHX_TIMER_FIRED)) return 0u;
    return (now_ms >= t->start_ms) ? (now_ms - t->start_ms) : 0u;
}

phx_timer_state_t phx_timer_state(const phx_timer_t *t) {
    return t ? t->state : PHX_TIMER_DISABLED;
}

bool phx_timer_ack_fired(phx_timer_t *t) {
    if (!t || !t->fired_latched) return false;
    t->fired_latched = false;
    return true;
}

const char *phx_timer_state_str(phx_timer_state_t s) {
    switch (s) {
        case PHX_TIMER_DISABLED: return "disabled";
        case PHX_TIMER_IDLE:     return "idle";
        case PHX_TIMER_RUNNING:  return "running";
        case PHX_TIMER_FIRED:    return "fired";
        default:                 return "unknown";
    }
}
