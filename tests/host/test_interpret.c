#include <stdio.h>
#include <string.h>

#include "phx_interpret.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

/* HbA1c-style quantitative assay: reference 4 - 6.5 %. */
static phx_interp_input_t hba1c(float value) {
    phx_interp_input_t in = {0};
    in.qualitative = false;
    in.value = value;
    in.low = 4.0f;
    in.high = 6.5f;
    in.unit = "%";
    in.valid = true;
    in.reportable = true;
    return in;
}

static void test_quantitative_optimal(void) {
    phx_interp_t r = phx_interpret(&(phx_interp_input_t){.qualitative=false,.value=5.54f,
        .low=4.0f,.high=6.5f,.unit="%",.valid=true,.reportable=true});
    expect_true(r.status == PHX_INTERP_NORMAL, "5.54 in 4-6.5 -> NORMAL");
    expect_true(r.severity == PHX_INTERP_SEV_OK, "normal -> green/ok");
    expect_true(strcmp(r.label, "optimal") == 0, "label optimal");
    expect_true(strcmp(r.range_text, "4 - 6.5 %") == 0, "range text 4 - 6.5 %");
    expect_true(r.reportable, "reportable");
}

static void test_quantitative_low_high(void) {
    phx_interp_input_t in_lo = hba1c(3.2f);
    phx_interp_t lo = phx_interpret(&in_lo);
    expect_true(lo.status == PHX_INTERP_LOW && strcmp(lo.label, "low") == 0, "below -> low");
    expect_true(lo.severity == PHX_INTERP_SEV_WARN, "low -> warn");

    phx_interp_input_t in_hi = hba1c(8.9f);
    phx_interp_t hi = phx_interpret(&in_hi);
    expect_true(hi.status == PHX_INTERP_HIGH && strcmp(hi.label, "high") == 0, "above -> high");
    /* Colour scheme: out of reference (below or above) is dark orange (WARN);
     * green only when in range. Red is reserved for invalid/blocked. */
    expect_true(hi.severity == PHX_INTERP_SEV_WARN, "high -> warn (out of reference = orange)");
}

static void test_qualitative(void) {
    phx_interp_input_t in = {0};
    in.qualitative = true; in.cutoff = 5.0f; in.unit = "/uL";
    in.valid = true; in.reportable = true;

    in.value = 7.66f;
    phx_interp_t pos = phx_interpret(&in);
    expect_true(pos.status == PHX_INTERP_POSITIVE && strcmp(pos.label, "positive") == 0,
                "above cutoff -> positive");
    expect_true(pos.severity == PHX_INTERP_SEV_ALERT, "positive -> alert");

    in.value = 2.0f;
    phx_interp_t neg = phx_interpret(&in);
    expect_true(neg.status == PHX_INTERP_NEGATIVE && strcmp(neg.label, "negative") == 0,
                "below cutoff -> negative");
    expect_true(neg.severity == PHX_INTERP_SEV_OK, "negative -> ok");
}

static void test_qualitative_range_text(void) {
    /* QC with an expected window 5 - 9 /uL. */
    phx_interp_input_t in = {0};
    in.qualitative = true; in.cutoff = 5.0f; in.low = 5.0f; in.high = 9.0f;
    in.unit = "/uL"; in.valid = true; in.reportable = true; in.value = 7.66f;
    phx_interp_t r = phx_interpret(&in);
    expect_true(strcmp(r.range_text, "5 - 9 /uL") == 0, "qualitative range window text");
}

static void test_invalid_and_blocked(void) {
    phx_interp_input_t in = hba1c(5.5f);
    in.valid = false;
    phx_interp_t r = phx_interpret(&in);
    expect_true(r.status == PHX_INTERP_INVALID && !r.reportable, "invalid measurement -> INVALID");
    expect_true(strcmp(r.label, "invalid") == 0, "label invalid");

    in = hba1c(5.5f);
    in.reportable = false;   /* QC blocked */
    r = phx_interpret(&in);
    expect_true(r.status == PHX_INTERP_INVALID, "QC-blocked -> never normal label");

    r = phx_interpret(NULL);
    expect_true(r.status == PHX_INTERP_INVALID, "NULL -> INVALID");
}

static void test_no_reference_window(void) {
    phx_interp_input_t in = {0};
    in.qualitative = false; in.value = 12.0f; in.low = 0; in.high = 0;
    in.unit = "mg/L"; in.valid = true; in.reportable = true;
    phx_interp_t r = phx_interpret(&in);
    expect_true(r.status == PHX_INTERP_NORMAL && strcmp(r.label, "result") == 0,
                "no window -> plain result, no verdict");
}

