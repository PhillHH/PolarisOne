#include <math.h>
#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "phx_color_chart.h"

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

static void fill_patch(uint8_t *rgb,
                       uint16_t width,
                       phx_chart_rect_t rect,
                       uint8_t r,
                       uint8_t g,
                       uint8_t b) {
    for (uint16_t y = 0; y < rect.h; ++y) {
        uint8_t *row = &rgb[((uint32_t)(rect.y + y) * width + rect.x) * 3u];
        for (uint16_t x = 0; x < rect.w; ++x) {
            row[3 * x + 0] = r;
            row[3 * x + 1] = g;
            row[3 * x + 2] = b;
        }
    }
}

static void test_solve_matrix_uses_embedded_references(void) {
    phx_chart_calibration_t cal = {0};
    cal.patch_count = 3;
    cal.patches[0] = (phx_chart_patch_result_t){
        .ref_r = 150, .ref_g = 0, .ref_b = 0,
        .measured_r = 100, .measured_g = 0, .measured_b = 0,
    };
    cal.patches[1] = (phx_chart_patch_result_t){
        .ref_r = 0, .ref_g = 180, .ref_b = 0,
        .measured_r = 0, .measured_g = 120, .measured_b = 0,
    };
    cal.patches[2] = (phx_chart_patch_result_t){
        .ref_r = 0, .ref_g = 0, .ref_b = 160,
        .measured_r = 0, .measured_g = 0, .measured_b = 80,
    };

    esp_err_t e = phx_chart_solve_matrix(&cal);
    expect_true(e == ESP_OK, "direct color matrix solve");
    expect_true(cal.matrix_valid, "direct color matrix valid");
    expect_true(approx(cal.correction_matrix[0], 1.5f, 0.001f), "red gain");
    expect_true(approx(cal.correction_matrix[4], 1.5f, 0.001f), "green gain");
    expect_true(approx(cal.correction_matrix[8], 2.0f, 0.001f), "blue gain");

    uint8_t r = 0, g = 0, b = 0;
    phx_chart_apply_matrix(cal.correction_matrix, 20, 40, 50, &r, &g, &b);
    expect_true(r == 30 && g == 60 && b == 100, "direct color matrix apply");
}

static void test_calibrate_extracts_references_and_solves(void) {
    uint8_t rgb[9 * 3 * 3];
    memset(rgb, 0, sizeof(rgb));

    phx_chart_layout_t layout = {0};
    layout.patch_count = 3;
    layout.patches[0] = (phx_chart_patch_def_t){
        .rect = { .x = 0, .y = 0, .w = 3, .h = 3 },
        .ref_r = 100, .ref_g = 90, .ref_b = 20,
    };
    layout.patches[1] = (phx_chart_patch_def_t){
        .rect = { .x = 3, .y = 0, .w = 3, .h = 3 },
        .ref_r = 40, .ref_g = 180, .ref_b = 30,
    };
    layout.patches[2] = (phx_chart_patch_def_t){
        .rect = { .x = 6, .y = 0, .w = 3, .h = 3 },
        .ref_r = 60, .ref_g = 60, .ref_b = 80,
    };

    fill_patch(rgb, 9, layout.patches[0].rect, 50, 30, 20);
    fill_patch(rgb, 9, layout.patches[1].rect, 20, 60, 30);
    fill_patch(rgb, 9, layout.patches[2].rect, 30, 20, 80);

    phx_chart_calibration_t cal;
    esp_err_t e = phx_chart_calibrate(rgb, 9, 3, &layout, &cal);
    expect_true(e == ESP_OK, "image color chart calibrate");
    expect_true(cal.matrix_valid, "image color chart matrix valid");
    expect_true(cal.patches[1].ref_g == 180, "extraction carries reference colors");
    expect_true(cal.patches[2].measured_b == 80, "extraction means");

    uint8_t r = 0, g = 0, b = 0;
    phx_chart_apply_matrix(cal.correction_matrix, 40, 50, 60, &r, &g, &b);
    expect_true(r == 80 && g == 150 && b == 60, "image color chart matrix apply");
    expect_true(cal.residual_rms < 0.5f, "image color chart low residual");
}

static void populate_linear_rgb_chart(phx_chart_calibration_t *cal) {
    memset(cal, 0, sizeof(*cal));
    cal->patch_count = 11;
    for (uint8_t i = 0; i < cal->patch_count; ++i) {
        uint8_t mr = (uint8_t)(20u + i * 16u);
        uint8_t mg = (uint8_t)(30u + i * 14u);
        uint8_t mb = (uint8_t)(18u + i * 15u);
        cal->patches[i].measured_r = mr;
        cal->patches[i].measured_g = mg;
        cal->patches[i].measured_b = mb;
        cal->patches[i].ref_r = (uint8_t)(1.20f * (float)mr + 5.0f + 0.5f);
        cal->patches[i].ref_g = (uint8_t)(0.90f * (float)mg + 10.0f + 0.5f);
        cal->patches[i].ref_b = (uint8_t)(1.10f * (float)mb + 2.0f + 0.5f);
    }
}

