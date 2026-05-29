#include <stdio.h>
#include <string.h>

#include "phx_factory_qc.h"
#include "phx_identity.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

/* set all 15 steps to attempted+pass */
static void set_all_pass(phx_fqc_input_t *in) {
    phx_factory_qc_set_barcode(in, PHX_FQC_STEP_BOTTOM_PCB_BARCODE, "BPCB-0001");
    phx_factory_qc_set_barcode(in, PHX_FQC_STEP_TOP_PCB_BARCODE, "TPCB-0001");
    phx_factory_qc_set_barcode(in, PHX_FQC_STEP_CAMERA_PCB_BARCODE, "CPCB-0001");
    phx_factory_qc_set(in, PHX_FQC_STEP_FW_VERSION_READER, true, true, 0);
    phx_factory_qc_set(in, PHX_FQC_STEP_FW_VERSION_DISPLAY, true, true, 0);
    phx_factory_qc_set(in, PHX_FQC_STEP_CALIBRATION_WRITE, true, true, 0);
    phx_factory_qc_set(in, PHX_FQC_STEP_WHITE_REFERENCE, true, true, 0);
    phx_factory_qc_set_qc_value(in, PHX_FQC_STEP_COLORIMETRIC_QC, 20.0f, 18.2f, 21.8f);
    phx_factory_qc_set_qc_value(in, PHX_FQC_STEP_FLUORESCENT_QC, 50.0f, 45.0f, 55.0f);
    phx_factory_qc_set(in, PHX_FQC_STEP_LED_RING, true, true, 0);
    phx_factory_qc_set(in, PHX_FQC_STEP_USB_FLIP, true, true, 0);
    phx_factory_qc_set(in, PHX_FQC_STEP_UPPER_BUTTON, true, true, 0);
    phx_factory_qc_set(in, PHX_FQC_STEP_RESET_BUTTON, true, true, 0);
    phx_factory_qc_set(in, PHX_FQC_STEP_DISPLAY_TOUCH, true, true, 0);
    phx_factory_qc_set_barcode(in, PHX_FQC_STEP_STICKER_UDI, "UDI-12345");
}

static phx_fqc_input_t factory_pro_pass(void) {
    phx_fqc_input_t in = phx_factory_qc_input_default(PHX_FQC_SESSION_FACTORY_FINAL);
    in.fluorescent_required = true;
    strncpy(in.serial, "PO-DEV-001", sizeof(in.serial) - 1);
    strncpy(in.operator_id, "op7", sizeof(in.operator_id) - 1);
    strncpy(in.station_id, "ST-2", sizeof(in.station_id) - 1);
    strncpy(in.fw_reader, "0.3.0", sizeof(in.fw_reader) - 1);
    strncpy(in.fw_display, "0.3.1", sizeof(in.fw_display) - 1);
    strncpy(in.calibration_version, "cal-abc123", sizeof(in.calibration_version) - 1);
    in.counter = 4242;
    set_all_pass(&in);
    return in;
}

static void test_factory_happy_path(void) {
    phx_fqc_input_t in = factory_pro_pass();
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    expect_true(r.verdict == PHX_FQC_PASS, "factory all-pass -> PASS");
    expect_true(r.step_count == PHX_FQC_STEP_COUNT, "all 15 steps present");
    expect_true(r.pass_count == PHX_FQC_STEP_COUNT, "all 15 steps PASS");
    expect_true(r.fail_count == 0 && r.failed_required_count == 0, "no fails");
    expect_true(!r.reportable, "QC run is never reportable");
}

static void test_required_step_missing_fails(void) {
    phx_fqc_input_t in = factory_pro_pass();
    phx_factory_qc_set(&in, PHX_FQC_STEP_UPPER_BUTTON, false, false, 0); /* not performed */
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    expect_true(r.verdict == PHX_FQC_FAIL, "missing required step -> FAIL");
    expect_true(r.steps[PHX_FQC_STEP_UPPER_BUTTON].status == PHX_FQC_FAIL, "step marked FAIL");
    expect_true(r.failed_required_count == 1, "one failed required step");
    expect_true(strlen(r.steps[PHX_FQC_STEP_UPPER_BUTTON].hint) > 0, "fail step has a hint");
}

static void test_required_step_attempted_but_bad_fails(void) {
    phx_fqc_input_t in = factory_pro_pass();
    phx_factory_qc_set(&in, PHX_FQC_STEP_LED_RING, true, false, 7); /* attempted, failed */
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    expect_true(r.steps[PHX_FQC_STEP_LED_RING].status == PHX_FQC_FAIL, "attempted+bad required -> FAIL");
    expect_true(r.steps[PHX_FQC_STEP_LED_RING].error_code == 7, "error code carried");
    expect_true(r.verdict == PHX_FQC_FAIL, "verdict FAIL");
}

