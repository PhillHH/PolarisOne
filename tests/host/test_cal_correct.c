#include <math.h>
#include <stdio.h>

#include "phx_cal_correct.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}
static int approx(float a, float b, float eps) { return fabsf(a - b) <= eps; }

static void test_identity_and_eval(void) {
    phx_cal_poly_t id = phx_cal_poly_identity();
    expect_true(approx(phx_cal_poly_eval(&id, 7.5f), 7.5f, 1e-5f), "identity passes through");

    phx_cal_poly_t p = {0};
    p.c[0] = 1.0f; p.c[1] = 2.0f; p.c[2] = 3.0f; p.degree = 2; p.valid = true;
    /* 1 + 2*2 + 3*4 = 17 */
    expect_true(approx(phx_cal_poly_eval(&p, 2.0f), 17.0f, 1e-4f), "quadratic eval");

    phx_cal_poly_t invalid = {0};  /* valid == false */
    expect_true(approx(phx_cal_poly_eval(&invalid, 9.0f), 9.0f, 1e-5f),
                "invalid poly acts as identity");
}

static void test_linear_fit_recovers_known(void) {
    /* expected_x = 1.5 * raw - 2  -> fit must recover slope 1.5, intercept -2 */
    phx_cal_valid_point_t pts[5];
    for (int i = 0; i < 5; ++i) {
        float raw = (float)(i + 1) * 4.0f;       /* 4,8,12,16,20 */
        pts[i].raw_x = raw;
        pts[i].expected_x = 1.5f * raw - 2.0f;
    }
    phx_cal_poly_t fit;
    bool ok = phx_cal_fit(pts, 5, 1, &fit);
    expect_true(ok && fit.valid, "linear fit succeeds");
    expect_true(approx(fit.c[0], -2.0f, 1e-2f), "linear intercept recovered");
    expect_true(approx(fit.c[1],  1.5f, 1e-3f), "linear slope recovered");

    /* Apply: a raw of 10 should map to 13. */
    expect_true(approx(phx_cal_poly_eval(&fit, 10.0f), 13.0f, 2e-2f), "linear apply");
}

static void test_quadratic_fit_recovers_known(void) {
    /* expected = 0.5*raw^2 - raw + 3 */
    phx_cal_valid_point_t pts[6];
    for (int i = 0; i < 6; ++i) {
        float raw = (float)i * 2.0f + 1.0f;       /* 1,3,5,7,9,11 */
        pts[i].raw_x = raw;
        pts[i].expected_x = 0.5f * raw * raw - raw + 3.0f;
    }
    phx_cal_poly_t fit;
    bool ok = phx_cal_fit(pts, 6, 2, &fit);
    expect_true(ok && fit.valid, "quadratic fit succeeds");
    expect_true(approx(fit.c[2], 0.5f, 1e-2f), "quadratic c2 recovered");
    expect_true(approx(fit.c[1], -1.0f, 5e-2f), "quadratic c1 recovered");
    expect_true(approx(fit.c[0], 3.0f, 1e-1f), "quadratic c0 recovered");
}

static void test_fit_rejects_bad_input(void) {
    phx_cal_valid_point_t pts[2] = { {1, 1}, {2, 2} };
    phx_cal_poly_t fit;
    expect_true(!phx_cal_fit(pts, 2, 2, &fit), "degree 2 needs >=3 points");
    expect_true(!phx_cal_fit(NULL, 5, 1, &fit), "null points rejected");

    /* All raw_x identical -> singular normal equations -> false. */
    phx_cal_valid_point_t same[4] = { {5, 1}, {5, 2}, {5, 3}, {5, 4} };
    expect_true(!phx_cal_fit(same, 4, 1, &fit), "degenerate x rejected");
}

static void test_two_stage_chain(void) {
    phx_cal_correction_t corr = {0};
    /* Stage 1: device gain 1.1, offset +0.5 -> X1 = 1.1*x + 0.5 */
    corr.device.c[0] = 0.5f; corr.device.c[1] = 1.1f; corr.device.degree = 1;
    corr.device.valid = true;

    /* Stage 2: assay correction X2 = X1 - 1 (slope 1, intercept -1). */
    corr.assay.c[0] = -1.0f; corr.assay.c[1] = 1.0f; corr.assay.degree = 1;
    corr.assay.valid = true;

    /* x_raw = 10 -> X1 = 11.5 -> X2 = 10.5 */
    expect_true(approx(phx_cal_apply(&corr, 10.0f), 10.5f, 1e-3f), "two-stage chain");

    /* Absent device stage passes through to assay only. */
    phx_cal_correction_t corr2 = {0};
    corr2.assay = corr.assay;       /* device invalid -> identity */
    expect_true(approx(phx_cal_apply(&corr2, 10.0f), 9.0f, 1e-3f),
                "absent device stage = identity");
}

static void test_build_assay_stage_helper(void) {
    phx_cal_correction_t corr = {0};
    /* Build the assay stage from points where expected = 2*raw. */
    phx_cal_valid_point_t pts[4] = { {1,2}, {2,4}, {3,6}, {4,8} };
    bool ok = phx_cal_build_assay_stage(&corr, pts, 4, 1);
    expect_true(ok && corr.assay.valid, "build assay stage succeeds");
    /* device stage still absent -> chain is just assay: raw 5 -> 10. */
    expect_true(approx(phx_cal_apply(&corr, 5.0f), 10.0f, 2e-2f),
                "built assay stage applies (x2 doubling)");
}

int main(void) {
    test_identity_and_eval();
    test_linear_fit_recovers_known();
    test_quadratic_fit_recovers_known();
    test_fit_rejects_bad_input();
    test_two_stage_chain();
    test_build_assay_stage_helper();
    if (failures) {
        fprintf(stderr, "%d calibration-correction test(s) failed\n", failures);
        return 1;
    }
    puts("calibration-correction tests passed");
    return 0;
}
