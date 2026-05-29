#include <stdio.h>

#include "phx_qc.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

/* An all-good input that should evaluate to PASS. Each test mutates one
 * field to exercise a specific QC condition. */
static phx_qc_input_t good_input(void) {
    phx_qc_input_t in = phx_qc_input_default();
    in.image_quality_passed = true;
    in.image_quality_score  = 0.9f;
    in.image_quality_flags  = 0;
    in.control_detected     = true;
    in.control_snr          = 12.0f;
    in.test_detected        = true;
    in.measurement_error    = PHX_MEAS_OK;
    in.calibration_valid    = true;
    in.calibration_stored   = true;
    in.calibration_stale    = false;
    in.cartridge_present    = true;
    in.metadata_present     = true;
    in.cartridge_expired    = false;
    in.color_chart_checked  = true;
    in.color_chart_valid    = true;
    in.color_chart_drift    = 0.02f;
    in.battery_valid        = true;
    in.charging             = false;
    in.battery_pct          = 80;
    in.camera_ok            = true;
    in.nfc_ok               = true;
    in.battery_probe_ok     = true;
    return in;
}

static void test_good_result_passes(void) {
    phx_qc_input_t in = good_input();
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_PASS, "good result -> PASS");
    expect_true(!r.block_reportable_result, "good result reportable");
    expect_true(r.flags == 0, "good result no flags");
    expect_true(r.qc_score > 0.9f, "good result high score");
    expect_true(r.hint == PHX_QC_HINT_NONE, "good result no hint");
}

static void test_bad_image_fails(void) {
    phx_qc_input_t in = good_input();
    in.image_quality_passed = false;
    in.image_quality_score  = 0.2f;
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_FAIL, "bad image -> FAIL");
    expect_true(r.block_reportable_result, "bad image blocks result");
    expect_true((r.flags & PHX_QC_FLAG_IMAGE_QUALITY) != 0, "bad image flag");
    expect_true(r.hint == PHX_QC_HINT_RECAPTURE_IMAGE, "bad image -> recapture hint");
}

static void test_missing_control_fails(void) {
    phx_qc_input_t in = good_input();
    in.control_detected = false;
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_FAIL, "missing control -> FAIL");
    expect_true(r.block_reportable_result, "missing control blocks result");
    expect_true((r.flags & PHX_QC_FLAG_NO_CONTROL_LINE) != 0, "no-control flag");
    expect_true(r.hint == PHX_QC_HINT_RERUN_TEST, "missing control -> rerun hint");
}

static void test_invalid_calibration_fails(void) {
    phx_qc_input_t in = good_input();
    in.calibration_valid = false;
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_FAIL, "invalid calibration -> FAIL");
    expect_true((r.flags & PHX_QC_FLAG_CALIBRATION_INVALID) != 0, "calibration-invalid flag");
    expect_true(r.hint == PHX_QC_HINT_RECALIBRATE, "invalid calibration -> recalibrate hint");
}

static void test_cartridge_missing_fails(void) {
    phx_qc_input_t in = good_input();
    in.cartridge_present = false;
    in.metadata_present  = false;
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_FAIL, "cartridge missing -> FAIL");
    expect_true((r.flags & PHX_QC_FLAG_CARTRIDGE_MISSING) != 0, "cartridge-missing flag");
    expect_true(r.hint == PHX_QC_HINT_CHECK_CARTRIDGE, "cartridge missing -> check hint");

    /* If the flow does not require a cartridge, the same input must not fail
     * on that account. */
    in.require_cartridge = false;
    in.require_metadata  = false;
    r = phx_qc_evaluate(&in);
    expect_true((r.flags & PHX_QC_FLAG_CARTRIDGE_MISSING) == 0,
                "no cartridge flag when not required");
}

static void test_low_battery_warns(void) {
    phx_qc_input_t in = good_input();
    in.battery_pct = 12;          /* between critical(5) and low(15) */
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_WARN, "low battery -> WARN");
    expect_true(!r.block_reportable_result, "low battery still reportable");
    expect_true((r.flags & PHX_QC_FLAG_LOW_BATTERY) != 0, "low-battery flag");
    expect_true(r.hint == PHX_QC_HINT_CHARGE_BATTERY, "low battery -> charge hint");
}

static void test_critical_battery_fails(void) {
    phx_qc_input_t in = good_input();
    in.battery_pct = 3;           /* <= critical */
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_FAIL, "critical battery -> FAIL");
    expect_true((r.flags & PHX_QC_FLAG_CRITICAL_BATTERY) != 0, "critical-battery flag");

    /* Charging at critical level must not block (powered externally). */
    in.charging = true;
    r = phx_qc_evaluate(&in);
    expect_true((r.flags & PHX_QC_FLAG_CRITICAL_BATTERY) == 0,
                "no critical-battery block while charging");
}

static void test_stale_and_unsaved_calibration_warn(void) {
    phx_qc_input_t in = good_input();
    in.calibration_stale = true;
    in.calibration_stored = false;
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_WARN, "stale/unsaved calibration -> WARN (not FAIL)");
    expect_true((r.flags & PHX_QC_FLAG_CALIBRATION_STALE) != 0, "stale flag");
    expect_true((r.flags & PHX_QC_FLAG_CALIBRATION_UNSAVED) != 0, "unsaved flag");
    expect_true(!r.block_reportable_result, "stale calibration still reportable");
}

