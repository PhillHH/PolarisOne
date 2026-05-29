#include <math.h>
#include <stdio.h>
#include <string.h>

#include "phx_linear_quant.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}
static void expect_near(float a, float b, float tol, const char *name) {
    if (fabsf(a - b) > tol) {
        fprintf(stderr, "FAIL: %s (%.5f vs %.5f)\n", name, a, b);
        failures++;
    }
}

static void test_basic_fit(void) {
    /* low (y=10 -> x=0), high (y=110 -> x=100): slope 1, offset -10 */
    phx_linear_cal_t c = phx_linear_fit_2point((phx_linear_anchor_t){10.0f, 0.0f},
                                               (phx_linear_anchor_t){110.0f, 100.0f});
    expect_true(c.valid, "fit valid");
    expect_near(c.slope, 1.0f, 1e-5f, "slope 1");
    expect_near(c.offset, -10.0f, 1e-5f, "offset -10");
    expect_near(phx_linear_apply(&c, 60.0f), 50.0f, 1e-4f, "apply 60 -> 50");
    expect_near(phx_linear_apply(&c, 10.0f), 0.0f, 1e-4f, "apply at low anchor -> 0");
    expect_near(phx_linear_apply(&c, 5.0f), 0.0f, 1e-4f, "below low -> clamped 0");
}

static void test_inverted_curve(void) {
    /* decreasing signal with concentration: low(y=100->x=0), high(y=20->x=50) */
    phx_linear_cal_t c = phx_linear_fit_2point((phx_linear_anchor_t){100.0f, 0.0f},
                                               (phx_linear_anchor_t){20.0f, 50.0f});
    expect_true(c.valid, "inverted fit valid");
    expect_near(c.slope, -0.625f, 1e-5f, "inverted slope");
    expect_near(phx_linear_apply(&c, 60.0f), 25.0f, 1e-3f, "inverted apply 60 -> 25");
}

static void test_guards(void) {
    /* equal signals -> undefined slope */
    phx_linear_cal_t c = phx_linear_fit_2point((phx_linear_anchor_t){50.0f, 0.0f},
                                               (phx_linear_anchor_t){50.0f, 100.0f});
    expect_true(!c.valid, "equal anchors -> invalid");
    expect_true(phx_linear_apply(&c, 50.0f) == -1.0f, "apply invalid cal -> -1");

    c = phx_linear_fit_2point((phx_linear_anchor_t){NAN, 0.0f},
                              (phx_linear_anchor_t){110.0f, 100.0f});
    expect_true(!c.valid, "NaN anchor -> invalid");

    /* valid cal but non-finite input */
    phx_linear_cal_t ok = phx_linear_fit_2point((phx_linear_anchor_t){10.0f, 0.0f},
                                                (phx_linear_anchor_t){110.0f, 100.0f});
    expect_true(phx_linear_apply(&ok, INFINITY) == -1.0f, "Inf input -> -1");
    expect_true(phx_linear_apply(NULL, 50.0f) == -1.0f, "NULL cal -> -1");
}

static void test_mode_str(void) {
    expect_true(strcmp(phx_quant_mode_str(PHX_QUANT_MODE_5PL_RAW), "5pl_raw") == 0, "mode 5pl_raw");
    expect_true(strcmp(phx_quant_mode_str(PHX_QUANT_MODE_LINEAR_2POINT), "linear_2point") == 0,
                "mode linear_2point");
    expect_true(strcmp(phx_quant_mode_str(PHX_QUANT_MODE_5PL_ADAPTIVE), "5pl_adaptive") == 0,
                "mode 5pl_adaptive");
}

int main(void) {
    test_basic_fit();
    test_inverted_curve();
    test_guards();
    test_mode_str();
    if (failures) {
        fprintf(stderr, "%d linear_quant test(s) failed\n", failures);
        return 1;
    }
    puts("linear_quant tests passed");
    return 0;
}
