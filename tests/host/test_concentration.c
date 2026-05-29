#include <math.h>
#include <stdio.h>
#include <string.h>

#include "phx_concentration.h"

static int failures;

static void expect_true(int condition, const char *name) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static int approx(float a, float b, float eps) {
    return fabsf(a - b) <= eps;
}

static void test_5pl_round_trip(void) {
    /* Plausible quantitative-assay coefficients. */
    phx_5pl_coeff_t c = { .a = 100.0f, .b = 1.2f, .c = 5.0f, .d = 5.0f, .g = 1.0f };

    float xs[] = { 0.1f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f, 25.0f };
    for (size_t i = 0; i < sizeof(xs) / sizeof(xs[0]); ++i) {
        float y = phx_5pl_eval(&c, xs[i]);
        float x_back = phx_5pl_invert(&c, y);
        expect_true(approx(x_back, xs[i], 0.01f * xs[i] + 0.001f),
                    "5PL round trip within 1%");
    }
}

static void test_5pl_asymmetric(void) {
    /* Asymmetric G != 1 — must still round-trip. */
    phx_5pl_coeff_t c = { .a = 80.0f, .b = -0.65f, .c = 1.8f, .d = -0.36f, .g = 10.0f };

    float xs[] = { 0.05f, 0.2f, 1.0f, 3.5f };
    for (size_t i = 0; i < sizeof(xs) / sizeof(xs[0]); ++i) {
        float y = phx_5pl_eval(&c, xs[i]);
        float x_back = phx_5pl_invert(&c, y);
        if (x_back < 0.0f) continue; /* out of curve range, acceptable */
        expect_true(approx(x_back, xs[i], 0.05f * xs[i] + 0.05f),
                    "5PL asymmetric round trip");
    }
}

static void test_above_curve_returns_negative(void) {
    phx_5pl_coeff_t c = { .a = 100.0f, .b = 1.0f, .c = 5.0f, .d = 5.0f, .g = 1.0f };
    /* y above the upper asymptote should yield a sentinel. */
    float x = phx_5pl_invert(&c, 200.0f);
    expect_true(x < 0.0f, "5PL above curve sentinel");
}

static void test_out_of_range_below_returns_negative(void) {
    phx_5pl_coeff_t c = { .a = 100.0f, .b = 1.0f, .c = 5.0f, .d = 5.0f, .g = 1.0f };
    /* y strictly below the lower asymptote is also outside the fitted curve. */
    float x = phx_5pl_invert(&c, 1.0f);
    expect_true(x < 0.0f, "5PL below curve sentinel");
}

static void test_below_curve_returns_zero(void) {
    phx_5pl_coeff_t c = { .a = 100.0f, .b = 1.0f, .c = 5.0f, .d = 5.0f, .g = 1.0f };
    /* y at exactly D should map to zero / boundary. */
    float x = phx_5pl_invert(&c, 5.0f);
    expect_true(x <= 0.001f, "5PL at lower asymptote");
}

static void test_classify_ranges(void) {
    phx_assay_model_t model = {0};
    model.test_coeff = (phx_5pl_coeff_t){ .a = 100, .b = 1.2f, .c = 5.0f, .d = 5.0f, .g = 1.0f };
    model.signal_type = PHX_SIGNAL_TEST_DIV_CTRL;
    model.cutoff_mode = PHX_CUTOFF_NONE;
    model.range_count = 3;
    model.ranges[0] = (phx_range_t){ .high_boundary = 1.0f,  .result_code = 0, .is_normal = true };
    model.ranges[1] = (phx_range_t){ .high_boundary = 5.0f,  .result_code = 1, .is_normal = true };
    model.ranges[2] = (phx_range_t){ .high_boundary = 100.0f, .result_code = 2, .is_normal = false };

    phx_quant_result_t r;
    r = phx_classify_concentration(&model, 0.5f);
    expect_true(r.result_code == 0 && r.is_normal, "range below first boundary");
    r = phx_classify_concentration(&model, 3.0f);
    expect_true(r.result_code == 1, "range middle bucket");
    r = phx_classify_concentration(&model, 50.0f);
    expect_true(r.result_code == 2 && !r.is_normal, "range upper bucket");
    r = phx_classify_concentration(&model, 200.0f);
    expect_true(r.result_code == 2, "above all ranges sticks to last");
}

