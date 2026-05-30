#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "phx_measurement.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static void make_profile(float *profile, uint16_t len, float base) {
    for (uint16_t i = 0; i < len; ++i) {
        float drift = 0.035f * (float)i;
        float ripple = (float)((i * 17u) % 9u) - 4.0f;
        profile[i] = base + drift + 0.28f * ripple;
    }
}

static void add_gaussian_dip(float *profile,
                             uint16_t len,
                             float center,
                             float depth,
                             float sigma) {
    for (uint16_t i = 0; i < len; ++i) {
        float dx = (float)i - center;
        profile[i] -= depth * expf(-(dx * dx) / (2.0f * sigma * sigma));
    }
}

static phx_peak_set_t run_derivative(const float *profile,
                                     uint16_t len,
                                     phx_derivative_peak_params_t *params,
                                     float *baseline) {
    phx_peak_set_t peaks;
    phx_measurement_error_t e =
        phx_find_peaks_median_derivative(profile, len, params, baseline, &peaks);
    expect_true(e == PHX_MEAS_OK, "median-derivative scan OK");
    return peaks;
}

static void test_weak_single_line(void) {
    float profile[180];
    float baseline[180];
    make_profile(profile, 180, 220.0f);
    add_gaussian_dip(profile, 180, 82.0f, 14.0f, 3.5f);

    phx_derivative_peak_params_t p = phx_derivative_peak_params_default();
    p.snr_threshold = 1.6f;
    p.min_depth = 4.0f;
    p.min_spacing = 10;
    p.max_peaks = 1;

    phx_peak_set_t peaks = run_derivative(profile, 180, &p, baseline);
    expect_true(peaks.count == 1, "weak single line found");
    expect_true(peaks.count && abs((int)peaks.peaks[0].position - 82) <= 2,
                "weak single line position");
    expect_true(peaks.count && peaks.peaks[0].area > peaks.peaks[0].depth * 4.0f,
                "weak single line integral populated");
}

static void test_close_pair_split(void) {
    float profile[170];
    float baseline[170];
    make_profile(profile, 170, 226.0f);
    add_gaussian_dip(profile, 170, 70.0f, 38.0f, 3.0f);
    add_gaussian_dip(profile, 170, 84.0f, 28.0f, 3.0f);

    phx_derivative_peak_params_t p = phx_derivative_peak_params_default();
    p.snr_threshold = 1.2f;
    p.min_depth = 6.0f;
    p.min_spacing = 7;
    p.max_peaks = 2;

    phx_peak_set_t peaks = run_derivative(profile, 170, &p, baseline);
    if (peaks.count != 2) {
        fprintf(stderr, "close-pair count=%u positions:", peaks.count);
        for (uint8_t i = 0; i < peaks.count; ++i) {
            fprintf(stderr, " %u", peaks.peaks[i].position);
        }
        fprintf(stderr, "\n");
    }
    expect_true(peaks.count == 2, "close pair split");
    expect_true(peaks.count == 2 && abs((int)peaks.peaks[0].position - 70) <= 2,
                "close pair first position");
    expect_true(peaks.count == 2 && abs((int)peaks.peaks[1].position - 84) <= 2,
                "close pair second position");
}

static void test_broad_drychem_field_integral(void) {
    float profile[220];
    float baseline[220];
    make_profile(profile, 220, 232.0f);
    add_gaussian_dip(profile, 220, 112.0f, 32.0f, 10.0f);

    phx_derivative_peak_params_t p = phx_derivative_peak_params_default();
    p.median_window = 51;
    p.derivative_smoothing = 5;
    p.snr_threshold = 1.1f;
    p.min_depth = 5.0f;
    p.min_spacing = 20;
    p.max_peaks = 1;
    p.boundary_fraction = 0.04f;

    phx_peak_set_t peaks = run_derivative(profile, 220, &p, baseline);
    expect_true(peaks.count == 1, "broad drychem field found");
    expect_true(peaks.count && abs((int)peaks.peaks[0].position - 112) <= 3,
                "broad drychem position");
    expect_true(peaks.count && peaks.peaks[0].fwhm >= 18.0f,
                "broad drychem expanded width");
    expect_true(peaks.count && peaks.peaks[0].area > peaks.peaks[0].depth * 12.0f,
                "broad drychem integral captures field");
}

static void test_integral_distinguishes_width_at_similar_height(void) {
    float narrow[180];
    float broad[180];
    float baseline[180];
    make_profile(narrow, 180, 222.0f);
    make_profile(broad, 180, 222.0f);
    add_gaussian_dip(narrow, 180, 90.0f, 26.0f, 3.0f);
    add_gaussian_dip(broad, 180, 90.0f, 28.0f, 10.0f);

    phx_derivative_peak_params_t p = phx_derivative_peak_params_default();
    p.median_window = 63;
    p.derivative_smoothing = 5;
    p.snr_threshold = 1.2f;
    p.min_depth = 5.0f;
    p.max_peaks = 1;

    phx_peak_set_t n = run_derivative(narrow, 180, &p, baseline);
    phx_peak_set_t b = run_derivative(broad, 180, &p, baseline);
    expect_true(n.count == 1 && b.count == 1, "width comparison peaks found");
    if (n.count && b.count && b.peaks[0].area <= n.peaks[0].area * 1.6f) {
        fprintf(stderr, "width comparison narrow depth=%.2f area=%.2f; broad depth=%.2f area=%.2f\n",
                n.peaks[0].depth, n.peaks[0].area,
                b.peaks[0].depth, b.peaks[0].area);
    }
    expect_true(n.count && b.count && b.peaks[0].area > n.peaks[0].area * 1.6f,
                "integral captures wider field");
}

static void test_flat_profile_rejected(void) {
    float profile[120];
    float baseline[120];
    for (uint16_t i = 0; i < 120; ++i) profile[i] = 220.0f;

    phx_derivative_peak_params_t p = phx_derivative_peak_params_default();
    p.snr_threshold = 1.0f;
    phx_peak_set_t peaks = run_derivative(profile, 120, &p, baseline);
    expect_true(peaks.count == 0, "flat profile has no peaks");
}

int main(void) {
    test_weak_single_line();
    test_close_pair_split();
    test_broad_drychem_field_integral();
    test_integral_distinguishes_width_at_similar_height();
    test_flat_profile_rejected();

    if (failures) {
        fprintf(stderr, "%d median-derivative measurement test(s) failed\n", failures);
        return 1;
    }
    puts("measurement median-derivative tests passed");
    return 0;
}
