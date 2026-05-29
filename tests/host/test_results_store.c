#include <stdio.h>
#include <string.h>

#include "phx_results_store.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

static phx_result_record_t mk(const char *pid, const char *assay, float v, int64_t ts) {
    phx_result_record_t r = {0};
    strncpy(r.patient_number, pid, sizeof(r.patient_number) - 1);
    strncpy(r.assay_code, assay, sizeof(r.assay_code) - 1);
    r.value = v;
    strncpy(r.unit, "%", sizeof(r.unit) - 1);
    r.ts_unix = ts;
    strncpy(r.qc_verdict, "PASS", sizeof(r.qc_verdict) - 1);
    r.reportable = true;
    strncpy(r.interpretation_status, "normal", sizeof(r.interpretation_status) - 1);
    strncpy(r.interpretation_severity, "ok", sizeof(r.interpretation_severity) - 1);
    strncpy(r.interpretation_label, "optimal", sizeof(r.interpretation_label) - 1);
    strncpy(r.reference_range, "4 - 6.5 %", sizeof(r.reference_range) - 1);
    r.interpretation_status_code = 1;  /* VALID_RANGE (DX365-compatible) */
    return r;
}

static void test_add_list_newest_first(void) {
    phx_results_init();
    expect_true(phx_results_count() == 0, "starts empty");
    expect_true(!phx_results_persistence_enabled(), "default build is RAM-only");
    phx_result_record_t a = mk("111", "HbA1c", 5.4f, 100);
    phx_result_record_t b = mk("0308", "HbA1c", 6.1f, 200);
    uint32_t id_a = phx_results_add(&a);
    uint32_t id_b = phx_results_add(&b);
    expect_true(id_a != 0 && id_b != 0 && id_a != id_b, "unique non-zero ids");
    expect_true(phx_results_count() == 2, "count 2");

    phx_result_record_t out;
    expect_true(phx_results_get_by_index(0, &out) && strcmp(out.patient_number, "0308") == 0,
                "index 0 = newest");
    expect_true(phx_results_get_by_index(1, &out) && strcmp(out.patient_number, "111") == 0,
                "index 1 = older");
}

static void test_get_and_delete_by_id(void) {
    phx_results_init();
    phx_result_record_t a = mk("111", "HbA1c", 5.4f, 100);
    phx_result_record_t b = mk("1201", "HbA1c", 7.0f, 300);
    uint32_t id_a = phx_results_add(&a);
    uint32_t id_b = phx_results_add(&b);

    phx_result_record_t out;
    expect_true(phx_results_get_by_id(id_a, &out) && strcmp(out.patient_number, "111") == 0,
                "get by id");
    /* trash icon: delete the older record */
    expect_true(phx_results_delete_by_id(id_a), "delete by id ok");
    expect_true(phx_results_count() == 1, "count after delete");
    expect_true(!phx_results_get_by_id(id_a, &out), "deleted id gone");
    expect_true(phx_results_get_by_id(id_b, &out), "other id remains");
    expect_true(!phx_results_delete_by_id(99999), "delete unknown id false");
}

static void test_delete_all(void) {
    phx_results_init();
    phx_result_record_t a = mk("111", "HbA1c", 5.4f, 100);
    phx_results_add(&a);
    phx_results_add(&a);
    phx_results_delete_all();
    expect_true(phx_results_count() == 0, "delete-all clears");
}

static void test_pagination(void) {
    phx_results_init();
    for (int i = 0; i < 7; ++i) {
        char pid[8];
        snprintf(pid, sizeof(pid), "%d", i);
        phx_result_record_t r = mk(pid, "HbA1c", (float)i, i);
        phx_results_add(&r);
    }
    phx_result_record_t page[3];
    uint16_t total = 0;
    uint16_t n = phx_results_page(0, 3, page, 3, &total);
    expect_true(n == 3, "page 0 has 3");
    expect_true(total == 3, "7 records / 3 = 3 pages");
    /* newest first: ids 6,5,4 on page 0 */
    expect_true(strcmp(page[0].patient_number, "6") == 0, "page0[0] newest");
    n = phx_results_page(2, 3, page, 3, &total);
    expect_true(n == 1, "last page has 1");
}

static void test_ring_overflow_drops_oldest(void) {
    phx_results_init();
    for (int i = 0; i < PHX_RESULTS_MAX + 5; ++i) {
        char pid[8];
        snprintf(pid, sizeof(pid), "%d", i);
        phx_result_record_t r = mk(pid, "HbA1c", (float)i, i);
        phx_results_add(&r);
    }
    expect_true(phx_results_count() == PHX_RESULTS_MAX, "count capped at MAX");
    phx_result_record_t out;
    /* oldest surviving should be id index 5 (0..4 dropped) -> patient "5" is oldest */
    phx_results_get_by_index((uint16_t)(PHX_RESULTS_MAX - 1), &out);
    expect_true(strcmp(out.patient_number, "5") == 0, "oldest dropped on overflow");
}

static void test_export_json(void) {
    phx_results_init();
    phx_result_record_t a = mk("111", "HbA1c", 5.4f, 1700000000);
    uint32_t id = phx_results_add(&a);
    phx_result_record_t out;
    phx_results_get_by_id(id, &out);
    char buf[512];
    int n = phx_results_export_json(&out, buf, sizeof(buf));
    expect_true(n > 0, "export returns length");
    expect_true(strstr(buf, "\"patientNumber\":\"111\"") != NULL, "json patient");
    expect_true(strstr(buf, "\"assay\":\"HbA1c\"") != NULL, "json assay");
    expect_true(strstr(buf, "\"qc\":\"PASS\"") != NULL, "json qc");
    expect_true(strstr(buf, "\"reportable\":true") != NULL, "json reportable");
    expect_true(strstr(buf, "\"interpretation\"") != NULL, "json interpretation");
    expect_true(strstr(buf, "\"label\":\"optimal\"") != NULL, "json interpretation label");
    expect_true(strstr(buf, "\"referenceRange\":\"4 - 6.5 %\"") != NULL,
                "json reference range");
    expect_true(strstr(buf, "\"statusCode\":1") != NULL,
                "json DX365-compatible numeric statusCode");

    phx_result_record_t q = mk("PT-1", "A\"B", 1.0f, 1700000001);
    strncpy(q.unit, "m\\g", sizeof(q.unit) - 1);
    phx_results_export_json(&q, buf, sizeof(buf));
    expect_true(strstr(buf, "\"assay\":\"A\\\"B\"") != NULL, "json assay escaped");
    expect_true(strstr(buf, "\"unit\":\"m\\\\g\"") != NULL, "json unit escaped");
}

int main(void) {
    test_add_list_newest_first();
    test_get_and_delete_by_id();
    test_delete_all();
    test_pagination();
    test_ring_overflow_drops_oldest();
    test_export_json();
    if (failures) {
        fprintf(stderr, "%d results-store test(s) failed\n", failures);
        return 1;
    }
    puts("results-store tests passed");
    return 0;
}
