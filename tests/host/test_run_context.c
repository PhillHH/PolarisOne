#include <stdio.h>
#include <string.h>

#include "phx_run_context.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

static void test_set_valid(void) {
    phx_run_context_t ctx;
    bool ok = phx_run_context_set(&ctx, "PT-00427", PHX_SEX_FEMALE, 45, true);
    expect_true(ok, "valid pseudonymous number accepted");
    expect_true(ctx.present, "context present");
    expect_true(strcmp(ctx.patient_number, "PT-00427") == 0, "number stored");
    expect_true(ctx.sex == PHX_SEX_FEMALE, "sex stored");
    expect_true(ctx.age_set && ctx.age_years == 45, "age stored");
}

static void test_reject_invalid_numbers(void) {
    phx_run_context_t ctx;
    expect_true(!phx_run_context_set(&ctx, "", PHX_SEX_MALE, 0, false), "empty rejected");
    expect_true(!phx_run_context_set(&ctx, "Erika Mustermann", PHX_SEX_MALE, 0, false),
                "name with space rejected (no PII)");
    expect_true(!phx_run_context_set(&ctx, "12\"34", PHX_SEX_MALE, 0, false),
                "quote rejected (JSON-unsafe)");
    expect_true(!phx_run_context_set(&ctx,
                "0123456789012345678901234567890123456789", PHX_SEX_MALE, 0, false),
                "too-long rejected");
    /* a rejected set must leave the context cleared */
    expect_true(!ctx.present, "rejected set leaves context absent");
}

static void test_age_bounds_and_optional(void) {
    phx_run_context_t ctx;
    phx_run_context_set(&ctx, "42", PHX_SEX_MALE, 200, true);   /* >150 */
    expect_true(!ctx.age_set, "implausible age dropped");
    phx_run_context_set(&ctx, "42", PHX_SEX_MALE, 0, false);    /* not provided */
    expect_true(!ctx.age_set, "age optional");
}

static void test_clear_scrubs(void) {
    phx_run_context_t ctx;
    phx_run_context_set(&ctx, "PT-1", PHX_SEX_OTHER, 30, true);
    phx_run_context_clear(&ctx);
    expect_true(!ctx.present, "cleared not present");
    expect_true(ctx.patient_number[0] == '\0', "number scrubbed");
    expect_true(ctx.sex == PHX_SEX_UNKNOWN, "sex reset");
    expect_true(!ctx.age_set, "age reset");
}

static void test_sex_helpers(void) {
    expect_true(strcmp(phx_sex_str(PHX_SEX_FEMALE), "F") == 0, "sex str F");
    expect_true(phx_sex_from_str("m") == PHX_SEX_MALE, "sex from 'm'");
    expect_true(phx_sex_from_str("X") == PHX_SEX_OTHER, "sex from 'X'");
    expect_true(phx_sex_from_str(NULL) == PHX_SEX_UNKNOWN, "sex from NULL");
}

static void test_json(void) {
    char buf[128];
    phx_run_context_t ctx;

    phx_run_context_clear(&ctx);
    phx_run_context_to_json(&ctx, buf, sizeof(buf));
    expect_true(strstr(buf, "\"present\":false") != NULL, "absent JSON");

    phx_run_context_set(&ctx, "PT-9", PHX_SEX_FEMALE, 60, true);
    phx_run_context_to_json(&ctx, buf, sizeof(buf));
    expect_true(strstr(buf, "\"patientNumber\":\"PT-9\"") != NULL, "json number");
    expect_true(strstr(buf, "\"sex\":\"F\"") != NULL, "json sex");
    expect_true(strstr(buf, "\"age\":60") != NULL, "json age");

    phx_run_context_set(&ctx, "PT-9", PHX_SEX_MALE, 0, false);
    phx_run_context_to_json(&ctx, buf, sizeof(buf));
    expect_true(strstr(buf, "\"age\"") == NULL, "age omitted when unset");
}

int main(void) {
    test_set_valid();
    test_reject_invalid_numbers();
    test_age_bounds_and_optional();
    test_clear_scrubs();
    test_sex_helpers();
    test_json();
    if (failures) {
        fprintf(stderr, "%d run-context test(s) failed\n", failures);
        return 1;
    }
    puts("run-context tests passed");
    return 0;
}