static void test_measurement_error_fails(void) {
    phx_qc_input_t in = good_input();
    in.measurement_error = PHX_MEAS_ERR_SATURATED;
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_FAIL, "measurement error -> FAIL");
    expect_true((r.flags & PHX_QC_FLAG_MEASUREMENT_ERROR) != 0, "measurement-error flag");
}

static void test_hardware_and_optical_fail(void) {
    phx_qc_input_t in = good_input();
    in.camera_ok = false;
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true((r.flags & PHX_QC_FLAG_HARDWARE_FAULT) != 0 && r.verdict == PHX_QC_FAIL,
                "camera probe fail -> HARDWARE_FAULT FAIL");
    expect_true(r.hint == PHX_QC_HINT_SERVICE_REQUIRED, "hardware fault -> service hint");

    in = good_input();
    in.color_chart_checked = true;
    in.color_chart_valid   = false;
    r = phx_qc_evaluate(&in);
    expect_true((r.flags & PHX_QC_FLAG_OPTICAL_DRIFT) != 0 && r.verdict == PHX_QC_FAIL,
                "optical drift -> FAIL");
}

static void test_null_is_fail(void) {
    phx_qc_result_t r = phx_qc_evaluate(NULL);
    expect_true(r.verdict == PHX_QC_FAIL && r.block_reportable_result, "null input -> FAIL");
}

static void test_default_is_fail_closed(void) {
    phx_qc_input_t in = phx_qc_input_default();
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_FAIL, "default input fail-closed");
}

static void test_synthetic_frame_not_reportable(void) {
    /* An otherwise-perfect run from a SYNTHETIC frame must not be reportable
     * when a real optical read is required (production / Class A). */
    phx_qc_input_t in = good_input();
    in.frame_synthetic = true;       /* came from the bring-up fallback */
    in.require_real_frame = true;
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_FAIL, "synthetic frame -> FAIL");
    expect_true(r.block_reportable_result, "synthetic frame blocks reportable result");
    expect_true((r.flags & PHX_QC_FLAG_SYNTHETIC_FRAME) != 0, "synthetic-frame flag set");

    /* Bring-up may explicitly allow it (require_real_frame = false). */
    in.require_real_frame = false;
    r = phx_qc_evaluate(&in);
    expect_true((r.flags & PHX_QC_FLAG_SYNTHETIC_FRAME) == 0,
                "synthetic allowed when real frame not required");
    expect_true(r.verdict != PHX_QC_FAIL, "bring-up synthetic can pass");
}

static void test_environment_out_of_range_fails(void) {
    phx_qc_input_t in = good_input();
    in.environment_checked      = true;
    in.environment_out_of_range = true;   /* temp outside absolute range */
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_FAIL, "env out-of-range -> FAIL");
    expect_true(r.block_reportable_result, "env out-of-range blocks result");
    expect_true((r.flags & PHX_QC_FLAG_ENV_TEMP_FAIL) != 0, "env-temp-fail flag");
    expect_true(r.hint == PHX_QC_HINT_CHECK_ENVIRONMENT, "env fail -> check-environment hint");
}

static void test_environment_marginal_warns(void) {
    phx_qc_input_t in = good_input();
    in.environment_checked  = true;
    in.environment_marginal = true;       /* outside recommended, within absolute */
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_WARN, "env marginal -> WARN");
    expect_true(!r.block_reportable_result, "env marginal still reportable");
    expect_true((r.flags & PHX_QC_FLAG_ENV_TEMP_WARN) != 0, "env-temp-warn flag");
    expect_true(r.qc_score < 0.9f, "env marginal lowers score");
}

static void test_environment_not_checked_ignored(void) {
    /* A reader without a temperature sensor (environment_checked == false)
     * must not have results withheld, even if the out-of-range bool happens
     * to be set. */
    phx_qc_input_t in = good_input();
    in.environment_checked      = false;
    in.environment_out_of_range = true;
    in.environment_marginal     = true;
    phx_qc_result_t r = phx_qc_evaluate(&in);
    expect_true(r.verdict == PHX_QC_PASS, "env not checked -> ignored, PASS");
    expect_true((r.flags & (PHX_QC_FLAG_ENV_TEMP_FAIL | PHX_QC_FLAG_ENV_TEMP_WARN)) == 0,
                "no env flags when not checked");
    expect_true(r.qc_score > 0.9f, "score unaffected when env not checked");
}

int main(void) {
    test_good_result_passes();
    test_bad_image_fails();
    test_missing_control_fails();
    test_invalid_calibration_fails();
    test_cartridge_missing_fails();
    test_low_battery_warns();
    test_critical_battery_fails();
    test_stale_and_unsaved_calibration_warn();
    test_measurement_error_fails();
    test_hardware_and_optical_fail();
    test_null_is_fail();
    test_default_is_fail_closed();
    test_synthetic_frame_not_reportable();
    test_environment_out_of_range_fails();
    test_environment_marginal_warns();
    test_environment_not_checked_ignored();
    if (failures) {
        fprintf(stderr, "%d QC test(s) failed\n", failures);
        return 1;
    }
    puts("qc tests passed");
    return 0;
}
