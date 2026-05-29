/*
 * Phoenix LED engine — clean-room implementation.
 *
 * See phx_led.h for the public contract. Renderers for the effect kinds
 * are simple per-frame computations; the engine tracks the highest
 * priority active effect and pushes one frame per tick.
 */

#include "phx_led.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PHX_LED_MAX_LAYERS 8

typedef struct {
    bool                 active;
    uint32_t             handle;
    phx_led_priority_t   priority;
    phx_led_effect_t     effect;
    uint32_t             started_at_ms;
} phx_led_layer_t;

struct phx_led_engine {
    uint16_t                  pixel_count;
    phx_led_apply_pixels_fn   apply_fn;
    void                     *apply_user;
    phx_rgbw_t                pixels[PHX_LED_MAX_PIXELS];
    phx_led_layer_t           layers[PHX_LED_MAX_LAYERS];
    uint32_t                  next_handle;
    phx_led_state_t           active_state;
    int                       active_layer_idx;
};

static phx_mled_pulse_fn s_mled_pulse_fn;
static void             *s_mled_pulse_user;

static phx_rgbw_t make_color(uint8_t r, uint8_t g, uint8_t b, uint8_t w) {
    phx_rgbw_t c = { r, g, b, w };
    return c;
}

static void zero_pixels(phx_rgbw_t *pixels, uint16_t count) {
    for (uint16_t i = 0; i < count; ++i) {
        pixels[i] = make_color(0, 0, 0, 0);
    }
}

static uint8_t scale_u8(uint8_t v, uint8_t b) {
    return (uint8_t)(((uint16_t)v * (uint16_t)b) / 255u);
}

static phx_rgbw_t scale_color(phx_rgbw_t c, uint8_t brightness) {
    c.r = scale_u8(c.r, brightness);
    c.g = scale_u8(c.g, brightness);
    c.b = scale_u8(c.b, brightness);
    c.w = scale_u8(c.w, brightness);
    return c;
}

static uint8_t lerp_u8(uint8_t a, uint8_t b, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return (uint8_t)((float)a + ((float)b - (float)a) * t + 0.5f);
}

static phx_rgbw_t lerp_color(phx_rgbw_t a, phx_rgbw_t b, float t) {
    phx_rgbw_t out = {
        lerp_u8(a.r, b.r, t),
        lerp_u8(a.g, b.g, t),
        lerp_u8(a.b, b.b, t),
        lerp_u8(a.w, b.w, t),
    };
    return out;
}

/* ---------- Default effect per indication state ---------- */