static void test_linear_rgb_calibration_accepts_high_r2(void) {
    phx_chart_calibration_t cal;
    populate_linear_rgb_chart(&cal);

    phx_chart_linear_rgb_cal_t lin;
    expect_true(phx_chart_solve_linear_rgb(&cal, 0.98f, &lin) == ESP_OK,
                "linear RGB solve OK");
    expect_true(lin.valid, "linear RGB valid when all R2 high");
    expect_true(lin.used_patches == 11u, "linear RGB uses all patches");
    expect_true(approx(lin.slope_r, 1.20f, 0.01f), "linear R slope");
    expect_true(approx(lin.offset_g, 10.0f, 0.75f), "linear G offset");
    expect_true(lin.r2_r > 0.999f && lin.r2_g > 0.999f && lin.r2_b > 0.999f,
                "linear RGB R2 near one");

    uint8_t r = 0, g = 0, b = 0;
    phx_chart_apply_linear_rgb(&lin, 50, 60, 70, &r, &g, &b);
    expect_true(r == 65 && g == 64 && b == 79, "linear RGB apply");
}

static void test_linear_rgb_rejects_low_r2_channel(void) {
    phx_chart_calibration_t cal;
    populate_linear_rgb_chart(&cal);
    cal.patches[5].ref_r = 240; /* one red-channel outlier breaks linearity */

    phx_chart_linear_rgb_cal_t lin;
    expect_true(phx_chart_solve_linear_rgb(&cal, 0.98f, &lin) == ESP_OK,
                "linear RGB low-R2 solve still returns metrics");
    expect_true(!lin.valid, "linear RGB invalid when one channel R2 is low");
    expect_true(lin.r2_r < 0.98f, "red R2 below threshold");
    expect_true(lin.r2_g > 0.99f && lin.r2_b > 0.99f,
                "green/blue still high R2");
}

static void test_linear_rgb_skips_bad_patches(void) {
    phx_chart_calibration_t cal;
    populate_linear_rgb_chart(&cal);
    cal.patches[2].saturated = true;
    cal.patches[8].too_few_pixels = true;

    phx_chart_linear_rgb_cal_t lin;
    expect_true(phx_chart_solve_linear_rgb(&cal, 0.98f, &lin) == ESP_OK,
                "linear RGB skips unusable patches");
    expect_true(lin.valid, "linear RGB remains valid after skipping bad patches");
    expect_true(lin.used_patches == 9u, "linear RGB used patch count");
}

static void test_rejects_singular_chart(void) {
    phx_chart_calibration_t cal = {0};
    cal.patch_count = 3;
    for (uint8_t i = 0; i < cal.patch_count; ++i) {
        cal.patches[i] = (phx_chart_patch_result_t){
            .ref_r = 10, .ref_g = 20, .ref_b = 30,
            .measured_r = 50, .measured_g = 50, .measured_b = 50,
        };
    }

    expect_true(phx_chart_solve_matrix(&cal) == ESP_ERR_INVALID_STATE,
                "singular color chart rejected");
}

/* -------------------------------------------------------------- *
 * Quality-metrics tests.
 *
 * Build a synthetic 11-strip chart matching the canonical
 * PHX_COLOR_CHART order: K/W/Gold/M/Y/K/W/B/G/R/W. Verify drift,
 * gold ratio, hemoglobin reference, and R² are sane. Then inject
 * drift on the repeated dark and verify is_valid flips.
 * -------------------------------------------------------------- */

static const struct {
    uint8_t r, g, b;
} CANONICAL_11STRIP[11] = {
    {  0,   0,   0},  /* 0 black */
    {255, 255, 255},  /* 1 white */
    {117,  94,   5},  /* 2 dark gold */
    {255,   0, 255},  /* 3 magenta */
    {255, 255,   0},  /* 4 yellow */
    {  0,   0,   0},  /* 5 black 2 */
    {255, 255, 255},  /* 6 white 2 */
    {  0,   0, 255},  /* 7 blue */
    {  0, 255,   0},  /* 8 green */
    {255,   0,   0},  /* 9 red */
    {255, 255, 255},  /* 10 white 3 */
};

static void populate_11strip_perfect(phx_chart_calibration_t *cal) {
    memset(cal, 0, sizeof(*cal));
    cal->patch_count = 11;
    for (uint8_t i = 0; i < 11; ++i) {
        cal->patches[i].ref_r = CANONICAL_11STRIP[i].r;
        cal->patches[i].ref_g = CANONICAL_11STRIP[i].g;
        cal->patches[i].ref_b = CANONICAL_11STRIP[i].b;
        cal->patches[i].measured_r = CANONICAL_11STRIP[i].r;
        cal->patches[i].measured_g = CANONICAL_11STRIP[i].g;
        cal->patches[i].measured_b = CANONICAL_11STRIP[i].b;
    }
}

