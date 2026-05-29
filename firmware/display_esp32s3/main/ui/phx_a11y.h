#pragma once

/*
 * Polaris One — accessibility layer (clean-room, renderer/driver-agnostic).
 *
 * Inclusive POC operation: announce the focused element (for a future
 * screen-reader / text-to-speech path) and emit haptic cues for focus,
 * confirmation, warnings and errors. The predecessor shipped the same
 * idea but with two flaws we deliberately avoid:
 *   - it used `const_cast<char*>` on announcement text (undermines type
 *     safety); here the announce hook takes a plain `const char*`.
 *   - it kept module-global `static bool` state; here ALL state lives in
 *     a caller-owned phx_a11y_t, so multiple contexts and unit tests are
 *     clean.
 *
 * HARDWARE HONESTY: the haptic and announce backends are optional hooks.
 * They only produce a physical effect if the board actually has a haptic
 * motor (LRA/ERM driven over GPIO/PWM) and/or an audio path. With NULL
 * backends every call is a safe no-op, so this layer compiles and runs on
 * the current hardware and lights up automatically once those parts are
 * fitted. No esp_idf symbols are referenced from the portable core.
 *
 * Accessibility is non-diagnostic UX and does not affect the IVDR Class A
 * classification (Ground Rule 7).
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_HAPTIC_NONE = 0,
    PHX_HAPTIC_TICK,     /* light cue, e.g. focus moved */
    PHX_HAPTIC_CONFIRM,  /* positive action accepted */
    PHX_HAPTIC_WARN,     /* caution */
    PHX_HAPTIC_ERROR,    /* error / rejected */
} phx_haptic_pattern_t;

/* Backend hooks. The text pointer is valid only for the duration of the
 * call; a backend that needs to keep it must copy it. */
typedef void (*phx_a11y_haptic_fn)(phx_haptic_pattern_t pattern, void *user);
typedef void (*phx_a11y_announce_fn)(const char *text, void *user);

typedef struct {
    bool                 screen_reader_enabled;
    bool                 haptics_enabled;
    phx_a11y_haptic_fn   haptic;    /* may be NULL */
    phx_a11y_announce_fn announce;  /* may be NULL */
    void                *user;
} phx_a11y_t;

/* Initialise. Backends may be NULL (no-op). Both features start enabled
 * only if the matching backend is non-NULL. */
void phx_a11y_init(phx_a11y_t *a,
                   phx_a11y_haptic_fn haptic,
                   phx_a11y_announce_fn announce,
                   void *user);

void phx_a11y_set_screen_reader(phx_a11y_t *a, bool enabled);
void phx_a11y_set_haptics(phx_a11y_t *a, bool enabled);

/* Focus changed to an element labelled `label`: announce it (if the
 * screen reader is on) and emit a light tick (if haptics are on). */
void phx_a11y_on_focus(phx_a11y_t *a, const char *label);

/* Action outcomes: each emits its haptic pattern and optionally announces
 * `message` (may be NULL to skip the announcement). */
void phx_a11y_confirm(phx_a11y_t *a, const char *message);
void phx_a11y_warn(phx_a11y_t *a, const char *message);
void phx_a11y_error(phx_a11y_t *a, const char *message);

/* Direct, explicit cues. */
void phx_a11y_haptic(phx_a11y_t *a, phx_haptic_pattern_t pattern);
void phx_a11y_announce(phx_a11y_t *a, const char *text);

const char *phx_haptic_pattern_str(phx_haptic_pattern_t p);

#ifdef __cplusplus
}
#endif