static phx_led_effect_t default_effect_for_state(phx_led_state_t state) {
    phx_led_effect_t e = {0};
    e.brightness = 128;
    e.period_ms = 1000;
    e.repeat = true;
    e.segment_width = 3;
    e.direction = PHX_DIR_CW;

    switch (state) {
        case PHX_LED_OFF:
            e.kind = PHX_FX_OFF;
            break;
        case PHX_LED_IDLE:
            e.kind = PHX_FX_BRIGHTNESS;
            e.color_a = make_color(0, 60, 120, 0);
            e.brightness = 60;
            e.period_ms = 4000;
            break;
        case PHX_LED_BUSY:
            e.kind = PHX_FX_ROTATE;
            e.color_a = make_color(0, 120, 255, 0);
            e.period_ms = 1200;
            break;
        case PHX_LED_UPDATE_INSTALLING:
            e.kind = PHX_FX_ROTATE;
            e.color_a = make_color(200, 80, 0, 0);
            e.period_ms = 600;
            e.segment_width = 4;
            break;
        case PHX_LED_UPDATE_DONE:
            e.kind = PHX_FX_FADE;
            e.color_a = make_color(0, 200, 0, 0);
            e.color_b = make_color(0, 60, 0, 0);
            e.period_ms = 800;
            break;
        case PHX_LED_CARTRIDGE_INSERT:
            e.kind = PHX_FX_FADE;
            e.color_a = make_color(255, 200, 0, 0);
            e.color_b = make_color(60, 40, 0, 0);
            e.period_ms = 1400;
            break;
        case PHX_LED_CARTRIDGE_REMOVE:
            e.kind = PHX_FX_BRIGHTNESS;
            e.color_a = make_color(255, 80, 0, 0);
            e.brightness = 200;
            e.period_ms = 700;
            break;
        case PHX_LED_MEASURING:
            e.kind = PHX_FX_ROTATE;
            e.color_a = make_color(0, 255, 80, 0);
            e.period_ms = 900;
            break;
        case PHX_LED_ASSAY_COMPLETE:
            e.kind = PHX_FX_SOLID;
            e.color_a = make_color(0, 200, 0, 0);
            e.brightness = 180;
            e.duration_ms = 3000;
            e.repeat = false;
            break;
        case PHX_LED_LOW_BATTERY:
            e.kind = PHX_FX_FADE;
            e.color_a = make_color(255, 0, 0, 0);
            e.color_b = make_color(60, 0, 0, 0);
            e.period_ms = 1500;
            break;
        case PHX_LED_CHARGING:
            e.kind = PHX_FX_BRIGHTNESS;
            e.color_a = make_color(0, 200, 60, 0);
            e.brightness = 80;
            e.period_ms = 3000;
            break;
        case PHX_LED_ERROR:
            e.kind = PHX_FX_FADE;
            e.color_a = make_color(255, 0, 0, 0);
            e.color_b = make_color(20, 0, 0, 0);
            e.period_ms = 500;
            break;
        case PHX_LED_FACTORY_TEST:
            e.kind = PHX_FX_SOLID;
            e.color_a = make_color(255, 255, 255, 255);
            e.brightness = 255;
            break;
        default:
            e.kind = PHX_FX_OFF;
            break;
    }
    return e;
}

static phx_led_priority_t priority_for_state(phx_led_state_t state) {
    switch (state) {
        case PHX_LED_ERROR:
        case PHX_LED_LOW_BATTERY:
            return PHX_LED_PRIO_FAULT;
        case PHX_LED_UPDATE_INSTALLING:
        case PHX_LED_UPDATE_DONE:
            return PHX_LED_PRIO_UPDATE;
        case PHX_LED_MEASURING:
            return PHX_LED_PRIO_MEASUREMENT;
        case PHX_LED_FACTORY_TEST:
            return PHX_LED_PRIO_FACTORY;
        case PHX_LED_CARTRIDGE_INSERT:
        case PHX_LED_CARTRIDGE_REMOVE:
        case PHX_LED_ASSAY_COMPLETE:
            return PHX_LED_PRIO_CARTRIDGE;
        case PHX_LED_IDLE:
        case PHX_LED_BUSY:
        case PHX_LED_CHARGING:
            return PHX_LED_PRIO_IDLE;
        case PHX_LED_OFF:
        default:
            return PHX_LED_PRIO_DECORATIVE;
    }
}

/* ---------- Renderers ---------- */

static void render_solid(const phx_led_effect_t *e, phx_rgbw_t *pixels, uint16_t count) {
    phx_rgbw_t c = scale_color(e->color_a, e->brightness);
    for (uint16_t i = 0; i < count; ++i) pixels[i] = c;
}

static void render_brightness(const phx_led_effect_t *e, uint32_t elapsed_ms,
                              phx_rgbw_t *pixels, uint16_t count) {
    if (e->period_ms == 0) {
        render_solid(e, pixels, count);
        return;
    }
    float phase = (float)(elapsed_ms % e->period_ms) / (float)e->period_ms;
    /* Cosine envelope: bright at phase=0, dim at phase=0.5 */
    float env = 0.5f + 0.5f * cosf(2.0f * 3.14159265f * phase);
    uint8_t bright = (uint8_t)((float)e->brightness * env + 0.5f);
    phx_rgbw_t c = scale_color(e->color_a, bright);
    for (uint16_t i = 0; i < count; ++i) pixels[i] = c;
}

