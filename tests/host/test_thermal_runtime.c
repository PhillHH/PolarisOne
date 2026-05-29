#include <stdio.h>
#include <string.h>

#include "phx_thermal_runtime.h"
#include "phx_heater_backend.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

/* ---- simulated heater backend (test-driven sensors + recorded duty) ---- */
static float   g_chamber, g_safety;
static bool    g_chamber_ok, g_safety_ok;
static int     g_last_duty;       /* -1 = apply never called */
static bool sim_read(float *c, bool *cok, float *s, bool *sok, void *u) {
    (void)u;
    *c = g_chamber; *cok = g_chamber_ok; *s = g_safety; *sok = g_safety_ok;
    return g_chamber_ok && g_safety_ok;
}
static void sim_apply(uint8_t duty, void *u) { (void)u; g_last_duty = (int)duty; }
static void install_sim(float chamber, bool cok, float safety, bool sok) {
    g_chamber = chamber; g_chamber_ok = cok; g_safety = safety; g_safety_ok = sok;
    g_last_duty = -1;
    phx_heater_backend_t b = { sim_read, sim_apply, NULL };
    phx_heater_backend_set(&b);
}

static void test_no_backend_is_safe(void) {
    phx_heater_backend_set(NULL);   /* no hardware */
    expect_true(!phx_heater_backend_available(), "no backend -> unavailable");

    float c = 9, s = 9; bool cok = true, sok = true;
    phx_heater_backend_read(&c, &cok, &s, &sok);
    expect_true(!cok && !sok && c == 0.0f && s == 0.0f, "no backend read -> invalid/zero");
    phx_heater_backend_apply(80);   /* must be a safe no-op, no crash */

    phx_thermal_runtime_t rt;
    phx_thermal_runtime_init(&rt);
    expect_true(!rt.feature_available, "runtime sees no backend");
    expect_true(!phx_thermal_runtime_enable(&rt), "enable without backend -> false");
    phx_thermal_output_t o = phx_thermal_runtime_tick(&rt, 1000, false);
    expect_true(o.state == PHX_THERMAL_DISABLED && o.duty_pct == 0 && !o.heater_allowed,
                "no backend tick -> DISABLED, heater off");

    char buf[256];
    int n = phx_thermal_runtime_to_json(&rt, buf, (int)sizeof(buf));
    expect_true(n > 0 && strstr(buf, "\"available\":false") && strstr(buf, "\"enabled\":false"),
                "json reports unavailable/disabled");
}

static void test_heating_path(void) {
    install_sim(25.0f, true, 30.0f, true);   /* below target, safety ok */
    phx_thermal_runtime_t rt;
    phx_thermal_runtime_init(&rt);
    expect_true(rt.feature_available, "backend available");
    expect_true(phx_thermal_runtime_enable(&rt), "enable with backend -> true");

    phx_thermal_output_t o = phx_thermal_runtime_tick(&rt, 1000, false);
    expect_true(o.state == PHX_THERMAL_PREHEAT, "far below target -> PREHEAT");
    expect_true(o.heater_allowed && o.duty_pct == 85, "heating at max duty (clamped)");
    expect_true(g_last_duty == 85, "duty applied to backend");
    expect_true(o.fault == PHX_THERMAL_FAULT_NONE, "no fault while heating");
}

static void test_disable_forces_off(void) {
    install_sim(25.0f, true, 30.0f, true);
    phx_thermal_runtime_t rt;
    phx_thermal_runtime_init(&rt);
    phx_thermal_runtime_enable(&rt);
    phx_thermal_runtime_tick(&rt, 1000, false);          /* heating */
    phx_thermal_runtime_disable(&rt);
    expect_true(g_last_duty == 0, "disable applies duty 0 immediately");
    phx_thermal_output_t o = phx_thermal_runtime_tick(&rt, 2000, false);
    expect_true(o.state == PHX_THERMAL_DISABLED && o.duty_pct == 0, "disabled tick -> off");
}