static void test_quality_perfect_chart(void) {
    phx_chart_calibration_t cal;
    populate_11strip_perfect(&cal);

    phx_chart_quality_t q;
    expect_true(phx_chart_quality_11strip(&cal, &q) == 0,
                "quality 11strip on perfect chart returns OK");
    expect_true(approx(q.dark_drift,  0.0f, 0.001f),
                "perfect chart: dark_drift ~ 0");
    expect_true(approx(q.white_drift, 0.0f, 0.001f),
                "perfect chart: white_drift ~ 0");
    expect_true(q.linearity_r_squared > 0.95f,
                "perfect chart: R² > 0.95");
    expect_true(q.is_valid, "perfect chart valid");

    /* Gold strip greyscale ~ 0.299*117 + 0.587*94 + 0.114*5 ≈ 90.7. */
    expect_true(q.gold_np_reference > 85.0f && q.gold_np_reference < 100.0f,
                "gold NP reference in expected band");
    /* White-greyscale = 255, ratio ≈ 90.7 / 255 ≈ 0.356. */
    expect_true(q.gold_np_to_white_ratio > 0.30f && q.gold_np_to_white_ratio < 0.40f,
                "gold/white ratio in expected band");
    /* Red strip measured_r = 255. */
    expect_true(approx(q.hemoglobin_reference, 255.0f, 0.1f),
                "hemoglobin reference = red.r");
}

static void test_quality_drift_invalidates(void) {
    phx_chart_calibration_t cal;
    populate_11strip_perfect(&cal);
    /* Inject 30% drift on the second dark patch — drift = 0.3 * 0.5 = 0.15
     * normalised, far above the 10% threshold. */
    cal.patches[5].measured_r = 60;
    cal.patches[5].measured_g = 60;
    cal.patches[5].measured_b = 60;

    phx_chart_quality_t q;
    expect_true(phx_chart_quality_11strip(&cal, &q) == 0,
                "quality returns OK even on bad chart");
    expect_true(q.dark_drift > 0.10f, "dark drift detected");
    expect_true(!q.is_valid, "drifted chart marked invalid");
}

static void test_quality_rejects_non_11(void) {
    phx_chart_calibration_t cal = {0};
    cal.patch_count = 10;
    phx_chart_quality_t q;
    expect_true(phx_chart_quality_11strip(&cal, &q) != 0,
                "non-11-strip layout rejected by canonical helper");
}

static void test_quality_generic_indices(void) {
    /* 4-patch synthetic: two darks (drift), one white, no gold. */
    phx_chart_calibration_t cal = {0};
    cal.patch_count = 4;
    cal.patches[0] = (phx_chart_patch_result_t){.ref_r=  0,.ref_g=  0,.ref_b=  0,
                                                .measured_r= 10,.measured_g= 10,.measured_b= 10};
    cal.patches[1] = (phx_chart_patch_result_t){.ref_r=  0,.ref_g=  0,.ref_b=  0,
                                                .measured_r= 12,.measured_g= 12,.measured_b= 12};
    cal.patches[2] = (phx_chart_patch_result_t){.ref_r=255,.ref_g=255,.ref_b=255,
                                                .measured_r=250,.measured_g=250,.measured_b=250};
    cal.patches[3] = (phx_chart_patch_result_t){.ref_r=128,.ref_g=128,.ref_b=128,
                                                .measured_r=130,.measured_g=130,.measured_b=130};

    uint8_t darks[2] = {0, 1};
    uint8_t whites[1] = {2};
    phx_chart_quality_t q;
    expect_true(phx_chart_compute_quality(&cal, darks, 2, whites, 1,
                                          0xFF, 0xFF, &q) == 0,
                "generic-index quality call OK");
    expect_true(q.dark_drift < 0.30f, "small dark drift");
    expect_true(q.linearity_r_squared > 0.99f, "near-perfect linearity");
    expect_true(q.gold_np_reference == 0.0f, "no gold reference when skipped");
}

int main(void) {
    test_solve_matrix_uses_embedded_references();
    test_calibrate_extracts_references_and_solves();
    test_linear_rgb_calibration_accepts_high_r2();
    test_linear_rgb_rejects_low_r2_channel();
    test_linear_rgb_skips_bad_patches();
    test_rejects_singular_chart();
    test_quality_perfect_chart();
    test_quality_drift_invalidates();
    test_quality_rejects_non_11();
    test_quality_generic_indices();

    if (failures) {
        fprintf(stderr, "%d color-chart test(s) failed\n", failures);
        return 1;
    }
    puts("color-chart tests passed");
    return 0;
}