static void render_rotate(const phx_led_effect_t *e, uint32_t elapsed_ms,
                          phx_rgbw_t *pixels, uint16_t count) {
    zero_pixels(pixels, count);
    if (e->period_ms == 0 || count == 0) return;
    float phase = (float)(elapsed_ms % e->period_ms) / (float)e->period_ms;
    float center_f = phase * (float)count;
    int center = (int)center_f;
    if (e->direction == PHX_DIR_CCW) center = (int)count - 1 - center;
    uint8_t seg = e->segment_width ? e->segment_width : 1;
    for (uint8_t k = 0; k < seg; ++k) {
        int idx = (center + k) % (int)count;
        if (idx < 0) idx += (int)count;
        /* Trail falloff: head full, tail dim. */
        uint8_t scale = (uint8_t)(255u - ((uint16_t)k * 200u) / (uint16_t)seg);
        phx_rgbw_t c = scale_color(e->color_a, scale_u8(e->brightness, scale));
        pixels[idx] = c;
    }
}

static void render_fade(const phx_led_effect_t *e, uint32_t elapsed_ms,
                        phx_rgbw_t *pixels, uint16_t count) {
    if (e->period_ms == 0) {
        render_solid(e, pixels, count);
        return;
    }
    float phase = (float)(elapsed_ms % e->period_ms) / (float)e->period_ms;
    float t = 0.5f - 0.5f * cosf(2.0f * 3.14159265f * phase);
    phx_rgbw_t mixed = lerp_color(e->color_a, e->color_b, t);
    phx_rgbw_t c = scale_color(mixed, e->brightness);
    for (uint16_t i = 0; i < count; ++i) pixels[i] = c;
}

static void render_mirror(const phx_led_effect_t *e, uint32_t elapsed_ms,
                          phx_rgbw_t *pixels, uint16_t count) {
    /* Two rotating segments 180° apart. */
    zero_pixels(pixels, count);
    if (e->period_ms == 0 || count == 0) return;
    float phase = (float)(elapsed_ms % e->period_ms) / (float)e->period_ms;
    int center = (int)(phase * (float)count);
    uint8_t seg = e->segment_width ? e->segment_width : 1;
    for (uint8_t k = 0; k < seg; ++k) {
        int i1 = (center + k) % (int)count;
        int i2 = (center + (int)count / 2 + k) % (int)count;
        phx_rgbw_t c = scale_color(e->color_a, e->brightness);
        pixels[i1] = c;
        pixels[i2] = c;
    }
}

static void render_wave(const phx_led_effect_t *e, uint32_t elapsed_ms,
                        phx_rgbw_t *pixels, uint16_t count) {
    if (e->period_ms == 0 || count == 0) {
        render_solid(e, pixels, count);
        return;
    }
    float phase = (float)(elapsed_ms % e->period_ms) / (float)e->period_ms;
    for (uint16_t i = 0; i < count; ++i) {
        float local = (float)i / (float)count;
        float val = 0.5f + 0.5f * cosf(2.0f * 3.14159265f * (local - phase));
        uint8_t b = (uint8_t)((float)e->brightness * val + 0.5f);
        pixels[i] = scale_color(e->color_a, b);
    }
}

static void render_effect(const phx_led_effect_t *e, uint32_t elapsed_ms,
                          phx_rgbw_t *pixels, uint16_t count) {
    switch (e->kind) {
        case PHX_FX_OFF:                zero_pixels(pixels, count); break;
        case PHX_FX_SOLID:              render_solid(e, pixels, count); break;
        case PHX_FX_BRIGHTNESS:         render_brightness(e, elapsed_ms, pixels, count); break;
        case PHX_FX_ROTATE:             render_rotate(e, elapsed_ms, pixels, count); break;
        case PHX_FX_MIRROR:             render_mirror(e, elapsed_ms, pixels, count); break;
        case PHX_FX_WAVE:               render_wave(e, elapsed_ms, pixels, count); break;
        case PHX_FX_FADE:               render_fade(e, elapsed_ms, pixels, count); break;
        case PHX_FX_TRANSITION:         /* short cross-fade between A and B */
        case PHX_FX_SEAMLESS_TRANSITION:
            render_fade(e, elapsed_ms, pixels, count);
            break;
        default:
            zero_pixels(pixels, count);
            break;
    }
}

