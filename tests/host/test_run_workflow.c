#include <stdio.h>
#include <string.h>

#include "phx_run_workflow.h"

static int failures = 0;

static void expect_true(int condition, const char *name) {
    if (!condition) {
        printf("FAIL: %s\n", name);
        failures++;
    }
}

static void expect_contains(const char *haystack, const char *needle,
                            const char *name) {
    if (!haystack || !needle || !strstr(haystack, needle)) {
        printf("FAIL: %s\n  missing: %s\n  in: %s\n",
               name, needle ? needle : "(null)", haystack ? haystack : "(null)");
        failures++;
    }
}

static void test_context_command(void) {
    phx_run_workflow_t wf;
    char out[160];

    phx_run_workflow_init(&wf);
    expect_true(phx_run_workflow_set_context(&wf, "P-001_ABC", "f", 42, true),
                "valid pseudonymous context accepted");
    expect_true(wf.context_present, "context present");
    expect_true(wf.sex == 'F', "sex normalized");
    expect_true(phx_run_workflow_build_context_set(&wf, out, sizeof(out)),
                "context command builds");
    expect_contains(out, "\"action\":\"run_context_set\"", "context action");
    expect_contains(out, "\"patientNumber\":\"P-001_ABC\"", "patient number");
    expect_contains(out, "\"sex\":\"F\"", "sex field");
    expect_contains(out, "\"age\":42", "age field");

    expect_true(!phx_run_workflow_set_context(&wf, "Alice Smith", "F", 30, true),
                "names/spaces rejected");
    expect_true(!wf.context_present, "invalid context clears transient data");
}

static void test_timer_commands(void) {
    char out[128];

    expect_true(phx_run_workflow_build_timer_status(out, sizeof(out)),
                "timer status command builds");
    expect_contains(out, "\"action\":\"timer_status\"", "timer status action");

    expect_true(phx_run_workflow_build_timer_start(900, out, sizeof(out)),
                "timer start command builds");
    expect_contains(out, "\"action\":\"timer_start\"", "timer start action");
    expect_contains(out, "\"incubationSeconds\":900", "timer seconds");

    expect_true(phx_run_workflow_build_timer_stop(out, sizeof(out)),
                "timer stop command builds");
    expect_contains(out, "\"action\":\"timer_stop\"", "timer stop action");

    expect_true(!phx_run_workflow_build_timer_start(0, out, sizeof(out)),
                "zero-second timer start rejected");
    expect_true(!phx_run_workflow_build_timer_start(900, out, 12),
                "short timer buffer rejected");
}

static void test_reader_status_updates(void) {
    phx_run_workflow_t wf;
    phx_run_workflow_init(&wf);

    expect_true(phx_run_workflow_apply_reader_line(
                    &wf,
                    "{\"op\":\"timer_status\",\"timer\":{\"enabled\":true,"
                    "\"state\":\"running\",\"durationMs\":900000,"
                    "\"remainingMs\":300000,\"fired\":false}}"),
                "timer status parsed");
    expect_true(wf.timer_visible, "timer visible");
    expect_true(wf.timer_enabled, "timer enabled");
    expect_true(wf.timer_running, "timer running");
    expect_true(!wf.timer_fired, "timer not fired");
    expect_true(wf.timer_duration_ms == 900000u, "duration parsed");
    expect_true(wf.timer_remaining_ms == 300000u, "remaining parsed");

    expect_true(phx_run_workflow_apply_reader_line(
                    &wf,
                    "{\"op\":\"incubation_done\",\"detail\":\"ready_to_read\"}"),
                "incubation done parsed");
    expect_true(wf.timer_visible, "timer still visible after done");
    expect_true(!wf.timer_running, "timer no longer running after done");
    expect_true(wf.timer_fired, "timer fired");
    expect_true(wf.timer_remaining_ms == 0u, "timer remaining cleared");
}

int main(void) {
    test_context_command();
    test_timer_commands();
    test_reader_status_updates();
    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("run workflow tests passed\n");
    return 0;
}
