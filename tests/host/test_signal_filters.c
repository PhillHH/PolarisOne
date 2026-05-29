#include <math.h>
#include <stdio.h>
#include <string.h>

#include "phx_signal_filters.h"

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

static void test_smooth_moving_average_known(void) {
    /* Impulse on a zero background, kernel 3. The centre averages
     * (0 + 30 + 0)/3 = 10; the immediate neighbours also see the 30. */
    float p[5] = {0, 0, 30, 0, 0};
    phx_smooth_modal(p, 5, 3, PHX_SMOOTH_MOVING_AVERAGE);
    expect_true(approx(p[2], 10.0f, 1e-4f), "MA centre = 10");
    expect_true(approx(p[1], 10.0f, 1e-4f), "MA left neighbour = 10");
    expect_true(approx(p[3], 10.0f, 1e-4f), "MA right neighbour = 10");
}

static void test_gaussian_preserves_peak_better(void) {
    /* Same impulse processed two ways with the same window. The Gaussian
     * weights the centre most, so it retains more of the peak amplitude
     * than a flat box average — the whole point of using it. */
    float g[11], m[11];
    for (int i = 0; i < 11; ++i) { g[i] = m[i] = 0.0f; }
    g[5] = m[5] = 100.0f;

    phx_smooth_modal(g, 11, 5, PHX_SMOOTH_GAUSSIAN);
    phx_smooth_modal(m, 11, 5, PHX_SMOOTH_MOVING_AVERAGE);

    expect_true(g[5] > m[5], "Gaussian retains more peak height than MA");
    expect_true(g[5] > 40.0f, "Gaussian centre keeps a large fraction");
    expect_true(approx(m[5], 20.0f, 1e-3f), "MA centre = 100/5 = 20");
}

static void test_gaussian_conserves_total_mass(void) {
    /* A normalised, edge-renormalised kernel should roughly conserve the
     * integral of an interior signal. */
    float p[21];
    for (int i = 0; i < 21; ++i) p[i] = 0.0f;
    p[10] = 100.0f;
    float before = 0.0f;
    for (int i = 0; i < 21; ++i) before += p[i];
    phx_smooth_modal(p, 21, 7, PHX_SMOOTH_GAUSSIAN);
    float after = 0.0f;
    for (int i = 0; i < 21; ++i) after += p[i];
    expect_true(approx(before, after, 1.0f), "Gaussian conserves mass (interior)");
}

static void test_baseline_none_is_zero(void) {
    float p[6] = {5, 7, 9, 11, 13, 15};
    float b[6];
    phx_baseline_modal(p, 6, 5, PHX_BASELINE_NONE, b);
    for (int i = 0; i < 6; ++i) {
        expect_true(b[i] == 0.0f, "NONE baseline is zero");
    }
}

static void test_baseline_median_rejects_outlier(void) {
    /* Flat 100 with a single 1000 spike at the centre. A median baseline
     * ignores the lone spike; a moving-average baseline is dragged up. */
    float p[21];
    for (int i = 0; i < 21; ++i) p[i] = 100.0f;
    p[10] = 1000.0f;

    float med[21], avg[21];
    phx_baseline_modal(p, 21, 7, PHX_BASELINE_MEDIAN, med);
    phx_baseline_modal(p, 21, 7, PHX_BASELINE_MOVING_AVERAGE, avg);

    expect_true(approx(med[10], 100.0f, 1e-4f), "median baseline ignores spike");
    expect_true(avg[10] > 200.0f, "moving-average baseline pulled up by spike");
    /* Away from the spike, both agree on the flat level. */
    expect_true(approx(med[0], 100.0f, 1e-4f), "median flat region = 100");
    expect_true(approx(avg[0], 100.0f, 1e-4f), "MA flat region = 100");
}

static void test_baseline_moving_average_known(void) {
    float p[9];
    for (int i = 0; i < 9; ++i) p[i] = 50.0f;
    float b[9];
    phx_baseline_modal(p, 9, 5, PHX_BASELINE_MOVING_AVERAGE, b);
    for (int i = 0; i < 9; ++i) {
        expect_true(approx(b[i], 50.0f, 1e-4f), "MA baseline of flat = 50");
    }
}

static void test_guards_and_strings(void) {
    /* No-ops must not crash or corrupt. */
    phx_smooth_modal(NULL, 5, 3, PHX_SMOOTH_GAUSSIAN);
    float p[4] = {1, 2, 3, 4};
    phx_smooth_modal(p, 4, 2, PHX_SMOOTH_GAUSSIAN);   /* kernel < 3 -> no-op */
    expect_true(p[0] == 1.0f && p[3] == 4.0f, "sub-3 kernel is a no-op");

    phx_baseline_modal(NULL, 5, 5, PHX_BASELINE_MEDIAN, p);
    phx_baseline_modal(p, 0, 5, PHX_BASELINE_MEDIAN, p);

    expect_true(strcmp(phx_smooth_mode_str(PHX_SMOOTH_GAUSSIAN), "gaussian") == 0,
                "smooth mode string");
    expect_true(strcmp(phx_baseline_mode_str(PHX_BASELINE_MEDIAN), "median") == 0,
                "baseline mode string");
}

int main(void) {
    test_smooth_moving_average_known();
    test_gaussian_preserves_peak_better();
    test_gaussian_conserves_total_mass();
    test_baseline_none_is_zero();
    test_baseline_median_rejects_outlier();
    test_baseline_moving_average_known();
    test_guards_and_strings();
    if (failures) {
        fprintf(stderr, "%d signal-filter test(s) failed\n", failures);
        return 1;
    }
    puts("signal-filter tests passed");
    return 0;
}