/* ---------- Engine ---------- */

phx_led_engine_t *phx_led_engine_create(uint16_t pixel_count,
                                        phx_led_apply_pixels_fn apply_fn,
                                        void *apply_user) {
    if (pixel_count == 0 || pixel_count > PHX_LED_MAX_PIXELS) return NULL;
    phx_led_engine_t *eng = (phx_led_engine_t *)calloc(1, sizeof(*eng));
    if (!eng) return NULL;
    eng->pixel_count = pixel_count;
    eng->apply_fn = apply_fn;
    eng->apply_user = apply_user;
    eng->next_handle = 1;
    eng->active_state = PHX_LED_OFF;
    eng->active_layer_idx = -1;
    return eng;
}

void phx_led_engine_destroy(phx_led_engine_t *engine) {
    free(engine);
}

void phx_led_engine_set_apply_fn(phx_led_engine_t *engine,
                                 phx_led_apply_pixels_fn apply_fn,
                                 void *apply_user) {
    if (!engine) return;
    engine->apply_fn = apply_fn;
    engine->apply_user = apply_user;
}

static int find_free_layer(phx_led_engine_t *eng) {
    for (int i = 0; i < PHX_LED_MAX_LAYERS; ++i) {
        if (!eng->layers[i].active) return i;
    }
    /* Bump lowest priority. */
    int lowest = 0;
    for (int i = 1; i < PHX_LED_MAX_LAYERS; ++i) {
        if (eng->layers[i].priority < eng->layers[lowest].priority) lowest = i;
    }
    eng->layers[lowest].active = false;
    return lowest;
}

static int find_top_layer(const phx_led_engine_t *eng) {
    int top = -1;
    phx_led_priority_t best = 0;
    for (int i = 0; i < PHX_LED_MAX_LAYERS; ++i) {
        if (!eng->layers[i].active) continue;
        if (top < 0 || eng->layers[i].priority > best) {
            top = i;
            best = eng->layers[i].priority;
        }
    }
    return top;
}

bool phx_led_engine_set_state(phx_led_engine_t *engine, phx_led_state_t state) {
    if (!engine) return false;
    /* States are sticky: clear previously-pushed state layers for this engine. */
    for (int i = 0; i < PHX_LED_MAX_LAYERS; ++i) {
        if (engine->layers[i].active && engine->layers[i].handle == 0xFFFFFFFFu) {
            engine->layers[i].active = false;
        }
    }
    phx_led_effect_t fx = default_effect_for_state(state);
    int idx = find_free_layer(engine);
    engine->layers[idx].active = true;
    engine->layers[idx].handle = 0xFFFFFFFFu; /* state-owned layer marker */
    engine->layers[idx].priority = priority_for_state(state);
    engine->layers[idx].effect = fx;
    engine->layers[idx].started_at_ms = 0; /* set on first tick */
    engine->active_state = state;
    return find_top_layer(engine) == idx;
}

uint32_t phx_led_engine_push_effect(phx_led_engine_t *engine,
                                    const phx_led_effect_t *effect,
                                    phx_led_priority_t priority) {
    if (!engine || !effect) return 0;
    int idx = find_free_layer(engine);
    engine->layers[idx].active = true;
    engine->layers[idx].handle = engine->next_handle++;
    engine->layers[idx].priority = priority;
    engine->layers[idx].effect = *effect;
    engine->layers[idx].started_at_ms = 0;
    return engine->layers[idx].handle;
}

void phx_led_engine_clear(phx_led_engine_t *engine, uint32_t handle) {
    if (!engine || handle == 0) return;
    for (int i = 0; i < PHX_LED_MAX_LAYERS; ++i) {
        if (engine->layers[i].active && engine->layers[i].handle == handle) {
            engine->layers[i].active = false;
            return;
        }
    }
}

