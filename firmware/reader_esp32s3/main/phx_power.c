/*
 * Polaris One — adaptive power manager (clean-room).
 * See phx_power.h for the contract and regulatory note.
 */

#include "phx_power.h"

phx_power_config_t phx_power_config_default(void) {
    phx_power_config_t c = {
        .dim_after_ms          = 30u * 1000u,        /* 30 s */
        .save_after_ms         = 90u * 1000u,        /* 1.5 min */
        .sleep_after_ms        = 5u * 60u * 1000u,   /* 5 min */
        .deep_sleep_after_ms   = 30u * 60u * 1000u,  /* 30 min */
        .low_battery_pct       = 15,
        .critical_battery_pct  = 5,
        .charging_caps_at_saving = true,
    };
    return c;
}

phx_power_mode_t phx_power_eval(const phx_power_config_t *cfg,
                                const phx_power_input_t  *in) {
    if (!cfg || !in) return PHX_POWER_ACTIVE;

    /* Critical battery on battery power overrides everything. */
    if (in->battery_valid && !in->charging &&
        in->battery_pct <= cfg->critical_battery_pct) {
        return PHX_POWER_DEEP_SLEEP;
    }

    /* A running measurement pins the device awake. */
    if (in->measurement_active) {
        return PHX_POWER_ACTIVE;
    }

    /* Idle time since the last activity (guard against clock going
     * backwards, e.g. an RTC step). */
    uint32_t idle = (in->now_ms >= in->last_activity_ms)
                    ? (in->now_ms - in->last_activity_ms)
                    : 0u;

    phx_power_mode_t mode;
    if (idle < cfg->dim_after_ms) {
        mode = PHX_POWER_ACTIVE;
    } else if (idle < cfg->save_after_ms) {
        mode = PHX_POWER_DISPLAY_DIM;
    } else if (idle < cfg->sleep_after_ms) {
        mode = PHX_POWER_SAVING;
    } else if (idle < cfg->deep_sleep_after_ms) {
        mode = PHX_POWER_SLEEP;
    } else {
        mode = PHX_POWER_DEEP_SLEEP;
    }

    /* While charging we keep the device usable on the dock: never escalate
     * past SAVING. */
    if (in->charging && cfg->charging_caps_at_saving &&
        mode > PHX_POWER_SAVING) {
        mode = PHX_POWER_SAVING;
    }
    return mode;
}

/* ---------- stateful runtime wrapper ---------- */

static phx_power_config_t s_cfg;
static phx_power_apply_fn s_apply;
static void              *s_apply_user;
static phx_power_mode_t   s_mode = PHX_POWER_ACTIVE;
static uint32_t           s_last_activity_ms;
static bool               s_measurement_active;
static bool               s_inited;

void phx_power_init(const phx_power_config_t *cfg,
                    phx_power_apply_fn apply, void *user) {
    s_cfg = cfg ? *cfg : phx_power_config_default();
    s_apply = apply;
    s_apply_user = user;
    s_mode = PHX_POWER_ACTIVE;
    s_last_activity_ms = 0;
    s_measurement_active = false;
    s_inited = true;
}

void phx_power_notify_activity(uint32_t now_ms) {
    s_last_activity_ms = now_ms;
}

void phx_power_set_measurement_active(bool active) {
    s_measurement_active = active;
}

phx_power_mode_t phx_power_tick(uint32_t now_ms, bool charging,
                                uint8_t battery_pct, bool battery_valid) {
    if (!s_inited) {
        s_cfg = phx_power_config_default();
        s_inited = true;
    }
    phx_power_input_t in = {
        .now_ms              = now_ms,
        .last_activity_ms    = s_last_activity_ms,
        .measurement_active  = s_measurement_active,
        .charging            = charging,
        .battery_pct         = battery_pct,
        .battery_valid       = battery_valid,
    };
    phx_power_mode_t next = phx_power_eval(&s_cfg, &in);
    if (next != s_mode) {
        s_mode = next;
        if (s_apply) s_apply(next, s_apply_user);
    }
    return s_mode;
}

phx_power_mode_t phx_power_current(void) { return s_mode; }

const char *phx_power_mode_str(phx_power_mode_t m) {
    switch (m) {
        case PHX_POWER_ACTIVE:      return "active";
        case PHX_POWER_DISPLAY_DIM: return "display_dim";
        case PHX_POWER_SAVING:      return "saving";
        case PHX_POWER_SLEEP:       return "sleep";
        case PHX_POWER_DEEP_SLEEP:  return "deep_sleep";
        default:                    return "unknown";
    }
}
