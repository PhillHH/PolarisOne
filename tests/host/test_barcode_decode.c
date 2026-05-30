#include <stdio.h>
#include <string.h>

#include "phx_barcode_decode.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

/* ---- mock pixel-decoder backend ----------------------------------------- */

static phx_decode_candidate_t g_mock[PHX_DECODE_MAX_CANDIDATES];
static int g_mock_count;

static int mock_decode(const uint8_t *roi, uint16_t w, uint16_t h, uint8_t ch,
                       phx_decode_candidate_t *out, int max_out, void *user) {
    (void)roi; (void)w; (void)h; (void)ch; (void)user;
    int n = (g_mock_count < max_out) ? g_mock_count : max_out;
    for (int i = 0; i < n; ++i) out[i] = g_mock[i];
    return n;
}

static phx_decode_candidate_t cand(const char *payload,
                                   phx_identity_symbology_t sym,
                                   uint8_t conf, const char *source) {
    phx_decode_candidate_t c;
    memset(&c, 0, sizeof(c));
    size_t i = 0u;
    for (; payload[i] && i + 1u < sizeof(c.payload); ++i) c.payload[i] = payload[i];
    c.payload[i] = '\0';
    c.symbology = sym;
    c.confidence_pct = conf;
    i = 0u;
    for (; source[i] && i + 1u < sizeof(c.source); ++i) c.source[i] = source[i];
    c.source[i] = '\0';
    return c;
}

static void install_mock(int count) {
    g_mock_count = count;
    phx_decode_backend_t b = { mock_decode, NULL };
    phx_decode_backend_set(&b);
}

static phx_decode_request_t cartridge_req(uint8_t min_conf) {
    phx_decode_request_t req;
    memset(&req, 0, sizeof(req));
    req.purpose = PHX_BARCODE_PURPOSE_CARTRIDGE;
    req.min_confidence_pct = min_conf;
    req.width = 1600u;
    req.height = 1200u;
    req.channels = 1u;
    return req;
}

static const char *GS1_A = "(01)04251766300002(17)260529(10)LOT26A(21)SN-123";
static const char *GS1_B = "(01)04251766300002(17)270101(10)LOT26B(21)SN-999";

/* ---- tests --------------------------------------------------------------- */

static void test_no_backend_not_available(void) {
    phx_decode_backend_set(NULL);
    expect_true(!phx_decode_backend_available(), "no backend -> unavailable");

    phx_decode_request_t req = cartridge_req(0u);   /* no ROI, no host candidates */
    phx_decode_result_t r = phx_barcode_decode_run(&req);
    expect_true(r.status == PHX_DECODE_NOT_AVAILABLE, "no backend -> not_available");
    expect_true(!r.accepted && r.selected_index == -1, "not_available not accepted");

    char json[2048];
    int n = phx_barcode_decode_to_json(&r, json, (int)sizeof(json));
    expect_true(n > 0 && strstr(json, "\"status\":\"not_available\""), "json not_available");
    expect_true(strstr(json, "\"selected\":null") != NULL, "json selected null");
}

static void test_multiple_candidates_best_selected(void) {
    g_mock[0] = cand(GS1_A, PHX_ID_SYM_DATAMATRIX, 70u, "roi#1");  /* accept @70 */
    g_mock[1] = cand(GS1_B, PHX_ID_SYM_DATAMATRIX, 95u, "roi#2");  /* accept @95 best */
    g_mock[2] = cand("PCB-BOTTOM:BOT-1", PHX_ID_SYM_CODE128, 99u, "roi#3"); /* wrong role */
    install_mock(3);

    phx_decode_request_t req = cartridge_req(60u);
    phx_decode_result_t r = phx_barcode_decode_run(&req);
    expect_true(r.status == PHX_DECODE_OK && r.accepted, "best candidate accepted");
    expect_true(r.candidate_count == 3, "three candidates considered");
    expect_true(r.accepted_count == 2 && r.rejected_count == 1, "2 accepted / 1 rejected");
    expect_true(r.selected_index == 1, "highest-confidence accepted selected");
    expect_true(strcmp(r.selected.identity.lot, "LOT26B") == 0, "selected lot is LOT26B");
    expect_true(r.selected.confidence_pct == 95u, "selected confidence 95");

    char json[2048];
    int n = phx_barcode_decode_to_json(&r, json, (int)sizeof(json));
    expect_true(n > 0 && strstr(json, "\"accepted\":true"), "json accepted true");
    expect_true(strstr(json, "\"wrong_role\"") != NULL, "rejected pcb listed wrong_role");
}

static void test_low_confidence_rejected(void) {
    g_mock[0] = cand(GS1_A, PHX_ID_SYM_DATAMATRIX, 40u, "low");
    install_mock(1);

    phx_decode_request_t req = cartridge_req(75u);   /* threshold above 40 */
    phx_decode_result_t r = phx_barcode_decode_run(&req);
    expect_true(r.status == PHX_DECODE_NONE_ACCEPTED && !r.accepted,
                "low-confidence -> none accepted");
    expect_true(r.entries[0].status == PHX_BARCODE_ERR_LOW_CONFIDENCE,
                "candidate flagged low_confidence");
    expect_true(r.rejected_count == 1 && r.accepted_count == 0, "all rejected");
}