static void test_status_code(void) {
    phx_interp_input_t in = hba1c(5.54f);
    phx_interp_t r = phx_interpret(&in);
    expect_true(phx_interp_status_code(&r, &in, false) == PHX_CONC_STATUS_VALID_RANGE,
                "5.54 -> VALID_RANGE(1)");

    in = hba1c(3.2f); r = phx_interpret(&in);
    expect_true(phx_interp_status_code(&r, &in, false) == PHX_CONC_STATUS_BELOW_LOWER_BOUND,
                "3.2 -> BELOW_LOWER(2)");

    in = hba1c(8.9f); r = phx_interpret(&in);
    expect_true(phx_interp_status_code(&r, &in, false) == PHX_CONC_STATUS_ABOVE_UPPER_BOUND,
                "8.9 -> ABOVE_UPPER(4)");

    in = hba1c(4.0f); r = phx_interpret(&in);   /* value == low */
    expect_true(phx_interp_status_code(&r, &in, false) == PHX_CONC_STATUS_EQUALS_LOWER_OR_ZERO,
                "value==low -> EQUALS_LOWER_OR_ZERO(3)");

    in = hba1c(0.0f); r = phx_interpret(&in);   /* zero */
    expect_true(phx_interp_status_code(&r, &in, false) == PHX_CONC_STATUS_EQUALS_LOWER_OR_ZERO,
                "value==0 -> EQUALS_LOWER_OR_ZERO(3)");

    in = hba1c(5.5f); in.valid = false; r = phx_interpret(&in);
    expect_true(phx_interp_status_code(&r, &in, false) == PHX_CONC_STATUS_NOT_VALID,
                "invalid -> NOT_VALID(0)");

    in = hba1c(5.5f); r = phx_interpret(&in);   /* control-below flag forces 5 */
    expect_true(phx_interp_status_code(&r, &in, true) == PHX_CONC_STATUS_CONTROL_BELOW_THRESHOLD,
                "control-below -> CONTROL_BELOW_THRESHOLD(5)");

    phx_interp_input_t q = {0};
    q.qualitative = true; q.cutoff = 5.0f; q.valid = true; q.reportable = true; q.value = 7.0f;
    phx_interp_t qr = phx_interpret(&q);
    expect_true(phx_interp_status_code(&qr, &q, false) == PHX_CONC_STATUS_VALID_RANGE,
                "qualitative valid -> VALID_RANGE(1)");

    expect_true(strcmp(phx_conc_status_str(PHX_CONC_STATUS_ABOVE_UPPER_BOUND), "above_upper") == 0,
                "status str above_upper");
}

static void test_range_band(void) {
    /* window 4 - 6.5: band = 2.5 * 0.1 = 0.25 */
    expect_true(phx_interp_range_band(5.0f, 4.0f, 6.5f) == PHX_INTERP_RANGE_IN, "5.0 IN");
    expect_true(phx_interp_range_band(4.0f, 4.0f, 6.5f) == PHX_INTERP_RANGE_IN, "edge low IN");
    expect_true(phx_interp_range_band(6.5f, 4.0f, 6.5f) == PHX_INTERP_RANGE_IN, "edge high IN");
    expect_true(phx_interp_range_band(3.8f, 4.0f, 6.5f) == PHX_INTERP_RANGE_BOUNDARY, "3.8 BOUNDARY");
    expect_true(phx_interp_range_band(6.7f, 4.0f, 6.5f) == PHX_INTERP_RANGE_BOUNDARY, "6.7 BOUNDARY");
    expect_true(phx_interp_range_band(3.0f, 4.0f, 6.5f) == PHX_INTERP_RANGE_OUT, "3.0 OUT");
    expect_true(phx_interp_range_band(9.0f, 4.0f, 6.5f) == PHX_INTERP_RANGE_OUT, "9.0 OUT");
    expect_true(phx_interp_range_band(5.0f, 0.0f, 0.0f) == PHX_INTERP_RANGE_IN, "no window -> IN");
}

int main(void) {
    test_quantitative_optimal();
    test_quantitative_low_high();
    test_qualitative();
    test_qualitative_range_text();
    test_invalid_and_blocked();
    test_no_reference_window();
    test_status_code();
    test_range_band();
    if (failures) {
        fprintf(stderr, "%d interpret test(s) failed\n", failures);
        return 1;
    }
    puts("interpret tests passed");
    return 0;
}
