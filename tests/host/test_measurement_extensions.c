#include <math.h>
#include <stdio.h>
#include <string.h>

#include "phx_dry_chem.h"
#include "phx_kinetic.h"
#include "phx_measurement.h"
#include "phx_microarray.h"
#include "phx_trf.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static int approx(float a, float b, float eps) { return fabsf(a - b) <= eps; }

/* ---------- kinetic ---------- */

static void test_kinetic_slope_and_plateau(void) {
    phx_kinetic_t *k = phx_kinetic_create(1000);
    expect_true(k != NULL, "kinetic create");

    /* Simulated saturating exponential: ratio = 1 - exp(-t / 30). */
    for (int i = 0; i < 120; ++i) {
        phx_strip_result_t m = {0};
        m.control.detected = true;
        m.control.area = 1.0f;
        m.test.detected = true;
        m.test.area = 1.0f - expf(-(float)i / 30.0f);
        m.ratio = m.test.area / m.control.area;
        phx_kinetic_push_sample(k, (uint32_t)(i * 1000), &m);
    }

    phx_kinetic_summary_t s;
    phx_kinetic_err_t e = phx_kinetic_analyze(k, &s);
    expect_true(e == PHX_KINETIC_OK, "kinetic analyze OK");
    expect_true(s.valid, "kinetic valid");
    expect_true(s.plateau_reached, "kinetic plateau detected");
    expect_true(approx(s.plateau_value, 1.0f, 0.05f), "kinetic plateau near 1.0");
    expect_true(s.initial_slope > 0.0f, "kinetic initial slope positive");
    expect_true(s.auc > 0.0f, "kinetic AUC positive");

    phx_kinetic_destroy(k);
}

static void test_kinetic_control_dropout(void) {
    phx_kinetic_t *k = phx_kinetic_create(1000);
    for (int i = 0; i < 60; ++i) {
        phx_strip_result_t m = {0};
        /* Half the samples have no control. */
        m.control.detected = (i % 2) == 0;
        m.control.area = m.control.detected ? 1.0f : 0.0f;
        m.test.detected = true;
        m.test.area = 0.5f;
        m.ratio = 0.5f;
        phx_kinetic_push_sample(k, (uint32_t)(i * 1000), &m);
    }
    phx_kinetic_summary_t s;
    phx_kinetic_err_t e = phx_kinetic_analyze(k, &s);
    expect_true(e == PHX_KINETIC_ERR_NO_CONTROL, "kinetic detects control dropout");
    phx_kinetic_destroy(k);
}

/* ---------- TRF ---------- */

static void test_trf_aggregation(void) {
    uint32_t signal_bins[100];
    uint32_t baseline_bins[100];
    for (int i = 0; i < 100; ++i) {
        signal_bins[i] = 1000;
        baseline_bins[i] = 100;
    }
    phx_trf_capture_t cap;
    esp_err_t e = phx_trf_aggregate(signal_bins, baseline_bins, 100, &cap);
    expect_true(e == ESP_OK, "TRF aggregate OK");
    expect_true(cap.integrated_signal == 100000, "TRF signal sum");
    expect_true(cap.integrated_baseline == 10000, "TRF baseline sum");
    expect_true(!cap.overflowed, "TRF not saturated");

    phx_trf_analysis_t an;
    phx_trf_analyze(&cap, 50.0f, &an);
    expect_true(approx(an.raw_intensity, 1000.0f, 0.1f), "TRF raw intensity");
    expect_true(approx(an.background_corrected, 900.0f, 0.1f), "TRF corrected");
    expect_true(an.snr > 10.0f, "TRF SNR high");
    expect_true(an.above_lod, "TRF above LOD");
}

static void test_trf_saturation(void) {
    uint32_t signal_bins[10];
    uint32_t baseline_bins[10];
    for (int i = 0; i < 10; ++i) {
        signal_bins[i] = 0xFFFE; /* saturated */
        baseline_bins[i] = 100;
    }
    phx_trf_capture_t cap;
    phx_trf_aggregate(signal_bins, baseline_bins, 10, &cap);
    expect_true(cap.overflowed, "TRF flags saturation");
    expect_true(!cap.valid, "TRF invalid when saturated");
}

/* ---------- dry chemistry ---------- */