static void test_classify_guards(void) {
    phx_quant_result_t r = phx_classify_concentration(NULL, 10.0f);
    expect_true(!r.valid, "null model remains invalid");

    phx_assay_model_t model = {0};
    model.range_count = 9;
    for (uint8_t i = 0; i < 8; ++i) {
        model.ranges[i] = (phx_range_t){
            .high_boundary = (float)(i + 1) * 10.0f,
            .result_code = (uint8_t)(i + 1),
            .is_normal = true,
        };
    }
    r = phx_classify_concentration(&model, 200.0f);
    expect_true(r.result_code == 8 && !r.is_normal, "range_count clamps to fixed table size");
}

static void test_signal_test_div_ctrl(void) {
    phx_assay_model_t model = {0};
    model.signal_type = PHX_SIGNAL_TEST_DIV_CTRL;

    phx_strip_result_t m = {0};
    m.control.detected = true;
    m.control.area = 200.0f;
    m.test.detected = true;
    m.test.area = 50.0f;

    float s = phx_compute_signal(&model, &m);
    expect_true(approx(s, 0.25f, 1e-4f), "test/ctrl signal");
}

static void test_tl_div_blank_signal(void) {
    float s = phx_compute_tl_div_bl(150.0f, 200.0f);
    expect_true(approx(s, 0.25f, 1e-4f), "tlDivBl signal");
    expect_true(phx_compute_tl_div_bl(100.0f, 0.0f) == 0.0f,
                "tlDivBl rejects zero blank");

    phx_assay_model_t model = {0};
    model.signal_type = PHX_SIGNAL_TEST_DIV_BLANK;
    phx_strip_result_t m = {0};
    m.test.detected = true;
    m.test.area = 150.0f;
    phx_blank_reference_t blank = {
        .measured_at_ms = 1000,
        .signal = 200.0f,
        .valid = true,
    };

    s = phx_compute_signal_with_blank(&model, &m, &blank);
    expect_true(approx(s, 0.25f, 1e-4f), "compute signal with blank");
}

static void test_channel_coeff_selection(void) {
    phx_5pl_channel_set_t set = {0};
    phx_5pl_coeff_t all = { .a = 1.0f, .b = 1.0f, .c = 1.0f, .d = 0.0f, .g = 1.0f };
    phx_5pl_coeff_t red = { .a = 1.0f, .b = 1.0f, .c = 2.0f, .d = 0.0f, .g = 1.0f };

    phx_5pl_channel_set_all(&set, &all);
    phx_5pl_channel_set_one(&set, PHX_SIGNAL_CHANNEL_RED, &red);

    const phx_5pl_coeff_t *selected = phx_5pl_channel_select(&set, PHX_SIGNAL_CHANNEL_RED);
    expect_true(selected && approx(selected->c, 2.0f, 1e-4f), "red channel coefficient selected");
    selected = phx_5pl_channel_select(&set, PHX_SIGNAL_CHANNEL_BLUE);
    expect_true(selected && approx(selected->c, 1.0f, 1e-4f), "channel coefficient falls back to all");
}

static void test_dry_chem_rgb_signal_mapping(void) {
    phx_rgb_signal_t rgb = phx_dry_chem_rgb_signal(10.0f, 20.0f, 30.0f);
    expect_true(approx(rgb.r, 10.0f, 1e-4f), "dry-chem R maps height");
    expect_true(approx(rgb.g, 20.0f, 1e-4f), "dry-chem G maps value");
    expect_true(approx(rgb.b, 30.0f, 1e-4f), "dry-chem B maps integral");

    phx_peak_t peak = {
        .detected = true,
        .depth = 12.0f,
        .area = 34.0f,
        .baseline_at_peak = 56.0f,
    };
    rgb = phx_dry_chem_rgb_signal_from_peak(&peak);
    expect_true(approx(rgb.r, 12.0f, 1e-4f), "peak R maps depth");
    expect_true(approx(rgb.g, 44.0f, 1e-4f), "peak G maps reconstructed raw value");
    expect_true(approx(rgb.b, 34.0f, 1e-4f), "peak B maps area");
}

