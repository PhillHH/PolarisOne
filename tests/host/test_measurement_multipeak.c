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

static void draw_multi_line_strip(uint8_t *pixels,
                                  uint16_t width,
                                  uint16_t height,
                                  const uint16_t *positions,
                                  const float *strengths,
                                  uint8_t count) {
    memset(pixels, 225, (size_t)width * height);
    const float sigma = 4.0f;
    for (uint16_t y = 0; y < height; ++y) {
        for (uint16_t x = 0; x < width; ++x) {
            float v = 225.0f;
            for (uint8_t k = 0; k < count; ++k) {
                float dx = (float)x - (float)positions[k];
                v -= strengths[k] * expf(-(dx * dx) / (2.0f * sigma * sigma));
            }
            if (v < 0.0f) v = 0.0f;
            pixels[(uint32_t)y * width + x] = (uint8_t)(v + 0.5f);
        }
    }
}

static void extract_baselined_profile(const uint8_t *pixels,
                                      uint16_t width,
                                      uint16_t height,
                                      float *profile,
                                      float *baseline,
                                      uint16_t *len_out) {
    phx_image_t image = { .pixels = pixels, .width = width, .height = height };
    phx_strip_roi_t roi = {
        .x = 0, .y = 0, .width = width, .height = height,
        .axis = PHX_AXIS_HORIZONTAL,
    };
    phx_measurement_error_t e = phx_extract_profile(
        &image, &roi, profile, PHX_MAX_PROFILE_LEN, len_out);
    expect_true(e == PHX_MEAS_OK, "profile extraction");
    phx_smooth_profile(profile, *len_out, 5);
    phx_estimate_baseline(profile, *len_out, 31, baseline);
}

static void test_three_line_strip(void) {
    uint8_t pixels[180 * 36];
    uint16_t positions[] = { 32, 76, 128 };
    float strengths[] = { 70.0f, 60.0f, 80.0f };
    draw_multi_line_strip(pixels, 180, 36, positions, strengths, 3);

    float profile[PHX_MAX_PROFILE_LEN];
    float baseline[PHX_MAX_PROFILE_LEN];
    uint16_t len = 0;
    extract_baselined_profile(pixels, 180, 36, profile, baseline, &len);

    phx_peak_scan_params_t p = phx_peak_scan_params_default();
    p.min_spacing = 14;
    p.snr_threshold = 1.5f;

    phx_peak_set_t peaks;
    expect_true(phx_find_peaks(profile, baseline, len, &p, &peaks) == PHX_MEAS_OK,
                "multi-peak scan OK");
    if (peaks.count != 3) {
        fprintf(stderr, "three-line count=%u positions:", peaks.count);
        for (uint8_t i = 0; i < peaks.count; ++i) {
            fprintf(stderr, " %u", peaks.peaks[i].position);
        }
        fprintf(stderr, "\n");
    }
    expect_true(peaks.count == 3, "three peaks found");
    expect_true(abs((int)peaks.peaks[0].position - 32) <= 2, "peak 1 position");
    expect_true(abs((int)peaks.peaks[1].position - 76) <= 2, "peak 2 position");
    expect_true(abs((int)peaks.peaks[2].position - 128) <= 2, "peak 3 position");
}

static void test_eight_peak_cap_for_comb_assays(void) {
    uint8_t pixels[220 * 32];
    uint16_t positions[] = { 16, 38, 60, 82, 104, 126, 148, 170, 192 };
    float strengths[] = { 50, 51, 52, 53, 54, 55, 56, 57, 58 };
    draw_multi_line_strip(pixels, 220, 32, positions, strengths, 9);

    float profile[PHX_MAX_PROFILE_LEN];
    float baseline[PHX_MAX_PROFILE_LEN];
    uint16_t len = 0;
    extract_baselined_profile(pixels, 220, 32, profile, baseline, &len);

    phx_peak_scan_params_t p = phx_peak_scan_params_default();
    p.min_spacing = 12;
    p.max_peaks = PHX_MAX_PEAKS_PER_STRIP;
    p.snr_threshold = 1.0f;

    phx_peak_set_t peaks;
    expect_true(phx_find_peaks(profile, baseline, len, &p, &peaks) == PHX_MEAS_OK,
                "comb assay scan OK");
    if (peaks.count != PHX_MAX_PEAKS_PER_STRIP) {
        fprintf(stderr, "comb count=%u positions:", peaks.count);
        for (uint8_t i = 0; i < peaks.count; ++i) {
            fprintf(stderr, " %u", peaks.peaks[i].position);
        }
        fprintf(stderr, "\n");
    }
    expect_true(peaks.count == PHX_MAX_PEAKS_PER_STRIP, "peak count clamps to firmware cap");
    for (uint8_t i = 1; i < peaks.count; ++i) {
        expect_true(peaks.peaks[i - 1].position < peaks.peaks[i].position,
                    "peaks sorted by position");
    }
}

static void test_close_pair_uses_deconvolution_refinement(void) {
    uint8_t pixels[170 * 34];
    uint16_t positions[] = { 72, 86 };
    float strengths[] = { 76.0f, 54.0f };
    draw_multi_line_strip(pixels, 170, 34, positions, strengths, 2);

    float profile[PHX_MAX_PROFILE_LEN];
    float baseline[PHX_MAX_PROFILE_LEN];
    uint16_t len = 0;
    extract_baselined_profile(pixels, 170, 34, profile, baseline, &len);

    phx_peak_scan_params_t p = phx_peak_scan_params_default();
    p.min_spacing = 5;
    p.max_peaks = 2;
    p.snr_threshold = 1.0f;
    p.deconvolve_overlaps = true;
    p.deconv_overlap_factor = 2.5f;

    phx_peak_set_t peaks;
    expect_true(phx_find_peaks(profile, baseline, len, &p, &peaks) == PHX_MEAS_OK,
                "close-pair scan OK");
    if (peaks.count != 2) {
        fprintf(stderr, "close-pair count=%u positions:", peaks.count);
        for (uint8_t i = 0; i < peaks.count; ++i) {
            fprintf(stderr, " %u", peaks.peaks[i].position);
        }
        fprintf(stderr, "\n");
    }
    expect_true(peaks.count == 2, "close pair stays split");
    expect_true(abs((int)peaks.peaks[0].position - 72) <= 3, "close peak 1 position");
    expect_true(abs((int)peaks.peaks[1].position - 86) <= 3, "close peak 2 position");
    expect_true(peaks.peaks[0].area > peaks.peaks[1].area, "deconvolved areas keep order");
}

int main(void) {
    test_three_line_strip();
    test_eight_peak_cap_for_comb_assays();
    test_close_pair_uses_deconvolution_refinement();

    if (failures) {
        fprintf(stderr, "%d multi-peak measurement test(s) failed\n", failures);
        return 1;
    }
    puts("measurement multi-peak tests passed");
    return 0;
}
