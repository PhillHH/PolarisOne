#include <stdio.h>
#include <string.h>

#include "phx_power.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

static phx_power_input_t base_input(uint32_t now, uint32_t last) {
    phx_power_input_t in = {
        .now_ms = now, .last_activity_ms = last,
        .measurement_active = false, .charging = false,
        .battery_pct = 80, .battery_valid = true,
    };
    return in;
}

static void test_idle_cascade(void) {
    phx_power_config_t c = phx_power_config_default();

    phx_power_input_t in = base_input(0, 0);
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_ACTIVE, "0 idle -> ACTIVE");

    in = base_input(c.dim_after_ms + 1, 0);
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_DISPLAY_DIM, "past dim -> DIM");

    in = base_input(c.save_after_ms + 1, 0);
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_SAVING, "past save -> SAVING");

    in = base_input(c.sleep_after_ms + 1, 0);
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_SLEEP, "past sleep -> SLEEP");

    in = base_input(c.deep_sleep_after_ms + 1, 0);
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_DEEP_SLEEP, "past deep -> DEEP_SLEEP");
}

static void test_measurement_pins_active(void) {
    phx_power_config_t c = phx_power_config_default();
    phx_power_input_t in = base_input(c.deep_sleep_after_ms + 1, 0);
    in.measurement_active = true;
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_ACTIVE,
                "measurement pins ACTIVE despite long idle");
}

static void test_charging_caps_at_saving(void) {
    phx_power_config_t c = phx_power_config_default();
    phx_power_input_t in = base_input(c.deep_sleep_after_ms + 1, 0);
    in.charging = true;
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_SAVING,
                "charging caps escalation at SAVING");
}

static void test_critical_battery_forces_deep_sleep(void) {
    phx_power_config_t c = phx_power_config_default();
    /* Active idle window, but critical battery on battery power wins. */
    phx_power_input_t in = base_input(0, 0);
    in.battery_pct = c.critical_battery_pct;
    in.charging = false;
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_DEEP_SLEEP,
                "critical battery -> DEEP_SLEEP");

    /* Charging at critical battery should NOT deep-sleep. */
    in.charging = true;
    expect_true(phx_power_eval(&c, &in) != PHX_POWER_DEEP_SLEEP,
                "critical battery while charging does not deep-sleep");

    /* Invalid battery reading: ignore battery rules. */
    in.charging = false;
    in.battery_valid = false;
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_ACTIVE,
                "invalid battery skips battery rules");
}

static void test_clock_backwards_guard(void) {
    phx_power_config_t c = phx_power_config_default();
    /* last_activity in the "future" relative to now (RTC step) -> treat as 0 idle. */
    phx_power_input_t in = base_input(100, 1000);
    expect_true(phx_power_eval(&c, &in) == PHX_POWER_ACTIVE,
                "backwards clock does not force sleep");
}

/* ---- stateful wrapper + apply callback ---- */
static phx_power_mode_t s_applied;
static int s_apply_calls;
static void apply_cb(phx_power_mode_t m, void *user) {
    (void)user; s_applied = m; s_apply_calls++;
}

static void test_stateful_apply_fires_on_change(void) {
    phx_power_config_t c = phx_power_config_default();
    s_apply_calls = 0;
    phx_power_init(&c, apply_cb, NULL);
    phx_power_notify_activity(0);

    /* Still active — no change, no callback. */
    phx_power_tick(10, false, 80, true);
    expect_true(phx_power_current() == PHX_POWER_ACTIVE, "starts ACTIVE");
    expect_true(s_apply_calls == 0, "no callback without change");

    /* Cross into DIM. */
    phx_power_tick(c.dim_after_ms + 1, false, 80, true);
    expect_true(phx_power_current() == PHX_POWER_DISPLAY_DIM, "tick -> DIM");
    expect_true(s_apply_calls == 1 && s_applied == PHX_POWER_DISPLAY_DIM,
                "callback fired once on change");

    /* Activity snaps back to ACTIVE. */
    phx_power_notify_activity(c.dim_after_ms + 2);
    phx_power_tick(c.dim_after_ms + 3, false, 80, true);
    expect_true(phx_power_current() == PHX_POWER_ACTIVE, "activity -> ACTIVE");
    expect_true(s_apply_calls == 2, "callback fired on wake");
}

static void test_mode_strings(void) {
    expect_true(strcmp(phx_power_mode_str(PHX_POWER_DEEP_SLEEP), "deep_sleep") == 0,
                "mode string deep_sleep");
}

int main(void) {
    test_idle_cascade();
    test_measurement_pins_active();
    test_charging_caps_at_saving();
    test_critical_battery_forces_deep_sleep();
    test_clock_backwards_guard();
    test_stateful_apply_fires_on_change();
    test_mode_strings();
    if (failures) {
        fprintf(stderr, "%d power test(s) failed\n", failures);
        return 1;
    }
    puts("power tests passed");
    return 0;
}
