#include <math.h>
#include <stdio.h>
#include <string.h>

#include "phx_lens.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

#define W 10
#define H 8

static uint8_t src_buf[W * H];
static uint8_t dst_buf[W * H];

static phx_image_t test_image(void) {
    for (uint16_t y = 0; y < H; ++y) {
        for (uint16_t x = 0; x < W; ++x) {
            src_buf[(uint32_t)y * W + x] = (uint8_t)(x * 10U + y * 3U);
        }
    }
    return (phx_image_t){ .pixels = src_buf, .width = W, .height = H };
}

static void test_disabled_copies_exactly(void) {
    phx_image_t img = test_image();
    memset(dst_buf, 0, sizeof(dst_buf));
    phx_lens_config_t cfg = phx_lens_config_identity(W, H);
    cfg.enabled = false;

    phx_lens_result_t r = phx_lens_undistort_image(&img, &cfg, dst_buf, sizeof(dst_buf));
    expect_true(r.valid, "disabled lens result valid");
    expect_true(!r.applied, "disabled lens not marked applied");
    expect_true(r.pixels_written == W * H, "disabled lens writes all pixels");
    expect_true(memcmp(src_buf, dst_buf, sizeof(src_buf)) == 0, "disabled lens exact copy");
}

static void test_identity_point(void) {
    phx_lens_config_t cfg = phx_lens_config_identity(100, 80);
    float sx = 0.0f;
    float sy = 0.0f;
    expect_true(phx_lens_undistort_point(&cfg, 12.5f, 7.0f, &sx, &sy),
                "identity point maps");
    expect_true(fabsf(sx - 12.5f) < 0.0001f, "identity x unchanged");
    expect_true(fabsf(sy - 7.0f) < 0.0001f, "identity y unchanged");
}

static void test_radial_direction(void) {
    phx_lens_config_t cfg = phx_lens_config_identity(100, 80);
    cfg.enabled = true;
    cfg.cx = 50.0f;
    cfg.cy = 40.0f;
    cfg.scale = 50.0f;

    float sx_barrel = 0.0f;
    float sy_barrel = 0.0f;
    cfg.k1 = -0.10f;
    expect_true(phx_lens_undistort_point(&cfg, 80.0f, 40.0f, &sx_barrel, &sy_barrel),
                "barrel point maps");
    expect_true(sx_barrel < 80.0f, "negative k1 pulls source toward center");
    expect_true(fabsf(sy_barrel - 40.0f) < 0.001f, "centerline y stable");

    float sx_pin = 0.0f;
    float sy_pin = 0.0f;
    cfg.k1 = 0.10f;
    expect_true(phx_lens_undistort_point(&cfg, 80.0f, 40.0f, &sx_pin, &sy_pin),
                "pincushion point maps");
    expect_true(sx_pin > 80.0f, "positive k1 pushes source away from center");
}

static void test_guards(void) {
    phx_image_t img = test_image();
    phx_lens_config_t cfg = phx_lens_config_identity(W, H);
    cfg.enabled = true;
    cfg.scale = 0.0f;
    expect_true(!phx_lens_config_is_valid(&cfg, W, H), "zero scale invalid");

    cfg = phx_lens_config_identity(W, H);
    cfg.enabled = true;
    cfg.k1 = NAN;
    expect_true(!phx_lens_config_is_valid(&cfg, W, H), "nan coefficient invalid");

    cfg = phx_lens_config_identity(W, H);
    cfg.enabled = true;
    phx_lens_result_t r = phx_lens_undistort_image(&img, &cfg, dst_buf,
                                                   (uint32_t)sizeof(dst_buf) - 1U);
    expect_true(!r.valid, "small dst capacity rejected");
}

static void test_enabled_image_writes_all_pixels(void) {
    phx_image_t img = test_image();
    phx_lens_config_t cfg = phx_lens_config_identity(W, H);
    cfg.enabled = true;
    cfg.k1 = -0.03f;
    cfg.p1 = 0.002f;
    memset(dst_buf, 0, sizeof(dst_buf));

    phx_lens_result_t r = phx_lens_undistort_image(&img, &cfg, dst_buf, sizeof(dst_buf));
    expect_true(r.valid, "enabled lens result valid");
    expect_true(r.applied, "enabled lens marked applied");
    expect_true(r.pixels_written == W * H, "enabled lens writes all pixels");
    expect_true(dst_buf[0] <= 255, "enabled output byte bounded");
}

int main(void) {
    test_disabled_copies_exactly();
    test_identity_point();
    test_radial_direction();
    test_guards();
    test_enabled_image_writes_all_pixels();
    if (failures) {
        fprintf(stderr, "%d lens test(s) failed\n", failures);
        return 1;
    }
    puts("lens tests passed");
    return 0;
}