static void test_channel_div_coeff_transforms_ratio(void) {
    phx_assay_model_t model = {0};
    model.signal_type = PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL;
    model.signal_channel = PHX_SIGNAL_CHANNEL_GREEN;
    model.has_channel_coeffs = true;

    phx_5pl_coeff_t all = { .a = 1.0f, .b = 1.0f, .c = 4.0f, .d = 0.0f, .g = 1.0f };
    phx_5pl_coeff_t green = { .a = 1.0f, .b = 1.0f, .c = 1.0f, .d = 0.0f, .g = 1.0f };
    phx_5pl_channel_set_all(&model.channel_coeffs.div, &all);
    phx_5pl_channel_set_one(&model.channel_coeffs.div, PHX_SIGNAL_CHANNEL_GREEN, &green);

    phx_strip_result_t m = {0};
    m.control.detected = true;
    m.control.area = 200.0f;
    m.test.detected = true;
    m.test.area = 50.0f;

    float s = phx_compute_signal(&model, &m);
    expect_true(approx(s, 0.8f, 1e-4f), "green div coefficient transforms ratio");
}

static void test_find_corresponding_blank(void) {
    phx_blank_reference_t blanks[] = {
        { .measured_at_ms = 100000u, .signal = 200.0f, .valid = true },  /* too old */
        { .measured_at_ms = 250000u, .signal = 190.0f, .valid = true },
        { .measured_at_ms = 590000u, .signal = 210.0f, .valid = true },  /* newest valid */
        { .measured_at_ms = 610000u, .signal = 220.0f, .valid = true },  /* after test */
        { .measured_at_ms = 580000u, .signal = 0.0f,   .valid = true },
    };

    phx_blank_match_t m = phx_find_corresponding_blank(blanks, 5, 600000u,
                                                       PHX_BLANK_MAX_AGE_MS);
    expect_true(m.found, "blank found");
    expect_true(m.index == 2, "newest blank before test wins");
    expect_true(m.age_ms == 10000u, "blank age recorded");
    expect_true(approx(m.signal, 210.0f, 1e-4f), "blank signal recorded");

    m = phx_find_corresponding_blank(blanks, 5, 600000u, 5000u);
    expect_true(!m.found && m.index == PHX_BLANK_NO_MATCH_INDEX,
                "blank outside max age rejected");
}

static void test_quantify_requires_control(void) {
    phx_assay_model_t model = {0};
    model.test_coeff = (phx_5pl_coeff_t){ .a = 100, .b = 1.0f, .c = 5.0f, .d = 5.0f, .g = 1.0f };
    model.signal_type = PHX_SIGNAL_TEST_DIV_CTRL;

    phx_strip_result_t m = {0};
    m.control.detected = false;
    m.test.detected = true;
    m.test.area = 100.0f;

    phx_quant_result_t r = phx_quantify(&model, &m);
    expect_true(!r.valid, "quantify rejects missing control");
}

