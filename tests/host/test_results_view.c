#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "phx_results_view.h"

static void expect(int condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(1);
    }
}

int main(void) {
    phx_results_view_t view;
    phx_results_view_init(&view);
    expect(!phx_results_view_visible(&view), "new view hidden");

    const char *detail =
        "{\"op\":\"result_detail\",\"recordId\":7,\"assay\":\"HbA1c\","
        "\"value\":6.200,\"unit\":\"%\",\"qc\":\"PASS\","
        "\"status\":\"normal\",\"severity\":\"ok\",\"label\":\"optimal\","
        "\"referenceRange\":\"4 - 6.5 %\",\"reportable\":true}";
    expect(phx_results_view_apply_reader_line(&view, detail), "detail applied");
    expect(view.mode == PHX_RESULTS_VIEW_DETAIL, "detail mode");
    expect(view.detail.record_id == 7, "record id parsed");
    expect(strcmp(view.detail.assay, "HbA1c") == 0, "assay parsed");
    expect(view.detail.value > 6.19f && view.detail.value < 6.21f, "value parsed");
    expect(view.detail.reportable, "reportable parsed");
    expect(strcmp(view.detail.severity, "ok") == 0, "severity parsed");

    const char *measure_done =
        "{\"device\":\"reader\",\"event\":\"MEASURE_DONE\","
        "\"concentration\":12.300,\"qc\":{\"verdict\":\"FAIL\"},"
        "\"reportable\":false,\"interpretation\":{\"status\":\"invalid\","
        "\"severity\":\"alert\",\"label\":\"invalid\","
        "\"referenceRange\":\"4 - 6.5 %\"},\"resultRecordId\":8}";
    expect(phx_results_view_apply_reader_line(&view, measure_done), "MEASURE_DONE applied");
    expect(view.mode == PHX_RESULTS_VIEW_DETAIL, "MEASURE_DONE detail mode");
    expect(view.detail.record_id == 8, "MEASURE_DONE record id");
    expect(!view.detail.reportable, "MEASURE_DONE reportable false");
    expect(strcmp(view.detail.qc, "FAIL") == 0, "nested qc verdict fallback");

    const char *list =
        "{\"op\":\"results_list\",\"count\":2,\"page\":0,\"totalPages\":1,"
        "\"r0Id\":8,\"r0Assay\":\"CRP\",\"r0Value\":12.3,"
        "\"r0Unit\":\"mg/L\",\"r0Qc\":\"FAIL\",\"r0Severity\":\"alert\","
        "\"r0Label\":\"invalid\",\"r0Reportable\":false,"
        "\"r1Id\":7,\"r1Assay\":\"HbA1c\",\"r1Value\":6.2,"
        "\"r1Unit\":\"%\",\"r1Qc\":\"PASS\",\"r1Severity\":\"ok\","
        "\"r1Label\":\"optimal\",\"r1Reportable\":true}";
    expect(phx_results_view_apply_reader_line(&view, list), "list applied");
    expect(view.mode == PHX_RESULTS_VIEW_LIST, "list mode");
    expect(view.total_count == 2, "total count parsed");
    expect(view.count == 2, "record count parsed");
    expect(view.records[0].record_id == 8, "first list record");
    expect(!view.records[0].reportable, "first reportable false");
    expect(view.records[1].record_id == 7, "second list record");
    expect(strcmp(view.records[1].label, "optimal") == 0, "second label");

    phx_results_view_clear(&view);
    expect(!phx_results_view_visible(&view), "clear hides view");

    puts("results view tests passed");
    return 0;
}
