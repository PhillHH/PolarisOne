/*
 * Polaris One — accessibility layer (clean-room).
 * See phx_a11y.h for the contract and the hardware-honesty note.
 */

#include "phx_a11y.h"

#include <stddef.h>

void phx_a11y_init(phx_a11y_t *a,
                   phx_a11y_haptic_fn haptic,
                   phx_a11y_announce_fn announce,
                   void *user) {
    if (!a) return;
    a->haptic = haptic;
    a->announce = announce;
    a->user = user;
    /* A feature is only on if its backend exists. */
    a->haptics_enabled = (haptic != NULL);
    a->screen_reader_enabled = (announce != NULL);
}

void phx_a11y_set_screen_reader(phx_a11y_t *a, bool enabled) {
    if (!a) return;
    a->screen_reader_enabled = enabled && (a->announce != NULL);
}

void phx_a11y_set_haptics(phx_a11y_t *a, bool enabled) {
    if (!a) return;
    a->haptics_enabled = enabled && (a->haptic != NULL);
}

void phx_a11y_haptic(phx_a11y_t *a, phx_haptic_pattern_t pattern) {
    if (!a || !a->haptics_enabled || !a->haptic) return;
    a->haptic(pattern, a->user);
}

void phx_a11y_announce(phx_a11y_t *a, const char *text) {
    if (!a || !a->screen_reader_enabled || !a->announce || !text) return;
    a->announce(text, a->user);   /* const char* straight through — no const_cast */
}

void phx_a11y_on_focus(phx_a11y_t *a, const char *label) {
    if (!a) return;
    phx_a11y_announce(a, label);
    phx_a11y_haptic(a, PHX_HAPTIC_TICK);
}

void phx_a11y_confirm(phx_a11y_t *a, const char *message) {
    if (!a) return;
    phx_a11y_haptic(a, PHX_HAPTIC_CONFIRM);
    if (message) phx_a11y_announce(a, message);
}

void phx_a11y_warn(phx_a11y_t *a, const char *message) {
    if (!a) return;
    phx_a11y_haptic(a, PHX_HAPTIC_WARN);
    if (message) phx_a11y_announce(a, message);
}

void phx_a11y_error(phx_a11y_t *a, const char *message) {
    if (!a) return;
    phx_a11y_haptic(a, PHX_HAPTIC_ERROR);
    if (message) phx_a11y_announce(a, message);
}

const char *phx_haptic_pattern_str(phx_haptic_pattern_t p) {
    switch (p) {
        case PHX_HAPTIC_NONE:    return "none";
        case PHX_HAPTIC_TICK:    return "tick";
        case PHX_HAPTIC_CONFIRM: return "confirm";
        case PHX_HAPTIC_WARN:    return "warn";
        case PHX_HAPTIC_ERROR:   return "error";
        default:                 return "unknown";
    }
}
