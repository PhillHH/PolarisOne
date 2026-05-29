#include "phx_thermal_chamber.h"

#include <math.h>
#include <string.h>

static bool finite_temp(float v) {
    return isfinite(v) && v > -40.0f && v < 125.0f;
}

static uint8_t clamp_duty(float duty, uint8_t max_duty) {
    if (!isfinite(duty) || duty <= 0.0f) return 0u;
    if (duty >= (float)max_duty) return max_duty;
    return (uint8_t)(duty + 0.5f);
}

phx_thermal_config_t phx_thermal_config_default(void) {
    phx_thermal_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.target_c = 40.0f;
    cfg.ready_tolerance_c = 0.5f;
    cfg.chamber_max_c = 42.0f;
    cfg.safety_max_c = 38.0f;
    cfg.proportional_gain = 28.0f;
    cfg.max_duty_pct = 85u;
    cfg.stable_required_ms = 30000u;
    cfg.preheat_timeout_ms = 180000u;
    return cfg;
}

static phx_thermal_config_t sanitize_cfg(const phx_thermal_config_t *in) {
    phx_thermal_config_t cfg = in ? *in : phx_thermal_config_default();
    if (!isfinite(cfg.target_c) || cfg.target_c < 25.0f || cfg.target_c > 41.0f) {
        cfg.target_c = 40.0f;
    }
    if (!isfinite(cfg.ready_tolerance_c) || cfg.ready_tolerance_c < 0.1f) {
        cfg.ready_tolerance_c = 0.5f;
    }
    if (!isfinite(cfg.chamber_max_c) || cfg.chamber_max_c <= cfg.target_c) {
        cfg.chamber_max_c = cfg.target_c + 2.0f;
    }
    if (!isfinite(cfg.safety_max_c) || cfg.safety_max_c < 35.0f) {
        cfg.safety_max_c = 38.0f;
    }
    if (!isfinite(cfg.proportional_gain) || cfg.proportional_gain <= 0.0f) {
        cfg.proportional_gain = 28.0f;
    }
    if (cfg.max_duty_pct > 100u) cfg.max_duty_pct = 100u;
    if (cfg.max_duty_pct == 0u) cfg.max_duty_pct = 85u;
    if (cfg.stable_required_ms == 0u) cfg.stable_required_ms = 30000u;
    if (cfg.preheat_timeout_ms == 0u) cfg.preheat_timeout_ms = 180000u;
    return cfg;
}

void phx_thermal_init(phx_thermal_controller_t *ctl,
                      const phx_thermal_config_t *cfg) {
    if (!ctl) return;
    memset(ctl, 0, sizeof(*ctl));
    ctl->cfg = sanitize_cfg(cfg);
    ctl->out.state = PHX_THERMAL_DISABLED;
    ctl->out.fault = PHX_THERMAL_FAULT_NONE;
}

static phx_thermal_output_t fault_output(phx_thermal_controller_t *ctl,
                                         phx_thermal_fault_t fault) {
    phx_thermal_output_t out;
    memset(&out, 0, sizeof(out));
    out.state = PHX_THERMAL_FAULT;
    out.fault = fault;
    if (ctl) {
        ctl->out = out;
        ctl->stable_started = false;
    }
    return out;
}

static bool elapsed(uint32_t now, uint32_t start, uint32_t duration) {
    return (uint32_t)(now - start) >= duration;
}