static void test_factory_pcb_rejected_for_cartridge(void) {
    g_mock[0] = cand("PCB-BOTTOM:BOT-00042", PHX_ID_SYM_CODE128, 96u, "pcb");
    install_mock(1);

    phx_decode_request_t req = cartridge_req(60u);   /* cartridge purpose */
    phx_decode_result_t r = phx_barcode_decode_run(&req);
    expect_true(r.status == PHX_DECODE_NONE_ACCEPTED && !r.accepted,
                "factory pcb rejected for cartridge purpose");
    expect_true(r.entries[0].status == PHX_BARCODE_ERR_WRONG_ROLE,
                "candidate flagged wrong_role");
}

static void test_datamatrix_cartridge_gs1_accepted(void) {
    g_mock[0] = cand(GS1_A, PHX_ID_SYM_DATAMATRIX, 92u, "camera_roi");
    install_mock(1);

    phx_decode_request_t req = cartridge_req(60u);
    phx_decode_result_t r = phx_barcode_decode_run(&req);
    expect_true(r.status == PHX_DECODE_OK && r.accepted, "GS1 DataMatrix cartridge accepted");
    expect_true(r.selected.identity.role == PHX_ID_ROLE_CARTRIDGE, "cartridge role");
    expect_true(r.selected.identity.gs1, "GS1 flag set");
    expect_true(strcmp(r.selected.identity.lot, "LOT26A") == 0, "lot parsed");
}

static void test_json_no_patient_data(void) {
    g_mock[0] = cand(GS1_A, PHX_ID_SYM_DATAMATRIX, 92u, "camera_roi");
    g_mock[1] = cand("PCB-BOTTOM:BOT-1", PHX_ID_SYM_CODE128, 80u, "roi#2");
    install_mock(2);

    phx_decode_request_t req = cartridge_req(60u);
    phx_decode_result_t r = phx_barcode_decode_run(&req);
    char json[2048];
    int n = phx_barcode_decode_to_json(&r, json, (int)sizeof(json));
    expect_true(n > 0, "json emitted");
    expect_true(strstr(json, "\"patientData\":false") != NULL, "json patient-data-free");
    expect_true(strstr(json, "patientName") == NULL && strstr(json, "patientId") == NULL &&
                strstr(json, "birth") == NULL, "json carries no patient fields");
    expect_true(strstr(json, "\"rejected\":[") != NULL, "json has rejected array");
    expect_true(strstr(json, "\"selected\":") != NULL, "json has selected key");
}

/* host-candidate-only path works without a backend */
static void test_host_candidate_without_backend(void) {
    phx_decode_backend_set(NULL);
    phx_decode_candidate_t hc = cand(GS1_A, PHX_ID_SYM_DATAMATRIX, 88u, "host");
    phx_decode_request_t req = cartridge_req(60u);
    req.host_candidates = &hc;
    req.host_candidate_count = 1;
    phx_decode_result_t r = phx_barcode_decode_run(&req);
    expect_true(r.status == PHX_DECODE_OK && r.accepted, "host candidate accepted w/o backend");
    expect_true(r.selected_index == 0, "host candidate selected");
}

/* tie on confidence -> the longer payload wins, even when it comes later */
static void test_confidence_tie_prefers_longer_payload(void) {
    g_mock[0] = cand("role=cartridge;lot=LOT26A", PHX_ID_SYM_DATAMATRIX, 88u, "short");
    g_mock[1] = cand("role=cartridge;lot=LOT26A;ref=CRP001", PHX_ID_SYM_DATAMATRIX, 88u, "long");
    install_mock(2);

    phx_decode_request_t req = cartridge_req(60u);
    phx_decode_result_t r = phx_barcode_decode_run(&req);
    expect_true(r.status == PHX_DECODE_OK && r.accepted, "tie: accepted");
    expect_true(r.accepted_count == 2, "tie: both accepted");
    expect_true(r.selected_index == 1, "tie: longer payload (later index) wins");
    expect_true(strcmp(r.selected.identity.ref, "CRP001") == 0, "tie: longer payload's ref");
}

/* host candidates take precedence: the backend is a fallback, not additive */
static void test_host_candidates_take_precedence_over_backend(void) {
    g_mock[0] = cand("role=cartridge;lot=BACKEND", PHX_ID_SYM_DATAMATRIX, 99u, "backend");
    install_mock(1);
    phx_decode_candidate_t hc = cand(GS1_A, PHX_ID_SYM_DATAMATRIX, 70u, "host");
    phx_decode_request_t req = cartridge_req(60u);
    req.host_candidates = &hc;
    req.host_candidate_count = 1;

    phx_decode_result_t r = phx_barcode_decode_run(&req);
    expect_true(r.candidate_count == 1, "host precedence: backend ignored when host present");
    expect_true(r.accepted && strcmp(r.entries[0].source, "host") == 0,
                "host precedence: host candidate is the one considered");
}

int main(void) {
    test_no_backend_not_available();
    test_multiple_candidates_best_selected();
    test_low_confidence_rejected();
    test_factory_pcb_rejected_for_cartridge();
    test_datamatrix_cartridge_gs1_accepted();
    test_json_no_patient_data();
    test_host_candidate_without_backend();
    test_confidence_tie_prefers_longer_payload();
    test_host_candidates_take_precedence_over_backend();
    if (failures) {
        fprintf(stderr, "%d barcode_decode test(s) failed\n", failures);
        return 1;
    }
    puts("barcode_decode tests passed");
    return 0;
}
