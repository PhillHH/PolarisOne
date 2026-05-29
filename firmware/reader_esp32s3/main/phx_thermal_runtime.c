/*
 * Polaris One — heated-channel runtime manager (clean-room, C-145).
 * See phx_thermal_runtime.h.
 */

#include "phx_thermal_runtime.h"

#include <stdio.h>
#include <string.h>

#include "drivers/phx_heater_backend.h"

void phx_thermal_runtime_init(phx_thermal_runtime_t *rt) {
    if (!rt) return;
    memset(rt, 0, sizeof(*rt));
    phx_thermal_config_t cfg = phx_thermal_config_default();
    phx_thermal_init(&rt->ctl, &cfg);
    rt->enabled = false;
    rt->feature_available = phx_heater_backend_available();
    rt->last = rt->ctl.out;   /* DISABLED, duty 0 */
}

bool phx_thermal_runtime_enable(phx_thermal_runtime_t *rt) {
    if (!rt) return false;
    rt->feature_available = phx_heater_backend_available();
    if (!rt->feature_available) {
        rt->enabled = false;            /* never enable without a backend */
        return false;
    }
    rt->enabled = true;
    return true;
}

void phx_thermal_runtime_disable(phx_thermal_runtime_t *rt) {
    if (!rt) return;
    rt->enabled = false;
    phx_heater_backend_apply(0);        /* immediate heater-off */
}

void phx_thermal_runtime_clear_fault(phx_thermal_runtime_t *rt) {
    if (!rt) return;
    phx_thermal_clear_fault(&rt->ctl);
}

void phx_thermal_runtime_set_target(phx_thermal_runtime_t *rt, float target_c) {
    if (!rt) return;
    float hi = rt->ctl.cfg.chamber_max_c;
    if (target_c <= 0.0f) return;
    if (hi > 0.0f && target_c > hi) target_c = hi;
    rt->ctl.cfg.target_c = target_c;
}

phx_thermal_output_t phx_thermal_runtime_tick(phx_thermal_runtime_t *rt,
                                              uint32_t now_ms,
                                              bool measurement_active) {
    if (!rt) {
        phx_thermal_output_t off = { PHX_THERMAL_DISABLED, PHX_THERMAL_FAULT_NONE, 0, false, false };
        return off;
    }

    float chamber = 0.0f, safety = 0.0f;
    bool chamber_ok = false, safety_ok = false;
    phx_heater_backend_read(&chamber, &chamber_ok, &safety, &safety_ok);

    rt->feature_available = phx_heater_backend_available();

    phx_thermal_input_t in;
    in.now_ms = now_ms;
    in.enabled = rt->enabled && rt->feature_available;
    in.measurement_active = measurement_active;
    in.chamber_sensor_valid = chamber_ok;
    in.safety_sensor_valid = safety_ok;
    in.chamber_temp_c = chamber;
    in.safety_temp_c = safety;

    phx_thermal_output_t out = phx_thermal_update(&rt->ctl, &in);

    /* the controller already fail-closes duty to 0 when disabled/fault/no-sensor */
    phx_heater_backend_apply(out.duty_pct);

    rt->chamber_temp_c = chamber;
    rt->safety_temp_c = safety;
    rt->chamber_ok = chamber_ok;
    rt->safety_ok = safety_ok;
    rt->last = out;
    return out;
}

int phx_thermal_runtime_to_json(const phx_thermal_runtime_t *rt, char *buf, int cap) {
    if (!rt || !buf || cap <= 0) return -1;
    int n = snprintf(buf, cap,
                     "{\"enabled\":%s,\"available\":%s,\"state\":\"%s\","
                     "\"fault\":\"%s\",\"targetC\":%.2f,"
                     "\"chamberTempC\":%.2f,\"chamberSensorOk\":%s,"
                     "\"safetyTempC\":%.2f,\"safetySensorOk\":%s,"
                     "\"dutyPct\":%u,\"ready\":%s,\"heaterAllowed\":%s}",
                     rt->enabled ? "true" : "false",
                     rt->feature_available ? "true" : "false",
                     phx_thermal_state_str(rt->last.state),
                     phx_thermal_fault_str(rt->last.fault),
                     (double)rt->ctl.cfg.target_c,
                     (double)rt->chamber_temp_c, rt->chamber_ok ? "true" : "false",
                     (double)rt->safety_temp_c, rt->safety_ok ? "true" : "false",
                     (unsigned)rt->last.duty_pct,
                     rt->last.ready ? "true" : "false",
                     rt->last.heater_allowed ? "true" : "false");
    if (n < 0 || n >= cap) { buf[cap - 1] = '\0'; return -1; }
    return n;
}
