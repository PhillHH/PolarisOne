#include <stdio.h>
#include <string.h>

#include "phx_a11y.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

/* Recording backends. */
static int haptic_calls;
static phx_haptic_pattern_t last_pattern;
static int announce_calls;
static char last_text[64];

static void rec_haptic(phx_haptic_pattern_t p, void *user) {
    (void)user; ++haptic_calls; last_pattern = p;
}
static void rec_announce(const char *text, void *user) {
    (void)user; ++announce_calls;
    if (text) { strncpy(last_text, text, sizeof(last_text) - 1); last_text[sizeof(last_text)-1] = 0; }
}

static void reset(void) {
    haptic_calls = 0; announce_calls = 0; last_text[0] = 0; last_pattern = PHX_HAPTIC_NONE;
}

static void test_init_enables_only_present_backends(void) {
    phx_a11y_t a;
    phx_a11y_init(&a, NULL, NULL, NULL);
    expect_true(!a.haptics_enabled && !a.screen_reader_enabled,
                "null backends -> both disabled");

    phx_a11y_init(&a, rec_haptic, NULL, NULL);
    expect_true(a.haptics_enabled && !a.screen_reader_enabled,
                "haptic-only backend enables haptics only");

    phx_a11y_init(&a, rec_haptic, rec_announce, NULL);
    expect_true(a.haptics_enabled && a.screen_reader_enabled, "both backends enabled");
}

static void test_on_focus_announces_and_ticks(void) {
    phx_a11y_t a;
    phx_a11y_init(&a, rec_haptic, rec_announce, NULL);
    reset();
    phx_a11y_on_focus(&a, "Settings");
    expect_true(announce_calls == 1 && strcmp(last_text, "Settings") == 0, "focus announces label");
    expect_true(haptic_calls == 1 && last_pattern == PHX_HAPTIC_TICK, "focus emits tick");
}

static void test_outcomes_emit_patterns(void) {
    phx_a11y_t a;
    phx_a11y_init(&a, rec_haptic, rec_announce, NULL);
    reset();
    phx_a11y_confirm(&a, "Saved");
    expect_true(last_pattern == PHX_HAPTIC_CONFIRM && strcmp(last_text, "Saved") == 0, "confirm");
    phx_a11y_warn(&a, NULL);
    expect_true(last_pattern == PHX_HAPTIC_WARN, "warn pattern (no message)");
    phx_a11y_error(&a, "Failed");
    expect_true(last_pattern == PHX_HAPTIC_ERROR && strcmp(last_text, "Failed") == 0, "error");
}

static void test_disable_suppresses(void) {
    phx_a11y_t a;
    phx_a11y_init(&a, rec_haptic, rec_announce, NULL);
    phx_a11y_set_haptics(&a, false);
    phx_a11y_set_screen_reader(&a, false);
    reset();
    phx_a11y_on_focus(&a, "X");
    expect_true(haptic_calls == 0 && announce_calls == 0, "disabled -> no calls");

    /* Re-enabling without a backend stays off. */
    phx_a11y_t b;
    phx_a11y_init(&b, NULL, NULL, NULL);
    phx_a11y_set_haptics(&b, true);
    expect_true(!b.haptics_enabled, "cannot enable haptics without backend");
}

static void test_null_safe(void) {
    phx_a11y_on_focus(NULL, "x");       /* must not crash */
    phx_a11y_t a;
    phx_a11y_init(&a, rec_haptic, rec_announce, NULL);
    reset();
    phx_a11y_announce(&a, NULL);          /* null text ignored */
    expect_true(announce_calls == 0, "null text not announced");
    expect_true(strcmp(phx_haptic_pattern_str(PHX_HAPTIC_CONFIRM), "confirm") == 0, "pattern string");
}

int main(void) {
    test_init_enables_only_present_backends();
    test_on_focus_announces_and_ticks();
    test_outcomes_emit_patterns();
    test_disable_suppresses();
    test_null_safe();
    if (failures) {
        fprintf(stderr, "%d a11y test(s) failed\n", failures);
        return 1;
    }
    puts("a11y tests passed");
    return 0;
}