static void test_drychem_two_stage(void) {
    phx_drychem_params_t p = {
        .incubation_ms = 1000,
        .pad_x = 10, .pad_y = 10, .pad_w = 20, .pad_h = 20,
        .white_reference = 240,
    };
    phx_drychem_t *d = phx_drychem_create(&p);
    expect_true(d != NULL, "drychem create");
    expect_true(phx_drychem_stage(d) == PHX_DRYCHEM_STAGE_IDLE, "drychem idle");

    /* Bright baseline frame (no reaction yet). */
    uint8_t pixels[100 * 100];
    memset(pixels, 230, sizeof(pixels));
    phx_image_t baseline = { .pixels = pixels, .width = 100, .height = 100 };

    phx_drychem_begin_baseline(d);
    expect_true(phx_drychem_submit_frame(d, &baseline) == ESP_OK, "drychem baseline submit");
    expect_true(phx_drychem_stage(d) == PHX_DRYCHEM_STAGE_INCUBATING, "drychem incubating");

    /* Advance time past incubation. */
    phx_drychem_tick(d, 0);
    phx_drychem_tick(d, 2000);
    expect_true(phx_drychem_stage(d) == PHX_DRYCHEM_STAGE_ENDPOINT_PENDING,
                "drychem endpoint pending after incubation");

    /* Darker endpoint frame (reaction product). */
    memset(pixels, 120, sizeof(pixels));
    phx_image_t endpoint = { .pixels = pixels, .width = 100, .height = 100 };
    expect_true(phx_drychem_submit_frame(d, &endpoint) == ESP_OK, "drychem endpoint submit");
    expect_true(phx_drychem_stage(d) == PHX_DRYCHEM_STAGE_DONE, "drychem done");

    phx_drychem_result_t r;
    expect_true(phx_drychem_get_result(d, &r) == ESP_OK, "drychem get result");
    expect_true(r.valid, "drychem result valid");
    expect_true(r.delta_absorbance > 0.0f, "drychem absorbance increased");
    expect_true(r.endpoint.reflectance < r.baseline.reflectance,
                "drychem endpoint reflectance lower");

    phx_drychem_destroy(d);
}

/* ---------- microarray / microfluidic spot field ---------- */

static void draw_spot(uint8_t *pixels, uint16_t width, uint16_t height,
                      uint16_t cx, uint16_t cy, uint16_t radius, uint8_t value) {
    for (int y = (int)cy - (int)radius; y <= (int)cy + (int)radius; ++y) {
        if (y < 0 || y >= height) continue;
        for (int x = (int)cx - (int)radius; x <= (int)cx + (int)radius; ++x) {
            if (x < 0 || x >= width) continue;
            int dx = x - (int)cx;
            int dy = y - (int)cy;
            if (dx * dx + dy * dy <= (int)radius * (int)radius) {
                pixels[(uint32_t)y * width + (uint32_t)x] = value;
            }
        }
    }
}

static void test_microarray_control_normalization(void) {
    uint8_t pixels[120 * 80];
    memset(pixels, 220, sizeof(pixels));
    draw_spot(pixels, 120, 80, 30, 40, 6, 100); /* strong control */
    draw_spot(pixels, 120, 80, 70, 40, 6, 160); /* weaker assay */

    phx_microarray_layout_t layout = phx_microarray_layout_default();
    layout.spot_count = 2;
    layout.spots[0] = (phx_microarray_spot_t){
        .x = 30, .y = 40, .radius = 6, .bg_inner_radius = 9, .bg_outer_radius = 13,
        .role = PHX_MICROARRAY_SPOT_CONTROL, .enabled = true,
    };
    layout.spots[1] = (phx_microarray_spot_t){
        .x = 70, .y = 40, .radius = 6, .bg_inner_radius = 9, .bg_outer_radius = 13,
        .role = PHX_MICROARRAY_SPOT_ASSAY, .enabled = true,
    };

    phx_image_t img = { .pixels = pixels, .width = 120, .height = 80 };
    phx_microarray_result_t result;
    expect_true(phx_microarray_analyze(&img, &layout, &result) == ESP_OK,
                "microarray analyze OK");
    expect_true(result.valid, "microarray valid");
    expect_true(result.controls_valid, "microarray controls valid");
    expect_true(approx(result.control_mean, 120.0f, 2.0f), "microarray control mean");
    expect_true(approx(result.spots[1].normalized_signal, 0.5f, 0.04f),
                "microarray assay normalized to control");
}

int main(void) {
    test_kinetic_slope_and_plateau();
    test_kinetic_control_dropout();
    test_trf_aggregation();
    test_trf_saturation();
    test_drychem_two_stage();
    test_microarray_control_normalization();

    if (failures) {
        fprintf(stderr, "%d measurement-extension test(s) failed\n", failures);
        return 1;
    }
    puts("measurement-extension tests passed");
    return 0;
}
