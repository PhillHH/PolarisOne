#include <math.h>
#include <stdio.h>

#include "phx_temp_comp.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}
static void expect_near(float a, float b, float tol, const char *name) {
    if (fabsf(a - b) > tol) {
        fprintf(stderr, "FAIL: %s (%.6f vs %.6f)\n", name, a, b);
        failures++;
    }
}

/* ---- environmental classification ---- */
static void test_classify_env(void) {
    phx_temp_comp_cfg_t cfg = phx_temp_comp_cfg_default();
    /* recommended 15..30, absolute 10..40 */
    expect_true(phx_temp_comp_classify_env(&cfg, 25.0f) == PHX_TEMP_ENV_OK,   "25C -> OK");
    expect_true(phx_temp_comp_classify_env(&cfg, 15.0f) == PHX_TEMP_ENV_OK,   "15C boundary -> OK");
    expect_true(phx_temp_comp_classify_env(&cfg, 30.0f) == PHX_TEMP_ENV_OK,   "30C boundary -> OK");
    expect_true(phx_temp_comp_classify_env(&cfg, 12.0f) == PHX_TEMP_ENV_WARN, "12C -> WARN");
    expect_true(phx_temp_comp_classify_env(&cfg, 35.0f) == PHX_TEMP_ENV_WARN, "35C -> WARN");
    expect_true(phx_temp_comp_classify_env(&cfg, 5.0f)  == PHX_TEMP_ENV_FAIL, "5C -> FAIL");
    expect_true(phx_temp_comp_classify_env(&cfg, 45.0f) == PHX_TEMP_ENV_FAIL, "45C -> FAIL");
    expect_true(phx_temp_comp_classify_env(NULL, 25.0f) == PHX_TEMP_ENV_FAIL, "NULL cfg -> FAIL");
    expect_true(phx_temp_comp_classify_env(&cfg, NAN)   == PHX_TEMP_ENV_FAIL, "NaN temp -> FAIL");
}

/* ---- disabled corrections are pass-through ---- */
static void test_disabled_passthrough(void) {
    phx_temp_comp_cfg_t cfg = phx_temp_comp_cfg_default();   /* both off */
    phx_temp_comp_result_t r = phx_temp_comp_apply(&cfg, 1000.0f, 22.0f, 150.0f);
    expect_true(r.valid, "disabled -> valid");
    expect_near(r.temp_factor, 1.0f, 1e-6f, "disabled temp_factor == 1");
    expect_near(r.exposure_factor, 1.0f, 1e-6f, "disabled exposure_factor == 1");
    expect_near(r.corrected_signal, 1000.0f, 1e-3f, "disabled corrected == raw");
    expect_true(r.env_status == PHX_TEMP_ENV_OK, "22C -> OK env");
}

/* ---- temperature compensation math ---- */
static void test_temp_factor(void) {
    phx_temp_comp_cfg_t cfg = phx_temp_comp_cfg_default();
    cfg.temp_comp_enabled = true;
    cfg.t_ref_c = 25.0f;
    cfg.temp_coeff_per_c = 0.02f;   /* +2% signal per +1 C */
    /* 10 C above ref => denom 1.2 => factor 1/1.2 */
    phx_temp_comp_result_t r = phx_temp_comp_apply(&cfg, 1200.0f, 35.0f, 0.0f);
    expect_near(r.temp_factor, 1.0f / 1.2f, 1e-5f, "temp_factor = 1/1.2");
    expect_near(r.corrected_signal, 1200.0f / 1.2f, 1e-2f, "corrected back to ref temp");
    expect_true(r.valid, "temp comp valid");

    /* Below ref: 10 C below => denom 0.8 => factor 1.25 */
    r = phx_temp_comp_apply(&cfg, 800.0f, 15.0f, 0.0f);
    expect_near(r.temp_factor, 1.25f, 1e-5f, "temp_factor below ref");

    /* At ref => factor 1 */
    r = phx_temp_comp_apply(&cfg, 1000.0f, 25.0f, 0.0f);
    expect_near(r.temp_factor, 1.0f, 1e-6f, "at ref -> factor 1");
}