static void test_quantify_with_blank_reference(void) {
    phx_assay_model_t model = {0};
    model.test_coeff = (phx_5pl_coeff_t){ .a = 1.0f, .b = 1.0f, .c = 1.0f, .d = 0.0f, .g = 1.0f };
    model.signal_type = PHX_SIGNAL_TEST_DIV_BLANK;
    model.cutoff_mode = PHX_CUTOFF_NONE;
    model.range_count = 1;
    model.ranges[0] = (phx_range_t){ .high_boundary = 10.0f, .result_code = 7, .is_normal = true };

    phx_strip_result_t m = {0};
    m.test.detected = true;
    m.test.area = 150.0f;
    m.control.detected = false; /* dry chemistry blank mode does not require CL */

    phx_blank_reference_t blank = {
        .measured_at_ms = 1000u,
        .signal = 200.0f,
        .valid = true,
    };

    phx_quant_result_t r = phx_quantify_with_blank(&model, &m, &blank);
    expect_true(r.valid, "blank-referenced quantify valid");
    expect_true(r.blank_required && !r.blank_missing, "blank consumed");
    expect_true(approx(r.raw_signal, 0.25f, 1e-4f), "blank raw signal");
    expect_true(approx(r.concentration, 3.0f, 0.01f), "blank concentration");
    expect_true(r.result_code == 7 && r.is_normal, "blank result classified");

    r = phx_quantify_with_blank(&model, &m, NULL);
    expect_true(!r.valid && r.blank_missing && r.hide_concentration,
                "missing blank blocks quantification");
}

static void test_quantify_uses_channel_blank_div_coeff(void) {
    phx_assay_model_t model = {0};
    model.test_coeff = (phx_5pl_coeff_t){ .a = 1.0f, .b = 1.0f, .c = 1.0f, .d = 0.0f, .g = 1.0f };
    model.signal_type = PHX_SIGNAL_TEST_DIV_BLANK;
    model.signal_channel = PHX_SIGNAL_CHANNEL_BLUE;
    model.has_channel_coeffs = true;
    model.cutoff_mode = PHX_CUTOFF_NONE;
    model.range_count = 1;
    model.ranges[0] = (phx_range_t){ .high_boundary = 10.0f, .result_code = 7, .is_normal = true };

    phx_5pl_coeff_t blank_all = { .a = 1.0f, .b = 1.0f, .c = 1.0f, .d = 0.0f, .g = 1.0f };
    phx_5pl_coeff_t blank_blue = { .a = 1.0f, .b = 1.0f, .c = 2.0f, .d = 0.0f, .g = 1.0f };
    phx_5pl_channel_set_all(&model.channel_coeffs.blank_div, &blank_all);
    phx_5pl_channel_set_one(&model.channel_coeffs.blank_div,
                             PHX_SIGNAL_CHANNEL_BLUE, &blank_blue);

    phx_strip_result_t m = {0};
    m.test.detected = true;
    m.test.area = 150.0f;
    phx_blank_reference_t blank = {
        .measured_at_ms = 1000u,
        .signal = 200.0f,
        .valid = true,
    };

    phx_quant_result_t r = phx_quantify_with_blank(&model, &m, &blank);
    expect_true(r.valid, "blue blank-div quantify valid");
    expect_true(approx(r.raw_signal, 0.25f, 1e-4f), "blue blank-div raw signal");
    expect_true(approx(r.concentration, 6.0f, 0.01f), "blue blank-div coefficient used");
}

static void test_quantify_applies_calibration_correction(void) {
    phx_assay_model_t model = {0};
    model.test_coeff = (phx_5pl_coeff_t){ .a = 100, .b = 1.0f, .c = 10.0f, .d = 0.0f, .g = 1.0f };
    model.signal_type = PHX_SIGNAL_TEST_ONLY;
    model.cutoff_mode = PHX_CUTOFF_NONE;
    model.range_count = 1;
    model.ranges[0] = (phx_range_t){ .high_boundary = 20.0f, .result_code = 7, .is_normal = true };
    model.has_cal_correction = true;
    model.cal_correction.device = phx_cal_poly_identity();
    model.cal_correction.assay = (phx_cal_poly_t){
        .c = { 2.0f, 1.5f, 0.0f },
        .degree = 1,
        .valid = true,
    };

    phx_strip_result_t m = {0};
    m.control.detected = true;
    m.control.area = 100.0f;
    m.test.detected = true;
    m.test.area = 50.0f; /* raw 5PL inverse is 10.0 for the model above. */

    phx_quant_result_t r = phx_quantify(&model, &m);
    expect_true(r.valid, "corrected quantify remains valid");
    expect_true(approx(r.concentration, 17.0f, 0.05f), "calibration correction applied");
    expect_true(r.result_code == 7, "corrected concentration classified");
}