phx_thermal_output_t phx_thermal_update(phx_thermal_controller_t *ctl,
                                        const phx_thermal_input_t *in) {
    if (!ctl || !in) return fault_output(ctl, PHX_THERMAL_FAULT_CHAMBER_SENSOR);
    ctl->cfg = sanitize_cfg(&ctl->cfg);

    if (ctl->out.state == PHX_THERMAL_FAULT) {
        ctl->out.duty_pct = 0u;
        ctl->out.heater_allowed = false;
        ctl->out.ready = false;
        return ctl->out;
    }

    if (!in->enabled) {
        memset(&ctl->out, 0, sizeof(ctl->out));
        ctl->out.state = PHX_THERMAL_DISABLED;
        ctl->preheat_started = false;
        ctl->stable_started = false;
        return ctl->out;
    }

    if (!in->chamber_sensor_valid || !finite_temp(in->chamber_temp_c)) {
        return fault_output(ctl, PHX_THERMAL_FAULT_CHAMBER_SENSOR);
    }
    if (!in->safety_sensor_valid || !finite_temp(in->safety_temp_c)) {
        return fault_output(ctl, PHX_THERMAL_FAULT_SAFETY_SENSOR);
    }
    if (in->chamber_temp_c >= ctl->cfg.chamber_max_c) {
        return fault_output(ctl, PHX_THERMAL_FAULT_CHAMBER_OVERTEMP);
    }
    if (in->safety_temp_c >= ctl->cfg.safety_max_c) {
        return fault_output(ctl, PHX_THERMAL_FAULT_SAFETY_OVERTEMP);
    }

    if (!ctl->preheat_started) {
        ctl->preheat_started = true;
        ctl->preheat_started_ms = in->now_ms;
    }

    float error = ctl->cfg.target_c - in->chamber_temp_c;
    bool in_window = fabsf(error) <= ctl->cfg.ready_tolerance_c;

    if (in_window) {
        if (!ctl->stable_started) {
            ctl->stable_started = true;
            ctl->stable_started_ms = in->now_ms;
        }
    } else {
        ctl->stable_started = false;
    }

    if (!in_window &&
        elapsed(in->now_ms, ctl->preheat_started_ms, ctl->cfg.preheat_timeout_ms)) {
        return fault_output(ctl, PHX_THERMAL_FAULT_PREHEAT_TIMEOUT);
    }

    memset(&ctl->out, 0, sizeof(ctl->out));
    ctl->out.fault = PHX_THERMAL_FAULT_NONE;
    ctl->out.heater_allowed = true;
    ctl->out.duty_pct = clamp_duty(error * ctl->cfg.proportional_gain,
                                   ctl->cfg.max_duty_pct);

    if (!in_window) {
        ctl->out.state = PHX_THERMAL_PREHEAT;
    } else if (!elapsed(in->now_ms, ctl->stable_started_ms,
                        ctl->cfg.stable_required_ms)) {
        ctl->out.state = PHX_THERMAL_STABILIZING;
    } else {
        ctl->out.ready = true;
        ctl->out.state = in->measurement_active ? PHX_THERMAL_HOLDING
                                                : PHX_THERMAL_READY;
    }
    return ctl->out;
}

void phx_thermal_clear_fault(phx_thermal_controller_t *ctl) {
    if (!ctl || ctl->out.state != PHX_THERMAL_FAULT) return;
    phx_thermal_config_t cfg = ctl->cfg;
    phx_thermal_init(ctl, &cfg);
}

const char *phx_thermal_state_str(phx_thermal_state_t state) {
    switch (state) {
        case PHX_THERMAL_DISABLED:    return "disabled";
        case PHX_THERMAL_PREHEAT:     return "preheat";
        case PHX_THERMAL_STABILIZING: return "stabilizing";
        case PHX_THERMAL_READY:       return "ready";
        case PHX_THERMAL_HOLDING:     return "holding";
        case PHX_THERMAL_FAULT:       return "fault";
        default:                      return "unknown";
    }
}

const char *phx_thermal_fault_str(phx_thermal_fault_t fault) {
    switch (fault) {
        case PHX_THERMAL_FAULT_NONE:             return "none";
        case PHX_THERMAL_FAULT_CHAMBER_SENSOR:   return "chamber_sensor";
        case PHX_THERMAL_FAULT_SAFETY_SENSOR:    return "safety_sensor";
        case PHX_THERMAL_FAULT_CHAMBER_OVERTEMP: return "chamber_overtemp";
        case PHX_THERMAL_FAULT_SAFETY_OVERTEMP:  return "safety_overtemp";
        case PHX_THERMAL_FAULT_PREHEAT_TIMEOUT:  return "preheat_timeout";
        default:                                 return "unknown";
    }
}