/* ---- exposure normalisation ---- */
static void test_exposure_factor(void) {
    phx_temp_comp_cfg_t cfg = phx_temp_comp_cfg_default();
    cfg.exposure_norm_enabled = true;
    cfg.exposure_ref = 100.0f;
    /* measured at double the exposure => half the normalised signal */
    phx_temp_comp_result_t r = phx_temp_comp_apply(&cfg, 2000.0f, 25.0f, 200.0f);
    expect_near(r.exposure_factor, 0.5f, 1e-6f, "exposure_factor 0.5");
    expect_near(r.corrected_signal, 1000.0f, 1e-3f, "exposure-normalised signal");
    expect_true(r.valid, "exposure norm valid");

    /* exposure_meas <= 0 with normalisation on => invalid, no scaling */
    r = phx_temp_comp_apply(&cfg, 2000.0f, 25.0f, 0.0f);
    expect_true(!r.valid, "zero exposure -> invalid");
    expect_near(r.exposure_factor, 1.0f, 1e-6f, "zero exposure -> factor 1");
}

/* ---- combined temp + exposure ---- */
static void test_combined(void) {
    phx_temp_comp_cfg_t cfg = phx_temp_comp_cfg_default();
    cfg.temp_comp_enabled = true;
    cfg.temp_coeff_per_c = 0.02f;       /* 35C => /1.2 */
    cfg.exposure_norm_enabled = true;
    cfg.exposure_ref = 100.0f;          /* 200 => *0.5 */
    phx_temp_comp_result_t r = phx_temp_comp_apply(&cfg, 2400.0f, 35.0f, 200.0f);
    expect_near(r.corrected_signal, 2400.0f / 1.2f * 0.5f, 1e-2f, "combined correction");
    expect_true(r.valid, "combined valid");
}

/* ---- guards: non-finite inputs and pathological coefficients ---- */
static void test_guards(void) {
    phx_temp_comp_cfg_t cfg = phx_temp_comp_cfg_default();
    cfg.temp_comp_enabled = true;
    cfg.temp_coeff_per_c = 0.02f;

    phx_temp_comp_result_t r = phx_temp_comp_apply(&cfg, NAN, 25.0f, 0.0f);
    expect_true(!r.valid, "NaN signal -> invalid");

    r = phx_temp_comp_apply(&cfg, 1000.0f, INFINITY, 0.0f);
    expect_true(!r.valid, "Inf temp -> invalid");

    /* Pathological coeff drives denom negative => factor clamped, finite. */
    cfg.temp_coeff_per_c = -1.0f;        /* denom = 1 - (t - 25); at 35 => -9 */
    r = phx_temp_comp_apply(&cfg, 1000.0f, 35.0f, 0.0f);
    expect_true(isfinite(r.temp_factor), "clamped temp_factor finite");
    expect_true(r.temp_factor <= 10.0f && r.temp_factor >= 0.1f, "temp_factor within clamp band");
    expect_true(isfinite(r.corrected_signal), "corrected finite under clamp");
}

static void test_strings(void) {
    expect_true(phx_temp_env_status_str(PHX_TEMP_ENV_OK)[0]   == 'o', "ok str");
    expect_true(phx_temp_env_status_str(PHX_TEMP_ENV_WARN)[0] == 'w', "warn str");
    expect_true(phx_temp_env_status_str(PHX_TEMP_ENV_FAIL)[0] == 'f', "fail str");
}

int main(void) {
    test_classify_env();
    test_disabled_passthrough();
    test_temp_factor();
    test_exposure_factor();
    test_combined();
    test_guards();
    test_strings();
    if (failures) {
        fprintf(stderr, "%d temp_comp test(s) failed\n", failures);
        return 1;
    }
    puts("temp_comp tests passed");
    return 0;
}