void phx_led_engine_tick(phx_led_engine_t *engine, uint32_t now_ms) {
    if (!engine) return;

    /* Expire one-shot layers whose duration has passed. */
    for (int i = 0; i < PHX_LED_MAX_LAYERS; ++i) {
        phx_led_layer_t *l = &engine->layers[i];
        if (!l->active) continue;
        if (l->started_at_ms == 0) l->started_at_ms = now_ms;
        if (l->effect.duration_ms > 0 && !l->effect.repeat) {
            if ((now_ms - l->started_at_ms) >= l->effect.duration_ms) {
                l->active = false;
            }
        }
    }

    int top = find_top_layer(engine);
    engine->active_layer_idx = top;
    if (top < 0) {
        zero_pixels(engine->pixels, engine->pixel_count);
    } else {
        const phx_led_layer_t *l = &engine->layers[top];
        uint32_t elapsed = now_ms - l->started_at_ms;
        render_effect(&l->effect, elapsed, engine->pixels, engine->pixel_count);
    }

    if (engine->apply_fn) {
        engine->apply_fn(engine->pixels, engine->pixel_count, engine->apply_user);
    }
}

const phx_led_effect_t *phx_led_engine_active_effect(const phx_led_engine_t *engine) {
    if (!engine || engine->active_layer_idx < 0) return NULL;
    return &engine->layers[engine->active_layer_idx].effect;
}

phx_led_state_t phx_led_engine_active_state(const phx_led_engine_t *engine) {
    return engine ? engine->active_state : PHX_LED_OFF;
}

/* ---------- DX365-compatible indication-name mapping ---------- *
 * Maps the predecessor's indication wire names onto our engine states.
 * Rationale:
 *   IDLE                -> PHX_LED_IDLE   (resting ring)
 *   STATE_FAST_ROTATION -> PHX_LED_BUSY   (fast rotating spinner = working)
 *   STATE_DOUBLE_FLARE  -> PHX_LED_ASSAY_COMPLETE (double pulse = attention/done)
 * Unknown / NULL -> PHX_LED_STATE_COUNT (sentinel). */
phx_led_state_t phx_led_indication_to_state(const char *indication) {
    if (!indication) return PHX_LED_STATE_COUNT;
    if (strcmp(indication, "IDLE") == 0)                return PHX_LED_IDLE;
    if (strcmp(indication, "STATE_FAST_ROTATION") == 0) return PHX_LED_BUSY;
    if (strcmp(indication, "STATE_DOUBLE_FLARE") == 0)  return PHX_LED_ASSAY_COMPLETE;
    if (strcmp(indication, "OFF") == 0)                 return PHX_LED_OFF;
    return PHX_LED_STATE_COUNT;
}

const char *phx_led_indication_name(phx_led_state_t state) {
    switch (state) {
        case PHX_LED_OFF:
            return "OFF";
        /* working / progress states map to the fast-rotation spinner */
        case PHX_LED_BUSY:
        case PHX_LED_MEASURING:
        case PHX_LED_UPDATE_INSTALLING:
            return "STATE_FAST_ROTATION";
        /* discrete notifications map to the double-flare pulse */
        case PHX_LED_ASSAY_COMPLETE:
        case PHX_LED_CARTRIDGE_INSERT:
        case PHX_LED_CARTRIDGE_REMOVE:
        case PHX_LED_UPDATE_DONE:
        case PHX_LED_ERROR:
            return "STATE_DOUBLE_FLARE";
        default:
            return "IDLE";
    }
}

/* ---------- Measurement illumination channel ---------- */

void phx_mled_set_backend(phx_mled_pulse_fn fn, void *user) {
    s_mled_pulse_fn = fn;
    s_mled_pulse_user = user;
}

int phx_mled_pulse(const phx_mled_pulse_t *pulse) {
    if (!pulse) return -1;
    if (!s_mled_pulse_fn) return -2;
    return s_mled_pulse_fn(pulse, s_mled_pulse_user);
}
