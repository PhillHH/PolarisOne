#pragma once

/*
 * Polaris One — intelligent adaptive power manager (clean-room).
 *
 * A battery-powered point-of-care reader must aggressively conserve
 * energy when idle but stay instantly responsive in use, and it must
 * never fall asleep in the middle of a measurement. This module is a
 * deterministic power-state machine with cascading idle timeouts:
 *
 *     ACTIVE --(dim_after)--> DISPLAY_DIM --(save_after)--> SAVING
 *            --(sleep_after)--> SLEEP --(deep_after | critical batt)--> DEEP_SLEEP
 *
 * Any user/host activity snaps the device back to ACTIVE. While a
 * measurement is in progress the device is pinned to ACTIVE. Charging
 * caps the escalation at SAVING (the panel stays usable on the dock).
 * Critical battery while on battery forces DEEP_SLEEP to protect the
 * cell.
 *
 * The pure state logic (phx_power_eval) takes plain inputs and returns
 * the mode, so it is fully host-testable. The hardware actions —
 * CPU-frequency scaling via esp_pm, display brightness, peripheral
 * power gating (Wi-Fi/BT/camera) — are delivered through an apply
 * callback the integrator installs, exactly like the LED engine's
 * backend. No ESP-IDF symbols are referenced from the portable core.
 *
 * Regulatory note: power management is non-diagnostic and does not
 * touch the measurement result, so it has no bearing on the IVDR
 * Class A classification (COORDINATION.md Ground Rule 7).
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_POWER_ACTIVE = 0,   /* full speed, display bright */
    PHX_POWER_DISPLAY_DIM,  /* display dimmed, CPU full */
    PHX_POWER_SAVING,       /* CPU throttled, radios may idle */
    PHX_POWER_SLEEP,        /* light sleep, wake on activity */
    PHX_POWER_DEEP_SLEEP,   /* deep sleep / power-off path */
} phx_power_mode_t;

/* Cascading idle timeouts, milliseconds of inactivity from the last
 * activity timestamp. Each must be >= the previous for a sane cascade;
 * phx_power_config_default() returns a valid set. */
typedef struct {
    uint32_t dim_after_ms;        /* ACTIVE -> DISPLAY_DIM */
    uint32_t save_after_ms;       /* -> SAVING */
    uint32_t sleep_after_ms;      /* -> SLEEP */
    uint32_t deep_sleep_after_ms; /* -> DEEP_SLEEP */
    uint8_t  low_battery_pct;     /* warn / restrict below this */
    uint8_t  critical_battery_pct;/* force DEEP_SLEEP below this (on battery) */
    bool     charging_caps_at_saving; /* if true, never sleep while charging */
} phx_power_config_t;

/* Inputs sampled each tick. */
typedef struct {
    uint32_t now_ms;
    uint32_t last_activity_ms;
    bool     measurement_active;  /* pin to ACTIVE while true */
    bool     charging;
    uint8_t  battery_pct;         /* 0..100 */
    bool     battery_valid;       /* if false, battery rules are skipped */
} phx_power_input_t;

/* Pure evaluator: given config + inputs, return the mode the device
 * should be in. No side effects — this is the unit-tested core. */
phx_power_mode_t phx_power_eval(const phx_power_config_t *cfg,
                                const phx_power_input_t  *in);

/* Apply callback: the integrator translates a mode into real hardware
 * actions (CPU freq, brightness, radio/camera power). Called only on a
 * mode change. */
typedef void (*phx_power_apply_fn)(phx_power_mode_t mode, void *user);

phx_power_config_t phx_power_config_default(void);

/* Stateful wrapper around phx_power_eval for runtime use. */
void phx_power_init(const phx_power_config_t *cfg,
                    phx_power_apply_fn apply, void *user);

/* Record activity (touch, button, host command) — resets the idle clock. */
void phx_power_notify_activity(uint32_t now_ms);

/* Mark a measurement as running / finished (pins ACTIVE while running). */
void phx_power_set_measurement_active(bool active);

/* Evaluate transitions with fresh battery/charge data. Returns the
 * (possibly unchanged) mode; fires the apply callback on a change. */
phx_power_mode_t phx_power_tick(uint32_t now_ms, bool charging,
                                uint8_t battery_pct, bool battery_valid);

phx_power_mode_t phx_power_current(void);
const char *phx_power_mode_str(phx_power_mode_t m);

#ifdef __cplusplus
}
#endif