static void test_optional_missing_is_skip_or_warn_not_fail(void) {
    /* periodic A-class: only colorimetric required; everything else optional */
    phx_fqc_input_t in = phx_factory_qc_input_default(PHX_FQC_SESSION_PERIODIC);
    in.fluorescent_required = false;
    phx_factory_qc_set_qc_value(&in, PHX_FQC_STEP_COLORIMETRIC_QC, 20.0f, 18.2f, 21.8f);
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    expect_true(r.verdict == PHX_FQC_PASS, "periodic colorimetric ok, rest skipped -> PASS");
    expect_true(r.steps[PHX_FQC_STEP_LED_RING].status == PHX_FQC_SKIP, "optional not attempted -> SKIP");
    expect_true(r.steps[PHX_FQC_STEP_FLUORESCENT_QC].status == PHX_FQC_SKIP,
                "fluorescent not required (A-class) -> SKIP");
    expect_true(r.fail_count == 0, "no fails from optional steps");

    /* an optional step attempted but failing -> WARN, not FAIL */
    phx_factory_qc_set(&in, PHX_FQC_STEP_WHITE_REFERENCE, true, false, 0);
    r = phx_factory_qc_evaluate(&in);
    expect_true(r.steps[PHX_FQC_STEP_WHITE_REFERENCE].status == PHX_FQC_WARN,
                "optional attempted+bad -> WARN");
    expect_true(r.verdict == PHX_FQC_WARN, "optional WARN -> overall WARN, not FAIL");
    expect_true(r.fail_count == 0, "still no fails");
}

static void test_periodic_colorimetric_missing_fails(void) {
    phx_fqc_input_t in = phx_factory_qc_input_default(PHX_FQC_SESSION_PERIODIC);
    /* colorimetric not attempted */
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    expect_true(r.steps[PHX_FQC_STEP_COLORIMETRIC_QC].status == PHX_FQC_FAIL,
                "periodic missing colorimetric -> FAIL");
    expect_true(r.verdict == PHX_FQC_FAIL, "fail-closed on missing required QC");
}

static void test_fluorescent_required_missing_fails(void) {
    /* periodic Pro-class: fluorescent required */
    phx_fqc_input_t in = phx_factory_qc_input_default(PHX_FQC_SESSION_PERIODIC);
    in.fluorescent_required = true;
    phx_factory_qc_set_qc_value(&in, PHX_FQC_STEP_COLORIMETRIC_QC, 20.0f, 18.2f, 21.8f);
    /* fluorescent not attempted */
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    expect_true(r.steps[PHX_FQC_STEP_FLUORESCENT_QC].required, "fluorescent required in Pro mode");
    expect_true(r.steps[PHX_FQC_STEP_FLUORESCENT_QC].status == PHX_FQC_FAIL,
                "missing required fluorescent -> FAIL");
    expect_true(r.verdict == PHX_FQC_FAIL, "verdict FAIL");
}

static void test_qc_value_out_of_tolerance_fails(void) {
    phx_fqc_input_t in = phx_factory_qc_input_default(PHX_FQC_SESSION_PERIODIC);
    phx_factory_qc_set_qc_value(&in, PHX_FQC_STEP_COLORIMETRIC_QC, 25.0f, 18.2f, 21.8f); /* above */
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    expect_true(r.steps[PHX_FQC_STEP_COLORIMETRIC_QC].status == PHX_FQC_FAIL,
                "QC value out of tolerance -> FAIL");
}

static void test_deterministic_ordering(void) {
    phx_fqc_input_t in = factory_pro_pass();
    phx_fqc_report_t a = phx_factory_qc_evaluate(&in);
    phx_fqc_report_t b = phx_factory_qc_evaluate(&in);
    for (int i = 0; i < PHX_FQC_STEP_COUNT; ++i) {
        expect_true(a.steps[i].id == (phx_fqc_step_id_t)i, "step id matches index (ordered)");
        expect_true(a.steps[i].id == b.steps[i].id && a.steps[i].status == b.steps[i].status,
                    "evaluation deterministic");
    }
    expect_true(a.steps[0].id == PHX_FQC_STEP_BOTTOM_PCB_BARCODE, "first step = bottom PCB");
    expect_true(a.steps[PHX_FQC_STEP_COUNT - 1].id == PHX_FQC_STEP_STICKER_UDI,
                "last step = sticker/UDI");
}

