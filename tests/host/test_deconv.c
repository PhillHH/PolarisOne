#include <math.h>
#include <stdio.h>
#include <string.h>

#include "phx_deconv.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

#define LEN 120
static float profile[LEN];

static void synth(const phx_gauss_comp_t *c, uint8_t n) {
    for (int x = 0; x < LEN; ++x) profile[x] = phx_deconv_eval(c, n, (float)x);
}

static void test_eval_and_reconstruct(void) {
    phx_gauss_comp_t c = { .amplitude = 100.0f, .center = 50.0f, .sigma = 5.0f };
    /* Peak at the centre equals the amplitude. */
    expect_true(fabsf(phx_deconv_eval(&c, 1, 50.0f) - 100.0f) < 1e-3f, "eval peak = amplitude");
    /* One sigma away: amp * exp(-0.5) ~ 60.65. */
    expect_true(fabsf(phx_deconv_eval(&c, 1, 55.0f) - 100.0f * expf(-0.5f)) < 1e-2f,
                "eval at 1 sigma");
    float buf[LEN];
    phx_deconv_reconstruct(&c, 1, buf, LEN);
    expect_true(fabsf(buf[50] - 100.0f) < 1e-3f, "reconstruct centre");
}

static void test_single_peak_recovery(void) {
    phx_gauss_comp_t truth = { .amplitude = 80.0f, .center = 60.0f, .sigma = 6.0f };
    synth(&truth, 1);

    phx_gauss_comp_t init = { .amplitude = 50.0f, .center = 55.0f, .sigma = 10.0f };
    phx_deconv_result_t res;
    phx_deconv_config_t cfg = phx_deconv_config_default();
    bool ok = phx_deconv_fit(profile, LEN, &init, 1, &cfg, &res);
    expect_true(ok, "single fit ok");
    expect_true(res.r_squared > 0.98f, "single fit R^2 > 0.98");
    expect_true(fabsf(res.comp[0].center - 60.0f) < 2.0f, "single centre recovered");
}

static void test_overlapping_peaks_separated(void) {
    /* Two overlapping lines a few sigma apart — the case a single-minimum
     * finder bungles. */
    phx_gauss_comp_t truth[2] = {
        { .amplitude = 90.0f, .center = 45.0f, .sigma = 6.0f },
        { .amplitude = 60.0f, .center = 68.0f, .sigma = 7.0f },
    };
    synth(truth, 2);

    phx_gauss_comp_t init[2] = {
        { .amplitude = 70.0f, .center = 42.0f, .sigma = 8.0f },
        { .amplitude = 70.0f, .center = 72.0f, .sigma = 8.0f },
    };
    phx_deconv_config_t cfg = phx_deconv_config_default();
    cfg.max_iter = 12000;
    phx_deconv_result_t res;
    bool ok = phx_deconv_fit(profile, LEN, init, 2, &cfg, &res);
    expect_true(ok, "overlap fit ok");
    expect_true(res.r_squared > 0.97f, "overlap fit R^2 > 0.97");

    /* Components may come back in either order — match by nearest centre. */
    float c0 = res.comp[0].center, c1 = res.comp[1].center;
    float lo = (c0 < c1) ? c0 : c1;
    float hi = (c0 < c1) ? c1 : c0;
    expect_true(fabsf(lo - 45.0f) < 3.0f, "left centre recovered");
    expect_true(fabsf(hi - 68.0f) < 3.0f, "right centre recovered");
}

static void test_determinism(void) {
    phx_gauss_comp_t truth = { .amplitude = 70.0f, .center = 50.0f, .sigma = 5.0f };
    synth(&truth, 1);
    phx_gauss_comp_t init = { .amplitude = 40.0f, .center = 48.0f, .sigma = 9.0f };
    phx_deconv_config_t cfg = phx_deconv_config_default();
    cfg.seed = 42;

    phx_deconv_result_t a, b;
    phx_deconv_fit(profile, LEN, &init, 1, &cfg, &a);
    phx_deconv_fit(profile, LEN, &init, 1, &cfg, &b);
    expect_true(a.comp[0].center == b.comp[0].center &&
                a.comp[0].amplitude == b.comp[0].amplitude &&
                a.comp[0].sigma == b.comp[0].sigma,
                "same seed -> identical fit");
}

static void test_guards(void) {
    phx_gauss_comp_t init = { .amplitude = 1.0f, .center = 1.0f, .sigma = 1.0f };
    phx_deconv_result_t res;
    expect_true(!phx_deconv_fit(NULL, LEN, &init, 1, NULL, &res), "null profile rejected");
    expect_true(!phx_deconv_fit(profile, LEN, &init, 0, NULL, &res), "zero components rejected");
    expect_true(!phx_deconv_fit(profile, LEN, &init,
                                PHX_DECONV_MAX_COMPONENTS + 1, NULL, &res),
                "too many components rejected");
    expect_true(!phx_deconv_fit(profile, 2, &init, 1, NULL, &res), "too-short profile rejected");
}

int main(void) {
    test_eval_and_reconstruct();
    test_single_peak_recovery();
    test_overlapping_peaks_separated();
    test_determinism();
    test_guards();
    if (failures) {
        fprintf(stderr, "%d deconvolution test(s) failed\n", failures);
        return 1;
    }
    puts("deconvolution tests passed");
    return 0;
}
