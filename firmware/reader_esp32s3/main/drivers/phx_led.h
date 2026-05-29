#pragma once

/*
 * Phoenix LED engine — clean-room implementation.
 *
 * Drives the addressable status ring and the measurement illumination
 * channels per docs/LED_EFFECT_SPEC.md. Effect families and indication
 * states match that spec exactly.
 *
 * Hardware-independent: the engine produces an RGBW pixel array; a
 * backend (WS2812 over RMT, APA102 over SPI, etc.) is plugged in via
 * the apply_pixels callback. Measurement-LED illumination is a separate
 * pulse-shaped channel sequence with deterministic timing.
 *
 * No proprietary LED-class code was ported into this file.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_LED_MAX_PIXELS 24

/* ---------- Indication states (priority-driven layer) ---------- */

typedef enum {
    PHX_LED_OFF = 0,
    PHX_LED_IDLE,
    PHX_LED_BUSY,
    PHX_LED_UPDATE_INSTALLING,
    PHX_LED_UPDATE_DONE,
    PHX_LED_CARTRIDGE_INSERT,
    PHX_LED_CARTRIDGE_REMOVE,
    PHX_LED_MEASURING,
    PHX_LED_ASSAY_COMPLETE,
    PHX_LED_LOW_BATTERY,
    PHX_LED_CHARGING,
    PHX_LED_ERROR,
    PHX_LED_FACTORY_TEST,
    PHX_LED_STATE_COUNT,
} phx_led_state_t;

/* Priority levels mirror LED_EFFECT_SPEC.md. */
typedef enum {
    PHX_LED_PRIO_DECORATIVE   = 10,
    PHX_LED_PRIO_IDLE         = 20,
    PHX_LED_PRIO_CARTRIDGE    = 40,
    PHX_LED_PRIO_FACTORY      = 60,
    PHX_LED_PRIO_MEASUREMENT  = 70,
    PHX_LED_PRIO_UPDATE       = 80,
    PHX_LED_PRIO_FAULT        = 100,
} phx_led_priority_t;

/* ---------- Effect taxonomy (low-level rendering) ---------- */

typedef enum {
    PHX_FX_OFF = 0,
    PHX_FX_SOLID,
    PHX_FX_BRIGHTNESS,
    PHX_FX_ROTATE,
    PHX_FX_MIRROR,
    PHX_FX_WAVE,
    PHX_FX_FADE,
    PHX_FX_TRANSITION,
    PHX_FX_SEAMLESS_TRANSITION,
} phx_led_effect_kind_t;

typedef enum {
    PHX_DIR_CW = 0,
    PHX_DIR_CCW = 1,
} phx_led_direction_t;

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t w;
} phx_rgbw_t;

typedef struct {
    phx_led_effect_kind_t kind;
    phx_rgbw_t            color_a;
    phx_rgbw_t            color_b;
    uint8_t               brightness;
    uint16_t              period_ms;
    uint16_t              duration_ms;   /* 0 = forever */
    phx_led_direction_t   direction;
    uint8_t               segment_width; /* lit pixels for rotate/mirror */
    bool                  repeat;
} phx_led_effect_t;

/* ---------- Engine API ---------- */

typedef void (*phx_led_apply_pixels_fn)(const phx_rgbw_t *pixels, uint16_t count, void *user);

typedef struct phx_led_engine phx_led_engine_t;

phx_led_engine_t *phx_led_engine_create(uint16_t pixel_count,
                                        phx_led_apply_pixels_fn apply_fn,
                                        void *apply_user);

void phx_led_engine_destroy(phx_led_engine_t *engine);

/* Replace the apply-fn after creation. Used to swap a dummy backend for
 * the real WS2812 RMT backend once the hardware GPIO is known. Passing
 * NULL fn falls back to no-op. */
void phx_led_engine_set_apply_fn(phx_led_engine_t *engine,
                                 phx_led_apply_pixels_fn apply_fn,
                                 void *apply_user);

/* Request an indication state at its inherent priority. Returns true if
 * the engine now displays this state (highest priority wins). */
bool phx_led_engine_set_state(phx_led_engine_t *engine, phx_led_state_t state);

/* Push a custom effect at an explicit priority. Returns a handle that
 * can be used to clear it; the engine displays the highest-priority
 * effect currently active. */
uint32_t phx_led_engine_push_effect(phx_led_engine_t *engine,
                                    const phx_led_effect_t *effect,
                                    phx_led_priority_t priority);

void phx_led_engine_clear(phx_led_engine_t *engine, uint32_t handle);

/* Advance time and render one frame to the backend. Call at ~50 Hz. */
void phx_led_engine_tick(phx_led_engine_t *engine, uint32_t now_ms);

/* Inspect the currently active effect (for telemetry/factory test). */
const phx_led_effect_t *phx_led_engine_active_effect(const phx_led_engine_t *engine);
phx_led_state_t        phx_led_engine_active_state(const phx_led_engine_t *engine);

/* ---------- DX365-compatible indication-name mapping ---------- *
 * The predecessor's host API drives the ring by an indication NAME (e.g.
 * "IDLE", "STATE_FAST_ROTATION", "STATE_DOUBLE_FLARE"). These helpers map the
 * wire name to the nearest engine state and back, so the reader can honour an
 * indication request without importing a proprietary enum. Pure, no hardware.
 * Names are the exact wire tokens (case-sensitive). */

/* Nearest engine state for a DX365 indication name, or PHX_LED_STATE_COUNT
 * when the name is unknown / NULL. */
phx_led_state_t phx_led_indication_to_state(const char *indication);

/* A DX365 indication name for an engine state (nearest match); never NULL. */
const char *phx_led_indication_name(phx_led_state_t state);

/* ---------- Measurement illumination channel ---------- */

typedef enum {
    PHX_MLED_WHITE = 0,
    PHX_MLED_RED,
    PHX_MLED_GREEN,
    PHX_MLED_BLUE,
    PHX_MLED_UV,
    PHX_MLED_CHANNEL_COUNT,
} phx_mled_channel_t;

typedef struct {
    phx_mled_channel_t channel;
    uint8_t            level;          /* 0..255 PWM duty */
    uint32_t           exposure_us;
    uint32_t           pre_settle_us;
    uint32_t           post_off_us;
} phx_mled_pulse_t;

/* Backend callback for measurement illumination — driven by the camera
 * trigger path, not the engine tick. The backend implements the
 * actual deterministic-timing pulse. */
typedef int (*phx_mled_pulse_fn)(const phx_mled_pulse_t *pulse, void *user);

void phx_mled_set_backend(phx_mled_pulse_fn fn, void *user);

int phx_mled_pulse(const phx_mled_pulse_t *pulse);

#ifdef __cplusplus
}
#endif
