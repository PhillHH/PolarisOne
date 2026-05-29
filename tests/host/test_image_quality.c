#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "phx_image_quality.h"

static int failures;

static void expect_true(int condition, const char *name) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

#define W 64
#define H 48
static uint8_t buf[W * H];

static phx_image_t img(void) {
    phx_image_t i = { .pixels = buf, .width = W, .height = H };
    return i;
}

/* Fill the frame with a flat value. */
static void fill_flat(uint8_t v) {
    memset(buf, v, sizeof(buf));
}

/* Fill with a two-level pattern so std-dev (contrast) is controllable:
 * half the rows at lo, half at hi. */
static void fill_bilevel(uint8_t lo, uint8_t hi) {
    for (int y = 0; y < H; ++y) {
        uint8_t v = (y < H / 2) ? lo : hi;
        memset(&buf[y * W], v, W);
    }
}

static void test_empty_image(void) {
    phx_img_quality_result_t r = phx_img_quality_eval(NULL, NULL);
    expect_true(!r.passed, "NULL image not passed");
    expect_true((r.flags & PHX_IMG_FLAG_EMPTY) != 0, "NULL image flagged empty");

    phx_image_t e = { .pixels = buf, .width = 0, .height = 0 };
    r = phx_img_quality_eval(&e, NULL);
    expect_true((r.flags & PHX_IMG_FLAG_EMPTY) != 0, "zero-dim image flagged empty");
}

static void test_too_dark(void) {
    fill_bilevel(2, 30);   /* mean = 16, well below the 45 floor */
    phx_image_t i = img();
    phx_img_quality_result_t r = phx_img_quality_eval(&i, NULL);
    expect_true(!r.passed, "dark frame rejected");
    expect_true((r.flags & PHX_IMG_FLAG_TOO_DARK) != 0, "too-dark flag set");
    expect_true(r.recommendation == PHX_IMG_RECO_MORE_LIGHT, "dark -> more light");
}

static void test_too_bright(void) {
    /* mean must exceed 205 but avoid tripping the saturation flag, so keep
     * pixels below the 250 bright-clip level: bilevel 210/240 -> mean 225. */
    fill_bilevel(210, 240);
    phx_image_t i = img();
    phx_img_quality_result_t r = phx_img_quality_eval(&i, NULL);
    expect_true(!r.passed, "bright frame rejected");
    expect_true((r.flags & PHX_IMG_FLAG_TOO_BRIGHT) != 0, "too-bright flag set");
    expect_true(r.recommendation == PHX_IMG_RECO_LESS_LIGHT, "bright -> less light");
}

static void test_low_contrast(void) {
    fill_flat(128);   /* mean 128 (in band), std-dev 0 -> contrast 0 */
    phx_image_t i = img();
    phx_img_quality_result_t r = phx_img_quality_eval(&i, NULL);
    expect_true(!r.passed, "flat frame rejected");
    expect_true((r.flags & PHX_IMG_FLAG_LOW_CONTRAST) != 0, "low-contrast flag set");
    expect_true(r.recommendation == PHX_IMG_RECO_IMPROVE_FOCUS, "low contrast -> focus");
    expect_true(r.contrast < 1e-4f, "flat frame contrast ~ 0");
}

static void test_saturation_glare(void) {
    /* Mean inside band (~128) and high contrast, but >10% of pixels are
     * clipped at >=250. Make exactly half the frame full-white (255) and
     * half mid-dark so the bright-clip fraction is 0.5 > 0.10. */
    fill_bilevel(10, 255);
    phx_image_t i = img();
    phx_img_quality_result_t r = phx_img_quality_eval(&i, NULL);
    expect_true((r.flags & PHX_IMG_FLAG_SATURATED) != 0, "saturation flag set");
    expect_true(r.saturated_fraction > 0.10f, "saturated fraction above limit");
    /* too-dark/too-bright should not dominate the recommendation here:
     * mean = 132.5 is in band, so glare is the actionable hint. */
    expect_true(r.recommendation == PHX_IMG_RECO_REDUCE_GLARE, "saturation -> glare");
}

static void test_good_frame_passes(void) {
    /* mean ~128, healthy contrast, no clipping. bilevel 80/176 -> mean 128,
     * std-dev 48 -> contrast 0.188 (> 0.05 floor). */
    fill_bilevel(80, 176);
    phx_image_t i = img();
    phx_img_quality_result_t r = phx_img_quality_eval(&i, NULL);
    expect_true(r.passed, "good frame passes");
    expect_true(r.flags == 0, "good frame has no flags");
    expect_true(r.recommendation == PHX_IMG_RECO_NONE, "good frame no recommendation");
    expect_true(r.quality_score > 0.6f, "good frame high quality score");
    expect_true(fabsf(r.brightness - 128.0f) < 1.0f, "good frame brightness ~128");
}

static void test_custom_cfg(void) {
    /* Tighten the brightness band so a previously-good frame now fails. */
    fill_bilevel(80, 176);   /* mean 128 */
    phx_image_t i = img();
    phx_img_quality_cfg_t c = phx_img_quality_cfg_default();
    c.max_brightness = 100.0f;   /* 128 now exceeds the max */
    phx_img_quality_result_t r = phx_img_quality_eval(&i, &c);
    expect_true(!r.passed, "custom tight band rejects mid frame");
    expect_true((r.flags & PHX_IMG_FLAG_TOO_BRIGHT) != 0, "custom cfg too-bright");
}

static void test_score_monotonic_in_contrast(void) {
    /* More contrast (same mean, no clip) should not lower the score. */
    fill_bilevel(118, 138);  /* mean 128, low-ish contrast */
    phx_image_t i = img();
    float s_low = phx_img_quality_eval(&i, NULL).quality_score;
    fill_bilevel(78, 178);   /* mean 128, higher contrast */
    float s_high = phx_img_quality_eval(&i, NULL).quality_score;
    expect_true(s_high >= s_low, "score non-decreasing with contrast");
}

int main(void) {
    test_empty_image();
    test_too_dark();
    test_too_bright();
    test_low_contrast();
    test_saturation_glare();
    test_good_frame_passes();
    test_custom_cfg();
    test_score_monotonic_in_contrast();
    if (failures) {
        fprintf(stderr, "%d image-quality test(s) failed\n", failures);
        return 1;
    }
    puts("image-quality tests passed");
    return 0;
}
