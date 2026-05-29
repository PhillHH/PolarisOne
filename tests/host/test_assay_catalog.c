#include <math.h>
#include <stdio.h>
#include <string.h>

#include "phx_assay_catalog.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

/* Distinct coefficients so a dropped field is detectable. */
static phx_5pl_coeff_t mk_coeff(float base) {
    phx_5pl_coeff_t c = { base, base + 1.0f, base + 2.0f, base + 3.0f, base + 4.0f };
    return c;
}
static void fill_set(phx_5pl_channel_set_t *s, float base,
                     bool a, bool r, bool g, bool b) {
    s->all   = mk_coeff(base);
    s->red   = mk_coeff(base + 100.0f);
    s->green = mk_coeff(base + 200.0f);
    s->blue  = mk_coeff(base + 300.0f);
    s->has_all = a; s->has_red = r; s->has_green = g; s->has_blue = b;
}

static phx_assay_calibration_t make_calibration(void) {
    phx_assay_calibration_t cal = {0};
    strncpy(cal.code, "CRP", sizeof(cal.code) - 1);
    strncpy(cal.unit, "mg/L", sizeof(cal.unit) - 1);
    cal.signal_type      = PHX_SIGNAL_TEST_DIV_BLANK;
    cal.signal_channel   = PHX_SIGNAL_CHANNEL_GREEN;
    cal.cutoff_mode      = PHX_CUTOFF_THRESHOLD;
    cal.cutoff_threshold = 1.5f;
    cal.low_boundary     = 0.25f;
    cal.range_count      = 3;
    cal.ranges[0] = (phx_range_t){ .high_boundary = 5.0f,  .result_code = 1, .is_normal = true,  .hide_concentration = false };
    cal.ranges[1] = (phx_range_t){ .high_boundary = 20.0f, .result_code = 2, .is_normal = false, .hide_concentration = false };
    cal.ranges[2] = (phx_range_t){ .high_boundary = 99.0f, .result_code = 3, .is_normal = false, .hide_concentration = true  };
    /* all four signal sets with distinct values + mixed has-flags */
    fill_set(&cal.channel_coeffs.test,      10.0f, true,  true,  true,  true);
    fill_set(&cal.channel_coeffs.control,   2000.0f, true, false, false, false);
    fill_set(&cal.channel_coeffs.div,       4000.0f, true, true,  false, false);
    fill_set(&cal.channel_coeffs.blank_div, 6000.0f, false, true, true,  true);
    return cal;
}

/* The static type registry still works (unchanged behaviour). */
static void test_registry_intact(void) {
    expect_true(phx_assay_count() > 0, "registry non-empty");
    const phx_assay_default_t *d = phx_assay_lookup_by_code("CRP");
    expect_true(d != NULL, "CRP present in registry");
}

static void test_pack_unpack_full_fidelity(void) {
    phx_assay_calibration_t cal = make_calibration();
    uint8_t buf[PHX_ASSAY_CAL_PACK_MAX];
    int n = phx_assay_calibration_pack(&cal, buf, (int)sizeof(buf));
    expect_true(n > 0, "pack returns size");

    phx_assay_calibration_t out;
    expect_true(phx_assay_calibration_unpack(buf, n, &out), "unpack ok");

    /* The strong guarantee: every byte round-trips (no half-structs). */
    expect_true(memcmp(&cal, &out, sizeof(cal)) == 0, "full struct round-trip identical");

    /* A few explicit spot checks for readability. */
    expect_true(strcmp(out.code, "CRP") == 0, "code round-trip");
    expect_true(out.signal_type == PHX_SIGNAL_TEST_DIV_BLANK, "signal_type round-trip");
    expect_true(out.signal_channel == PHX_SIGNAL_CHANNEL_GREEN, "signal_channel round-trip");
    expect_true(out.channel_coeffs.test.red.c == 112.0f, "test.red.c (base+100+2)");
    expect_true(out.channel_coeffs.blank_div.blue.a == 6300.0f, "blank_div.blue.a (base+300)");
    expect_true(out.channel_coeffs.blank_div.has_all == false &&
                out.channel_coeffs.blank_div.has_red == true, "blank_div has-flags round-trip");
    expect_true(out.range_count == 3 && out.ranges[2].hide_concentration, "ranges round-trip");
}

static void test_pack_guards(void) {
    phx_assay_calibration_t cal = make_calibration();
    uint8_t small[10];
    expect_true(phx_assay_calibration_pack(&cal, small, (int)sizeof(small)) == -1,
                "too-small cap -> -1");
    expect_true(phx_assay_calibration_pack(NULL, small, 10) == -1, "NULL cal -> -1");

    uint8_t buf[PHX_ASSAY_CAL_PACK_MAX];
    int n = phx_assay_calibration_pack(&cal, buf, (int)sizeof(buf));
    phx_assay_calibration_t out;
    expect_true(!phx_assay_calibration_unpack(buf, 5, &out), "truncated buffer -> false");
    buf[0] = 99;  /* wrong version */
    expect_true(!phx_assay_calibration_unpack(buf, n, &out), "wrong version -> false");
}

static void test_build_model(void) {
    phx_assay_calibration_t cal = make_calibration();
    phx_assay_model_t model;
    expect_true(phx_assay_build_model(&cal, &model), "build_model ok");
    expect_true(model.has_channel_coeffs, "model has channel coeffs");
    expect_true(model.signal_type == PHX_SIGNAL_TEST_DIV_BLANK, "model signal_type");
    expect_true(model.range_count == 3, "model ranges copied");
    /* full per-channel sets carried through */
    expect_true(memcmp(&model.channel_coeffs, &cal.channel_coeffs,
                       sizeof(cal.channel_coeffs)) == 0, "model channel_coeffs identical");
    /* scalar coeffs derived from each set's `all` */
    expect_true(memcmp(&model.test_coeff, &cal.channel_coeffs.test.all,
                       sizeof(phx_5pl_coeff_t)) == 0, "scalar test_coeff == test.all");
    expect_true(model.has_control_coeff == cal.channel_coeffs.control.has_all,
                "has_control_coeff from control.all");
    expect_true(!model.has_cal_correction, "cal_correction left absent");
    /* the built curve is usable */
    float y = phx_5pl_eval(&model.channel_coeffs.test.all, 10.0f);
    expect_true(isfinite(y), "built test curve evaluates finite");

    expect_true(!phx_assay_build_model(NULL, &model), "NULL cal -> false");
}

int main(void) {
    test_registry_intact();
    test_pack_unpack_full_fidelity();
    test_pack_guards();
    test_build_model();
    if (failures) {
        fprintf(stderr, "%d assay_catalog test(s) failed\n", failures);
        return 1;
    }
    puts("assay_catalog tests passed");
    return 0;
}
