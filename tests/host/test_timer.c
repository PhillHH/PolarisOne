#include <stdio.h>
#include <string.h>

#include "phx_timer.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

static void test_disabled_cannot_start(void) {
    phx_timer_t t;
    phx_timer_init(&t, false);
    expect_true(phx_timer_state(&t) == PHX_TIMER_DISABLED, "init disabled");
    phx_timer_configure(&t, 60);
    expect_true(!phx_timer_start(&t, 0), "start fails while disabled");
}

static void test_configure_start_fire_once(void) {
    phx_timer_t t;
    phx_timer_init(&t, true);
    expect_true(phx_timer_state(&t) == PHX_TIMER_IDLE, "init enabled -> idle");
    phx_timer_configure(&t, 60);                 /* 60 s = 60000 ms */
    expect_true(phx_timer_start(&t, 1000), "start ok");
    expect_true(phx_timer_state(&t) == PHX_TIMER_RUNNING, "running after start");

    expect_true(!phx_timer_tick(&t, 30000), "not fired mid-incubation");
    expect_true(phx_timer_remaining_ms(&t, 31000) == 30000, "remaining 30 s");

    /* Cross the incubation boundary: 1000 + 60000 = 61000. */
    expect_true(phx_timer_tick(&t, 61000), "fires on crossing");
    expect_true(phx_timer_state(&t) == PHX_TIMER_FIRED, "state FIRED");
    /* Must fire only once. */
    expect_true(!phx_timer_tick(&t, 62000), "does not re-fire");
    expect_true(phx_timer_remaining_ms(&t, 62000) == 0, "remaining 0 after fire");
}

static void test_ack_fired(void) {
    phx_timer_t t;
    phx_timer_init(&t, true);
    phx_timer_configure(&t, 1);
    phx_timer_start(&t, 0);
    phx_timer_tick(&t, 2000);
    expect_true(phx_timer_ack_fired(&t), "ack returns true once");
    expect_true(!phx_timer_ack_fired(&t), "ack idempotent");
}

static void test_disable_stops(void) {
    phx_timer_t t;
    phx_timer_init(&t, true);
    phx_timer_configure(&t, 60);
    phx_timer_start(&t, 0);
    expect_true(phx_timer_state(&t) == PHX_TIMER_RUNNING, "running");
    phx_timer_set_enabled(&t, false);            /* operator switches timer off */
    expect_true(phx_timer_state(&t) == PHX_TIMER_DISABLED, "disabled stops run");
    expect_true(!phx_timer_tick(&t, 100000), "disabled never fires");
    phx_timer_set_enabled(&t, true);
    expect_true(phx_timer_state(&t) == PHX_TIMER_IDLE, "re-enable -> idle");
}

static void test_stop_and_zero_duration(void) {
    phx_timer_t t;
    phx_timer_init(&t, true);
    /* zero duration cannot start */
    expect_true(!phx_timer_start(&t, 0), "zero-duration start fails");
    phx_timer_configure(&t, 30);
    phx_timer_start(&t, 0);
    phx_timer_stop(&t);
    expect_true(phx_timer_state(&t) == PHX_TIMER_IDLE, "stop -> idle");
}

static void test_clock_backwards(void) {
    phx_timer_t t;
    phx_timer_init(&t, true);
    phx_timer_configure(&t, 60);
    phx_timer_start(&t, 5000);
    /* now earlier than start (clock step) -> treated as 0 elapsed, no fire */
    expect_true(!phx_timer_tick(&t, 1000), "backwards clock does not fire");
    expect_true(phx_timer_state(&t) == PHX_TIMER_RUNNING, "still running");
}

static void test_state_strings(void) {
    expect_true(strcmp(phx_timer_state_str(PHX_TIMER_RUNNING), "running") == 0, "state string");
}

int main(void) {
    test_disabled_cannot_start();
    test_configure_start_fire_once();
    test_ack_fired();
    test_disable_stops();
    test_stop_and_zero_duration();
    test_clock_backwards();
    test_state_strings();
    if (failures) {
        fprintf(stderr, "%d timer test(s) failed\n", failures);
        return 1;
    }
    puts("timer tests passed");
    return 0;
}