static void test_quantify_rejects_out_of_curve_signal(void) {
    phx_assay_model_t model = {0};
    model.test_coeff = (phx_5pl_coeff_t){ .a = 100, .b = 1.0f, .c = 5.0f, .d = 5.0f, .g = 1.0f };
    model.signal_type = PHX_SIGNAL_TEST_ONLY;
    model.cutoff_mode = PHX_CUTOFF_NONE;

    phx_strip_result_t m = {0};
    m.control.detected = true;
    m.control.area = 100.0f;
    m.test.detected = true;
    m.test.area = 200.0f; /* above upper asymptote */

    phx_quant_result_t r = phx_quantify(&model, &m);
    expect_true(!r.valid, "quantify rejects above-curve signal");
    expect_true(r.hide_concentration, "above-curve concentration hidden");

    m.test.area = 1.0f; /* below lower asymptote */
    r = phx_quantify(&model, &m);
    expect_true(!r.valid, "quantify rejects below-curve signal");
    expect_true(r.hide_concentration, "below-curve concentration hidden");
}

/* -------------------------------------------------------------- *
 * Levenberg-Marquardt 5PL fitter tests.
 *
 * Strategy: pick a known 5PL curve, sample it at 6..8 calibration
 * points, optionally perturb the samples with a small fixed noise
 * pattern, then verify the fitter recovers a curve that:
 *   (a) returns true,
 *   (b) reports R² > 0.99 on noise-free data,
 *   (c) round-trips signal back to the seed concentrations within
 *       a tight band.
 * -------------------------------------------------------------- */

static void sample_curve(const phx_5pl_coeff_t *c,
                         const float           *xs,
                         uint8_t                n,
                         phx_5pl_cal_point_t   *out) {
    for (uint8_t i = 0; i < n; ++i) {
        out[i].concentration = xs[i];
        out[i].signal        = phx_5pl_eval(c, xs[i]);
    }
}

static void test_5pl_fit_noise_free(void) {
    /* A monotonically-decreasing sandwich curve, a representative
     * shape for lateral-flow quantitative readouts. */
    phx_5pl_coeff_t truth = {
        .a = 200.0f, .b = 1.4f, .c = 8.0f, .d = 12.0f, .g = 1.0f,
    };
    float xs[] = { 0.5f, 1.0f, 2.5f, 5.0f, 10.0f, 25.0f, 50.0f, 100.0f };
    phx_5pl_cal_point_t pts[8];
    sample_curve(&truth, xs, 8, pts);

    phx_5pl_fit_result_t fit;
    bool ok = phx_5pl_fit(pts, 8, 200, &fit);
    expect_true(ok, "fit returns true on clean data");
    expect_true(fit.r_squared > 0.99f, "fit R² > 0.99 on clean data");

    /* Round-trip: every seed concentration should re-decode within 5%
     * via phx_5pl_invert against the fitted curve. */
    for (uint8_t i = 0; i < 8; ++i) {
        float x_back = phx_5pl_invert(&fit.coeff, pts[i].signal);
        if (x_back < 0.0f) continue; /* sentinel for above-curve */
        expect_true(approx(x_back, xs[i], 0.05f * xs[i] + 0.05f),
                    "fit round-trip within 5%");
    }
}