static void test_metadata_carried(void) {
    phx_fqc_input_t in = factory_pro_pass();
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    expect_true(strcmp(r.serial, "PO-DEV-001") == 0, "serial carried");
    expect_true(strcmp(r.operator_id, "op7") == 0, "operator carried");
    expect_true(strcmp(r.station_id, "ST-2") == 0, "station carried");
    expect_true(strcmp(r.fw_reader, "0.3.0") == 0, "fw reader carried");
    expect_true(strcmp(r.fw_display, "0.3.1") == 0, "fw display carried");
    expect_true(strcmp(r.calibration_version, "cal-abc123") == 0, "calibration version carried");
    expect_true(r.steps[0].at_counter == 4242, "counter placeholder stamped on steps");
}

static void test_identity_barcode_binding(void) {
    phx_fqc_input_t in = factory_pro_pass();
    phx_identity_t id;

    expect_true(phx_identity_parse(PHX_ID_SYM_CODE128, "PCB-BOTTOM:BOT-00042", &id)
                == PHX_ID_OK, "parse bottom identity for factory QC");
    phx_factory_qc_set_identity(&in, PHX_FQC_STEP_BOTTOM_PCB_BARCODE, &id);
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    expect_true(r.steps[PHX_FQC_STEP_BOTTOM_PCB_BARCODE].status == PHX_FQC_PASS,
                "bottom identity accepted for bottom step");

    phx_factory_qc_set_identity(&in, PHX_FQC_STEP_CAMERA_PCB_BARCODE, &id);
    r = phx_factory_qc_evaluate(&in);
    expect_true(r.steps[PHX_FQC_STEP_CAMERA_PCB_BARCODE].status == PHX_FQC_FAIL,
                "bottom identity rejected for camera step");
    expect_true(r.steps[PHX_FQC_STEP_CAMERA_PCB_BARCODE].error_code == 1001u,
                "wrong identity role error carried");

    expect_true(phx_identity_parse(PHX_ID_SYM_CODE128, "STICKER:PO-UDI-123", &id)
                == PHX_ID_OK, "parse sticker identity for factory QC");
    phx_factory_qc_set_identity(&in, PHX_FQC_STEP_STICKER_UDI, &id);
    r = phx_factory_qc_evaluate(&in);
    expect_true(r.steps[PHX_FQC_STEP_STICKER_UDI].status == PHX_FQC_PASS,
                "reader sticker identity accepted for sticker step");
}

static void test_json_export_no_patient_data(void) {
    phx_fqc_input_t in = factory_pro_pass();
    phx_fqc_report_t r = phx_factory_qc_evaluate(&in);
    char buf[4096];
    int n = phx_factory_qc_report_to_json(&r, buf, (int)sizeof(buf));
    expect_true(n > 0, "json wrote bytes");
    expect_true(strstr(buf, "\"session\":\"factory_final\"") != NULL, "json has session");
    expect_true(strstr(buf, "\"serial\":\"PO-DEV-001\"") != NULL, "json has serial");
    expect_true(strstr(buf, "\"verdict\":\"PASS\"") != NULL, "json has verdict");
    expect_true(strstr(buf, "\"reportable\":false") != NULL, "json marks non-reportable");
    expect_true(strstr(buf, "\"steps\":[") != NULL, "json has steps array");
    /* no patient identifiers of any kind */
    expect_true(strstr(buf, "patient") == NULL && strstr(buf, "Patient") == NULL,
                "json contains NO patient data");
    /* the legitimate step "name" key is fine; only PATIENT identifiers must be absent */
    expect_true(strstr(buf, "patientNumber") == NULL && strstr(buf, "birth") == NULL,
                "json has no patient identifiers (number/birth)");
}

static void test_null_is_fail(void) {
    phx_fqc_report_t r = phx_factory_qc_evaluate(NULL);
    expect_true(r.verdict == PHX_FQC_FAIL, "NULL input -> FAIL report");
    expect_true(!r.reportable, "NULL report non-reportable");
}

int main(void) {
    test_factory_happy_path();
    test_required_step_missing_fails();
    test_required_step_attempted_but_bad_fails();
    test_optional_missing_is_skip_or_warn_not_fail();
    test_periodic_colorimetric_missing_fails();
    test_fluorescent_required_missing_fails();
    test_qc_value_out_of_tolerance_fails();
    test_deterministic_ordering();
    test_metadata_carried();
    test_identity_barcode_binding();
    test_json_export_no_patient_data();
    test_null_is_fail();
    if (failures) {
        fprintf(stderr, "%d factory_qc test(s) failed\n", failures);
        return 1;
    }
    puts("factory_qc tests passed");
    return 0;
}
