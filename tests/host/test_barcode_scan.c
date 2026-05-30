#include <stdio.h>
#include <string.h>

#include "phx_barcode_scan.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static phx_barcode_scan_input_t base_scan(const char *payload) {
    phx_barcode_scan_input_t in;
    memset(&in, 0, sizeof(in));
    in.payload = payload;
    in.symbology = PHX_ID_SYM_DATAMATRIX;
    in.confidence_pct = 92u;
    in.min_confidence_pct = 65u;
    in.purpose = PHX_BARCODE_PURPOSE_CARTRIDGE;
    in.source = "camera_roi";
    in.image_width = 1600u;
    in.image_height = 1200u;
    in.bbox_x = 100u;
    in.bbox_y = 200u;
    in.bbox_w = 240u;
    in.bbox_h = 120u;
    return in;
}

static void test_accepts_cartridge_gs1(void) {
    phx_barcode_scan_input_t in =
        base_scan("(01)04251766300002(17)260529(10)LOT26A(21)SN-123");
    phx_barcode_scan_result_t r = phx_barcode_scan_evaluate(&in);
    expect_true(r.status == PHX_BARCODE_OK, "cartridge scan accepted");
    expect_true(r.accepted, "accepted flag");
    expect_true(r.identity.role == PHX_ID_ROLE_CARTRIDGE, "identity cartridge role");
    expect_true(strcmp(r.identity.lot, "LOT26A") == 0, "lot parsed");
    expect_true(r.confidence_pct == 92u && r.min_confidence_pct == 65u,
                "confidence copied");

    char json[1536];
    int n = phx_barcode_scan_to_json(&r, json, sizeof(json));
    expect_true(n > 0, "barcode json emitted");
    expect_true(strstr(json, "\"accepted\":true") != NULL, "json accepted true");
    expect_true(strstr(json, "\"purpose\":\"cartridge\"") != NULL, "json purpose");
    expect_true(strstr(json, "\"patientData\":false") != NULL, "json patient-data-free");
    expect_true(strstr(json, "patientName") == NULL && strstr(json, "patientId") == NULL,
                "json no patient fields");
}

static void test_rejects_low_confidence(void) {
    phx_barcode_scan_input_t in = base_scan("role=cartridge;lot=LOT26A;ref=CRP001");
    in.confidence_pct = 40u;
    in.min_confidence_pct = 75u;
    phx_barcode_scan_result_t r = phx_barcode_scan_evaluate(&in);
    expect_true(r.status == PHX_BARCODE_ERR_LOW_CONFIDENCE, "low confidence rejected");
    expect_true(!r.accepted, "low confidence accepted false");
}

static void test_rejects_wrong_role_for_cartridge(void) {
    phx_barcode_scan_input_t in = base_scan("PCB-BOTTOM:BOT-00042");
    in.symbology = PHX_ID_SYM_CODE128;
    phx_barcode_scan_result_t r = phx_barcode_scan_evaluate(&in);
    expect_true(r.status == PHX_BARCODE_ERR_WRONG_ROLE, "wrong role rejected");
    expect_true(r.identity.role == PHX_ID_ROLE_PCB_BOTTOM, "wrong role still parsed");
}

static void test_accepts_factory_pcb_scan(void) {
    phx_barcode_scan_input_t in = base_scan("CAMERA-PCB:CAM-007");
    in.symbology = PHX_ID_SYM_CODE128;
    in.purpose = PHX_BARCODE_PURPOSE_FACTORY_PCB;
    phx_barcode_scan_result_t r = phx_barcode_scan_evaluate(&in);
    expect_true(r.status == PHX_BARCODE_OK, "factory pcb accepted");
    expect_true(r.identity.role == PHX_ID_ROLE_PCB_CAMERA, "camera pcb role");
    expect_true(strcmp(r.identity.serial, "CAM-007") == 0, "camera pcb serial");
}

static void test_rejects_unsupported_and_empty(void) {
    phx_barcode_scan_input_t in = base_scan("");
    phx_barcode_scan_result_t r = phx_barcode_scan_evaluate(&in);
    expect_true(r.status == PHX_BARCODE_ERR_EMPTY, "empty rejected");

    in = base_scan("role=cartridge;lot=LOT26A;ref=CRP001");
    in.symbology = PHX_ID_SYM_UNKNOWN;
    r = phx_barcode_scan_evaluate(&in);
    expect_true(r.status == PHX_BARCODE_ERR_UNSUPPORTED_SYMBOLOGY,
                "unsupported symbology rejected");
}

static void test_purpose_parser(void) {
    phx_barcode_purpose_t p = PHX_BARCODE_PURPOSE_ANY;
    expect_true(phx_barcode_purpose_from_str("sticker", &p) &&
                p == PHX_BARCODE_PURPOSE_READER_STICKER,
                "sticker purpose");
    expect_true(phx_barcode_purpose_from_str("pcb", &p) &&
                p == PHX_BARCODE_PURPOSE_FACTORY_PCB,
                "pcb purpose");
    expect_true(!phx_barcode_purpose_from_str("diagnosis", &p),
                "unknown purpose rejected");
}

int main(void) {
    test_accepts_cartridge_gs1();
    test_rejects_low_confidence();
    test_rejects_wrong_role_for_cartridge();
    test_accepts_factory_pcb_scan();
    test_rejects_unsupported_and_empty();
    test_purpose_parser();
    if (failures) {
        fprintf(stderr, "%d barcode_scan test(s) failed\n", failures);
        return 1;
    }
    puts("barcode_scan tests passed");
    return 0;
}
