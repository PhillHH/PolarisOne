#pragma once

/*
 * Polaris One display result view model.
 *
 * Parses compact Reader->Display JSON lines into a small, renderer-friendly
 * structure. The module is pure C and host-testable; it does not own
 * diagnostics, thresholds, or clinical logic.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_RESULTS_VIEW_MAX_RECORDS 4
#define PHX_RESULTS_VIEW_ASSAY_LEN   16
#define PHX_RESULTS_VIEW_UNIT_LEN    12
#define PHX_RESULTS_VIEW_QC_LEN       8
#define PHX_RESULTS_VIEW_TEXT_LEN    24
#define PHX_RESULTS_VIEW_RANGE_LEN   40

typedef enum {
    PHX_RESULTS_VIEW_NONE = 0,
    PHX_RESULTS_VIEW_DETAIL,
    PHX_RESULTS_VIEW_LIST,
} phx_results_view_mode_t;

typedef struct {
    uint32_t record_id;
    float    value;
    char     assay[PHX_RESULTS_VIEW_ASSAY_LEN];
    char     unit[PHX_RESULTS_VIEW_UNIT_LEN];
    char     qc[PHX_RESULTS_VIEW_QC_LEN];
    char     status[PHX_RESULTS_VIEW_TEXT_LEN];
    char     severity[PHX_RESULTS_VIEW_TEXT_LEN];
    char     label[PHX_RESULTS_VIEW_TEXT_LEN];
    char     reference_range[PHX_RESULTS_VIEW_RANGE_LEN];
    bool     reportable;
} phx_results_view_record_t;

typedef struct {
    phx_results_view_mode_t mode;
    phx_results_view_record_t detail;
    phx_results_view_record_t records[PHX_RESULTS_VIEW_MAX_RECORDS];
    uint16_t count;
    uint16_t total_count;
    uint16_t page;
    uint16_t total_pages;
    uint8_t selected;
} phx_results_view_t;

void phx_results_view_init(phx_results_view_t *view);
void phx_results_view_clear(phx_results_view_t *view);
bool phx_results_view_visible(const phx_results_view_t *view);

/* Applies Reader->Display lines:
 *   {"op":"result_detail",...}
 *   {"op":"results_list",...,"r0Id":...}
 * Also accepts the Reader's verbose MEASURE_DONE line as a fallback.
 */
bool phx_results_view_apply_reader_line(phx_results_view_t *view, const char *line);

const char *phx_results_view_mode_str(phx_results_view_mode_t mode);

#ifdef __cplusplus
}
#endif
