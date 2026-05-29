#include <stdio.h>
#include <string.h>

#include "phx_acquire.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

#define W 32
#define H 24
static uint8_t buf[W * H];

/* ---- mock backends ---- */
static int camera_calls;

/* Good camera: structured frame (mean ~120, high std-dev) -> valid. */
static bool cam_good(uint8_t *b, uint16_t w, uint16_t h, void *u) {
    (void)u; ++camera_calls;
    for (uint16_t y = 0; y < h; ++y)
        for (uint16_t x = 0; x < w; ++x)
            b[y * w + x] = (uint8_t)((x * 8 + y * 4) & 0xFF);
    return true;
}
/* Blank camera: flat frame (std-dev 0) -> invalid. */
static bool cam_blank(uint8_t *b, uint16_t w, uint16_t h, void *u) {
    (void)u; ++camera_calls;
    memset(b, 128, (size_t)w * h);
    return true;
}
/* Dead camera: capture fails. */
static bool cam_fail(uint8_t *b, uint16_t w, uint16_t h, void *u) {
    (void)b; (void)w; (void)h; (void)u; ++camera_calls;
    return false;
}

static int synth_calls;
static void synth_ok(uint8_t *b, uint16_t w, uint16_t h, void *u) {
    (void)u; ++synth_calls;
    for (uint16_t i = 0; i < (uint16_t)(w * h); ++i) b[i] = (uint8_t)(60 + (i % 50));
}

static phx_acquire_config_t base(void) {
    phx_acquire_config_t c = phx_acquire_config_default();
    c.synth = synth_ok;
    c.retries = 2;
    return c;
}

static void test_camera_success(void) {
    camera_calls = synth_calls = 0;
    phx_acquire_config_t c = base();
    c.camera = cam_good;
    phx_acquire_result_t r = phx_acquire(&c, buf, W, H);
    expect_true(r.ok && r.source == PHX_ACQUIRE_SOURCE_CAMERA, "good camera -> CAMERA");
    expect_true(r.camera_attempts == 1, "one attempt on first success");
    expect_true(synth_calls == 0, "synthetic not used when camera ok");
    expect_true(r.stddev > 3.0f, "frame has structure");
}

static void test_camera_fail_falls_back(void) {
    camera_calls = synth_calls = 0;
    phx_acquire_config_t c = base();
    c.camera = cam_fail;
    phx_acquire_result_t r = phx_acquire(&c, buf, W, H);
    expect_true(r.ok && r.source == PHX_ACQUIRE_SOURCE_SYNTHETIC, "failed camera -> SYNTHETIC");
    expect_true(camera_calls == 3, "tried camera retries+1 times");
    expect_true(synth_calls == 1, "synthetic generated once");
}

static void test_blank_frame_rejected_then_fallback(void) {
    camera_calls = synth_calls = 0;
    phx_acquire_config_t c = base();
    c.camera = cam_blank;   /* captures but flat -> invalid */
    phx_acquire_result_t r = phx_acquire(&c, buf, W, H);
    expect_true(r.source == PHX_ACQUIRE_SOURCE_SYNTHETIC, "blank frame rejected -> fallback");
    expect_true(camera_calls == 3, "blank frame retried");
}

static void test_production_no_fallback(void) {
    camera_calls = synth_calls = 0;
    phx_acquire_config_t c = base();
    c.camera = cam_fail;
    c.allow_synthetic_fallback = false;     /* production */
    phx_acquire_result_t r = phx_acquire(&c, buf, W, H);
    expect_true(!r.ok && r.source == PHX_ACQUIRE_SOURCE_NONE,
                "production: failed camera + no fallback -> NONE (no fabricated result)");
    expect_true(synth_calls == 0, "no synthetic in production");
}

static void test_no_camera_uses_synthetic(void) {
    camera_calls = synth_calls = 0;
    phx_acquire_config_t c = base();
    c.camera = NULL;                        /* no camera installed yet */
    phx_acquire_result_t r = phx_acquire(&c, buf, W, H);
    expect_true(r.ok && r.source == PHX_ACQUIRE_SOURCE_SYNTHETIC, "no camera -> synthetic (bring-up)");
}

static void test_guards(void) {
    phx_acquire_config_t c = base();
    c.camera = cam_good;
    phx_acquire_result_t r = phx_acquire(&c, NULL, W, H);
    expect_true(!r.ok, "null buffer -> not ok");
    r = phx_acquire(NULL, buf, W, H);
    expect_true(!r.ok, "null cfg -> not ok");
    expect_true(strcmp(phx_acquire_source_str(PHX_ACQUIRE_SOURCE_CAMERA), "camera") == 0,
                "source string");
}

int main(void) {
    test_camera_success();
    test_camera_fail_falls_back();
    test_blank_frame_rejected_then_fallback();
    test_production_no_fallback();
    test_no_camera_uses_synthetic();
    test_guards();
    if (failures) {
        fprintf(stderr, "%d acquire test(s) failed\n", failures);
        return 1;
    }
    puts("acquire tests passed");
    return 0;
}