static void test_sensor_fault_fails_closed(void) {
    install_sim(25.0f, false, 30.0f, true);   /* chamber sensor invalid */
    phx_thermal_runtime_t rt;
    phx_thermal_runtime_init(&rt);
    phx_thermal_runtime_enable(&rt);
    phx_thermal_output_t o = phx_thermal_runtime_tick(&rt, 1000, false);
    expect_true(o.state == PHX_THERMAL_FAULT && o.fault == PHX_THERMAL_FAULT_CHAMBER_SENSOR,
                "invalid chamber sensor -> FAULT");
    expect_true(o.duty_pct == 0 && g_last_duty == 0 && !o.heater_allowed,
                "fault forces heater off");
}

static void test_safety_overtemp_priority(void) {
    /* chamber would call for heat, but the battery/electronics zone is too hot */
    install_sim(30.0f, true, 39.0f, true);    /* safety >= 38 */
    phx_thermal_runtime_t rt;
    phx_thermal_runtime_init(&rt);
    phx_thermal_runtime_enable(&rt);
    phx_thermal_output_t o = phx_thermal_runtime_tick(&rt, 1000, false);
    expect_true(o.state == PHX_THERMAL_FAULT && o.fault == PHX_THERMAL_FAULT_SAFETY_OVERTEMP,
                "safety overtemp -> FAULT (priority over target)");
    expect_true(o.duty_pct == 0, "safety overtemp forces heater off");
}

static void test_clear_fault_resumes(void) {
    install_sim(25.0f, false, 30.0f, true);   /* fault */
    phx_thermal_runtime_t rt;
    phx_thermal_runtime_init(&rt);
    phx_thermal_runtime_enable(&rt);
    phx_thermal_output_t o = phx_thermal_runtime_tick(&rt, 1000, false);
    expect_true(o.state == PHX_THERMAL_FAULT, "fault latched");
    /* fix the sensor + clear fault -> can resume */
    g_chamber_ok = true;
    phx_thermal_runtime_clear_fault(&rt);
    o = phx_thermal_runtime_tick(&rt, 2000, false);
    expect_true(o.state == PHX_THERMAL_PREHEAT && o.fault == PHX_THERMAL_FAULT_NONE,
                "clear_fault + good sensors -> resume heating");
}

static void test_set_target_clamped(void) {
    install_sim(25.0f, true, 30.0f, true);
    phx_thermal_runtime_t rt;
    phx_thermal_runtime_init(&rt);
    phx_thermal_runtime_set_target(&rt, 999.0f);   /* clamp to chamber_max (42) */
    expect_true(rt.ctl.cfg.target_c <= 42.0f, "target clamped to chamber_max");
    phx_thermal_runtime_set_target(&rt, -5.0f);    /* ignored */
    expect_true(rt.ctl.cfg.target_c > 0.0f, "non-positive target ignored");
}

static void test_json_no_patient_data(void) {
    install_sim(25.0f, true, 30.0f, true);
    phx_thermal_runtime_t rt;
    phx_thermal_runtime_init(&rt);
    phx_thermal_runtime_enable(&rt);
    phx_thermal_runtime_tick(&rt, 1000, false);
    char buf[256];
    int n = phx_thermal_runtime_to_json(&rt, buf, (int)sizeof(buf));
    expect_true(n > 0, "json wrote bytes");
    expect_true(strstr(buf, "\"state\":\"preheat\"") && strstr(buf, "\"dutyPct\":85"),
                "json reflects state + duty");
    expect_true(strstr(buf, "patient") == NULL && strstr(buf, "birth") == NULL,
                "thermal json has NO patient data");
}

int main(void) {
    test_no_backend_is_safe();
    test_heating_path();
    test_disable_forces_off();
    test_sensor_fault_fails_closed();
    test_safety_overtemp_priority();
    test_clear_fault_resumes();
    test_set_target_clamped();
    test_json_no_patient_data();
    if (failures) {
        fprintf(stderr, "%d thermal_runtime test(s) failed\n", failures);
        return 1;
    }
    puts("thermal_runtime tests passed");
    return 0;
}