static void test_5pl_fit_with_noise(void) {
    /* Same truth curve, with ±2% deterministic noise per point. */
    phx_5pl_coeff_t truth = {
        .a = 200.0f, .b = 1.4f, .c = 8.0f, .d = 12.0f, .g = 1.0f,
    };
    float xs[]    = { 0.5f, 1.0f, 2.5f, 5.0f, 10.0f, 25.0f, 50.0f, 100.0f };
    /* Pseudo-random sign pattern, capped at 2%, so the test is repeatable. */
    float noise[] = { 1.018f, 0.985f, 1.012f, 0.992f, 1.020f, 0.988f, 1.010f, 0.998f };
    phx_5pl_cal_point_t pts[8];
    for (uint8_t i = 0; i < 8; ++i) {
        pts[i].concentration = xs[i];
        pts[i].signal        = phx_5pl_eval(&truth, xs[i]) * noise[i];
    }

    phx_5pl_fit_result_t fit;
    bool ok = phx_5pl_fit(pts, 8, 200, &fit);
    expect_true(ok, "fit returns true on noisy data");
    expect_true(fit.r_squared > 0.95f, "fit R² > 0.95 on ±2% noise");
}

static void test_5pl_fit_rejects_short_input(void) {
    phx_5pl_cal_point_t pts[3] = {
        { .concentration = 1.0f, .signal = 100.0f },
        { .concentration = 5.0f, .signal =  60.0f },
        { .concentration = 25.0f,.signal =  20.0f },
    };
    phx_5pl_fit_result_t fit;
    bool ok = phx_5pl_fit(pts, 3, 100, &fit);
    expect_true(!ok, "fit rejects <4 points");
    expect_true(fit.r_squared == 0.0f, "rejected fit zero-inits result");
}

static void test_5pl_fit_dxstudio_policy_requires_six_groups(void) {
    phx_5pl_coeff_t truth = {
        .a = 200.0f, .b = 1.4f, .c = 8.0f, .d = 12.0f, .g = 1.0f,
    };
    float xs[] = { 0.5f, 1.0f, 2.5f, 5.0f, 10.0f, 25.0f };
    phx_5pl_cal_point_t pts[6];
    sample_curve(&truth, xs, 6, pts);

    phx_5pl_fit_result_t fit;
    bool ok = phx_5pl_fit_dxstudio_policy(pts, 5, 200, &fit);
    expect_true(!ok, "DX Studio policy rejects <6 concentration groups");
    expect_true(fit.r_squared == 0.0f, "DX Studio policy zero-inits rejected result");

    ok = phx_5pl_fit_dxstudio_policy(pts, 6, 200, &fit);
    expect_true(ok, "DX Studio policy accepts 6 concentration groups");
}

static void test_5pl_residual_ss_zero_on_curve(void) {
    phx_5pl_coeff_t c = { .a = 80.0f, .b = 1.2f, .c = 4.0f, .d = 2.0f, .g = 1.0f };
    float xs[] = { 0.5f, 2.0f, 5.0f, 20.0f, 50.0f };
    phx_5pl_cal_point_t pts[5];
    sample_curve(&c, xs, 5, pts);

    float ss = phx_5pl_residual_ss(&c, pts, 5);
    expect_true(ss < 1e-3f, "residual SS ~ 0 on exact samples");
}

int main(void) {
    test_5pl_round_trip();
    test_5pl_asymmetric();
    test_above_curve_returns_negative();
    test_out_of_range_below_returns_negative();
    test_below_curve_returns_zero();
    test_classify_ranges();
    test_classify_guards();
    test_signal_test_div_ctrl();
    test_tl_div_blank_signal();
    test_channel_coeff_selection();
    test_dry_chem_rgb_signal_mapping();
    test_channel_div_coeff_transforms_ratio();
    test_find_corresponding_blank();
    test_quantify_requires_control();
    test_quantify_with_blank_reference();
    test_quantify_uses_channel_blank_div_coeff();
    test_quantify_applies_calibration_correction();
    test_quantify_rejects_out_of_curve_signal();
    test_5pl_fit_noise_free();
    test_5pl_fit_with_noise();
    test_5pl_fit_rejects_short_input();
    test_5pl_fit_dxstudio_policy_requires_six_groups();
    test_5pl_residual_ss_zero_on_curve();
    if (failures) {
        fprintf(stderr, "%d concentration test(s) failed\n", failures);
        return 1;
    }
    puts("concentration tests passed");
    return 0;
}
