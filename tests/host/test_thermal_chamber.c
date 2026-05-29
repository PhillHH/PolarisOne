#include <stdio.h>
#include <string.h>

#include "phx_thermal_chamber.h"

static int failures;

static void expect(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static phx_thermal_input_t input_at(uint32_t now_ms, float chamber_c) {
    phx_thermal_input_t in = {
        .now_ms = now_ms,
        .enabled = true,
        .measurement_active = false,
        .chamber_sensor_valid = true,
        .safety_sensor_valid = true,
        .chamber_temp_c = chamber_c,
        .safety_temp_c = 30.0f,
    };
    return in;
}

static void test_disabled_is_safe(void) {
    phx_thermal_controller_t ctl;
    phx_thermal_init(&ctl, NULL);
    phx_thermal_input_t in = input_at(0, 25.0f);
    in.enabled = false;

    phx_thermal_output_t out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_DISABLED, "disabled state");
    expect(out.duty_pct == 0u && !out.heater_allowed && !out.ready,
           "disabled heater off");
}

static void test_preheat_then_ready_then_holding(void) {
    phx_thermal_controller_t ctl;
    phx_thermal_config_t cfg = phx_thermal_config_default();
    cfg.stable_required_ms = 1000u;
    phx_thermal_init(&ctl, &cfg);

    phx_thermal_input_t in = input_at(0, 25.0f);
    phx_thermal_output_t out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_PREHEAT, "cold -> preheat");
    expect(out.duty_pct > 0u, "preheat duty on");

    in = input_at(100, 39.8f);
    out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_STABILIZING, "inside band -> stabilizing");
    expect(!out.ready, "not ready before dwell");

    in = input_at(1200, 40.1f);
    out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_READY, "stable dwell -> ready");
    expect(out.ready, "ready flag");

    in = input_at(1300, 40.0f);
    in.measurement_active = true;
    out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_HOLDING, "measurement -> holding");
    expect(out.ready, "holding remains ready");
}

static void test_overshoot_turns_duty_off_without_fault_before_hard_limit(void) {
    phx_thermal_controller_t ctl;
    phx_thermal_init(&ctl, NULL);
    phx_thermal_input_t in = input_at(0, 41.2f);
    phx_thermal_output_t out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_PREHEAT, "above target but below max is controlled");
    expect(out.duty_pct == 0u, "overshoot duty off");
    expect(out.fault == PHX_THERMAL_FAULT_NONE, "no fault before hard limit");
}

static void test_fail_closed_faults(void) {
    phx_thermal_controller_t ctl;
    phx_thermal_init(&ctl, NULL);
    phx_thermal_input_t in = input_at(0, 25.0f);
    in.chamber_sensor_valid = false;
    phx_thermal_output_t out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_FAULT, "missing chamber sensor faults");
    expect(out.fault == PHX_THERMAL_FAULT_CHAMBER_SENSOR, "chamber sensor fault code");
    expect(out.duty_pct == 0u && !out.heater_allowed, "fault heater off");

    phx_thermal_clear_fault(&ctl);
    in = input_at(0, 42.0f);
    out = phx_thermal_update(&ctl, &in);
    expect(out.fault == PHX_THERMAL_FAULT_CHAMBER_OVERTEMP, "chamber overtemp faults");

    phx_thermal_clear_fault(&ctl);
    in = input_at(0, 25.0f);
    in.safety_temp_c = 38.0f;
    out = phx_thermal_update(&ctl, &in);
    expect(out.fault == PHX_THERMAL_FAULT_SAFETY_OVERTEMP, "safety overtemp faults");
}

static void test_fault_latches_until_clear(void) {
    phx_thermal_controller_t ctl;
    phx_thermal_init(&ctl, NULL);
    phx_thermal_input_t in = input_at(0, 42.0f);
    phx_thermal_output_t out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_FAULT, "fault entered");

    in = input_at(100, 25.0f);
    out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_FAULT, "fault latched");

    phx_thermal_clear_fault(&ctl);
    in = input_at(200, 25.0f);
    out = phx_thermal_update(&ctl, &in);
    expect(out.state == PHX_THERMAL_PREHEAT, "clear fault allows restart");
}

static void test_preheat_timeout(void) {
    phx_thermal_controller_t ctl;
    phx_thermal_config_t cfg = phx_thermal_config_default();
    cfg.preheat_timeout_ms = 1000u;
    phx_thermal_init(&ctl, &cfg);

    phx_thermal_input_t in = input_at(0, 20.0f);
    (void)phx_thermal_update(&ctl, &in);
    in = input_at(1001, 25.0f);
    phx_thermal_output_t out = phx_thermal_update(&ctl, &in);
    expect(out.fault == PHX_THERMAL_FAULT_PREHEAT_TIMEOUT, "preheat timeout faults");
}

static void test_strings(void) {
    expect(strcmp(phx_thermal_state_str(PHX_THERMAL_READY), "ready") == 0,
           "state string");
    expect(strcmp(phx_thermal_fault_str(PHX_THERMAL_FAULT_SAFETY_SENSOR),
                  "safety_sensor") == 0, "fault string");
}

int main(void) {
    test_disabled_is_safe();
    test_preheat_then_ready_then_holding();
    test_overshoot_turns_duty_off_without_fault_before_hard_limit();
    test_fail_closed_faults();
    test_fault_latches_until_clear();
    test_preheat_timeout();
    test_strings();
    if (failures) {
        fprintf(stderr, "%d thermal_chamber test(s) failed\n", failures);
        return 1;
    }
    puts("thermal_chamber tests passed");
    return 0;
}
