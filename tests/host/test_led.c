#include <stdio.h>
#include <string.h>

#include "phx_led.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

static void test_indication_to_state(void) {
    expect_true(phx_led_indication_to_state("IDLE") == PHX_LED_IDLE, "IDLE -> IDLE");
    expect_true(phx_led_indication_to_state("STATE_FAST_ROTATION") == PHX_LED_BUSY,
                "FAST_ROTATION -> BUSY");
    expect_true(phx_led_indication_to_state("STATE_DOUBLE_FLARE") == PHX_LED_ASSAY_COMPLETE,
                "DOUBLE_FLARE -> ASSAY_COMPLETE");
    expect_true(phx_led_indication_to_state("OFF") == PHX_LED_OFF, "OFF -> OFF");
    expect_true(phx_led_indication_to_state("nonsense") == PHX_LED_STATE_COUNT,
                "unknown -> STATE_COUNT sentinel");
    expect_true(phx_led_indication_to_state(NULL) == PHX_LED_STATE_COUNT, "NULL -> STATE_COUNT");
}

static void test_indication_name(void) {
    expect_true(strcmp(phx_led_indication_name(PHX_LED_IDLE), "IDLE") == 0, "IDLE name");
    expect_true(strcmp(phx_led_indication_name(PHX_LED_BUSY), "STATE_FAST_ROTATION") == 0,
                "BUSY name");
    expect_true(strcmp(phx_led_indication_name(PHX_LED_MEASURING), "STATE_FAST_ROTATION") == 0,
                "MEASURING -> fast rotation");
    expect_true(strcmp(phx_led_indication_name(PHX_LED_ASSAY_COMPLETE), "STATE_DOUBLE_FLARE") == 0,
                "ASSAY_COMPLETE name");
    expect_true(strcmp(phx_led_indication_name(PHX_LED_ERROR), "STATE_DOUBLE_FLARE") == 0,
                "ERROR -> double flare");
    expect_true(strcmp(phx_led_indication_name(PHX_LED_CHARGING), "IDLE") == 0,
                "unmapped state -> IDLE default");
    /* never NULL */
    for (int s = 0; s < PHX_LED_STATE_COUNT; ++s) {
        expect_true(phx_led_indication_name((phx_led_state_t)s) != NULL, "name never NULL");
    }
}

static void test_round_trip(void) {
    /* name -> state -> must recover the canonical state for the 3 device names */
    expect_true(phx_led_indication_to_state(phx_led_indication_name(PHX_LED_IDLE)) == PHX_LED_IDLE,
                "round-trip IDLE");
    expect_true(phx_led_indication_to_state(phx_led_indication_name(PHX_LED_BUSY)) == PHX_LED_BUSY,
                "round-trip BUSY");
    expect_true(phx_led_indication_to_state(phx_led_indication_name(PHX_LED_ASSAY_COMPLETE))
                == PHX_LED_ASSAY_COMPLETE, "round-trip ASSAY_COMPLETE");
}

int main(void) {
    test_indication_to_state();
    test_indication_name();
    test_round_trip();
    if (failures) {
        fprintf(stderr, "%d led test(s) failed\n", failures);
        return 1;
    }
    puts("led tests passed");
    return 0;
}
