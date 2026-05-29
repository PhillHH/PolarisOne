#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "phx_roi_detect.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

#define W 120
#define H 48
static uint8_t buf[W * H];

static void clear(uint8_t v) { memset(buf, v, sizeof(buf)); }

/* Draw a filled rectangle of value v. */
static void rect(int x, int y, int w, int h, uint8_t v) {
    for (int yy = y; yy < y + h && yy < H; ++yy)
        for (int xx = x; xx < x + w && xx < W; ++xx)
            buf[yy * W + xx] = v;
}

static phx_image_t img(void) {
    phx_image_t i = { .pixels = buf, .width = W, .height = H };
    return i;
}

static void test_bright_horizontal_strip(void) {
    clear(40);                 /* dark background */
    rect(20, 14, 80, 20, 200); /* bright strip: 80x20 at (20,14) */
    phx_image_t i = img();
    phx_roi_result_t r = phx_roi_detect(&i, NULL);

    expect_true(r.detected, "horizontal strip detected");
    /* Bounding box within a couple pixels of truth. */
    expect_true(abs((int)r.x - 20) <= 2, "bbox x ~ 20");
    expect_true(abs((int)r.y - 14) <= 2, "bbox y ~ 14");
    expect_true(abs((int)r.w - 80) <= 3, "bbox w ~ 80");
    expect_true(abs((int)r.h - 20) <= 3, "bbox h ~ 20");
    expect_true(fabsf(r.aspect - 4.0f) < 0.7f, "aspect ~ 4");
    expect_true(r.confidence >= 0.8f, "high confidence");

    /* Line ROI is centred within the strip along x, full height. */
    expect_true(r.line_roi.axis == PHX_AXIS_HORIZONTAL, "roi axis horizontal");
    expect_true(r.line_roi.width <= r.w, "roi width within strip");
    expect_true(r.line_roi.x >= r.x &&
                (r.line_roi.x + r.line_roi.width) <= (r.x + r.w + 1),
                "roi inside strip");
    /* central placement: roi centre near strip centre */
    int strip_cx = r.x + r.w / 2;
    int roi_cx = r.line_roi.x + r.line_roi.width / 2;
    expect_true(abs(strip_cx - roi_cx) <= 3, "roi centred along flow axis");
}

static void test_dark_strip_polarity(void) {
    clear(210);                /* bright background */
    rect(30, 10, 60, 26, 30);  /* dark strip */
    phx_image_t i = img();
    phx_roi_config_t c = phx_roi_config_default();
    c.strip_brighter_than_bg = false;
    phx_roi_result_t r = phx_roi_detect(&i, &c);
    expect_true(r.detected, "dark strip detected with inverted polarity");
    expect_true(abs((int)r.w - 60) <= 4, "dark strip width ~ 60");
    expect_true(abs((int)r.h - 26) <= 4, "dark strip height ~ 26");
}

static void test_vertical_strip(void) {
    clear(40);
    rect(50, 6, 18, 38, 200);  /* tall strip */
    phx_image_t i = img();
    phx_roi_config_t c = phx_roi_config_default();
    c.flow_axis = PHX_AXIS_VERTICAL;
    phx_roi_result_t r = phx_roi_detect(&i, &c);
    expect_true(r.detected, "vertical strip detected");
    expect_true(r.line_roi.axis == PHX_AXIS_VERTICAL, "roi axis vertical");
    /* central placement along y */
    int strip_cy = r.y + r.h / 2;
    int roi_cy = r.line_roi.y + r.line_roi.height / 2;
    expect_true(abs(strip_cy - roi_cy) <= 3, "roi centred along vertical flow axis");
}

static void test_blank_frame_not_detected(void) {
    clear(128);                /* uniform — no strip */
    phx_image_t i = img();
    phx_roi_result_t r = phx_roi_detect(&i, NULL);
    expect_true(!r.detected, "uniform frame yields no detection");
}

static void test_aspect_rejects_square_blob(void) {
    clear(40);
    rect(40, 12, 24, 24, 200); /* square blob: aspect ~1, below min_aspect */
    phx_image_t i = img();
    phx_roi_result_t r = phx_roi_detect(&i, NULL);
    expect_true(!r.detected, "square blob rejected by aspect gate");
}

static void test_guards(void) {
    phx_roi_result_t r = phx_roi_detect(NULL, NULL);
    expect_true(!r.detected, "null image not detected");
    phx_image_t e = { .pixels = buf, .width = 0, .height = 0 };
    r = phx_roi_detect(&e, NULL);
    expect_true(!r.detected, "zero-dim image not detected");
}

static void test_detect_with_lens_helper(void) {
    static uint8_t scratch[W * H];
    clear(40);
    rect(20, 14, 80, 20, 200);
    phx_image_t i = img();
    phx_lens_config_t lens = phx_lens_config_identity(W, H);
    lens.enabled = true;

    phx_roi_result_t r = phx_roi_detect_with_lens(&i, &lens, scratch, sizeof(scratch), NULL);
    expect_true(r.detected, "lens helper detects identity-corrected strip");
    expect_true(r.lens_compensated, "lens helper marks compensation");

    r = phx_roi_detect_with_lens(&i, &lens, scratch, sizeof(scratch) - 1U, NULL);
    expect_true(!r.detected, "lens helper rejects undersized scratch");
}

int main(void) {
    test_bright_horizontal_strip();
    test_dark_strip_polarity();
    test_vertical_strip();
    test_blank_frame_not_detected();
    test_aspect_rejects_square_blob();
    test_guards();
    test_detect_with_lens_helper();
    if (failures) {
        fprintf(stderr, "%d roi-detect test(s) failed\n", failures);
        return 1;
    }
    puts("roi-detect tests passed");
    return 0;
}
