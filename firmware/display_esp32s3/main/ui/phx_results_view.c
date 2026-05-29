#include "phx_results_view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "phoenix_protocol.h"

static void copy_text(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    if (!src) src = "";
    size_t n = strnlen(src, cap - 1u);
    memcpy(dst, src, n);
    dst[n] = 0;
}

static bool json_get_string(const char *line, const char *key,
                            char *dst, size_t dst_cap) {
    if (!line || !key || !dst || dst_cap == 0) return false;

    char pattern[48];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\":\"", key);
    if (n <= 0 || n >= (int)sizeof(pattern)) return false;

    const char *p = strstr(line, pattern);
    if (!p) return false;
    p += (size_t)n;

    size_t o = 0;
    while (*p && *p != '"' && o + 1u < dst_cap) {
        if (*p == '\\' && p[1]) {
            ++p;
        }
        dst[o++] = *p++;
    }
    dst[o] = 0;
    return *p == '"';
}

static bool json_get_u32(const char *line, const char *key, uint32_t *out) {
    if (!line || !key || !out) return false;
    char pattern[48];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    if (n <= 0 || n >= (int)sizeof(pattern)) return false;

    const char *p = strstr(line, pattern);
    if (!p) return false;
    p += (size_t)n;
    char *end = NULL;
    unsigned long v = strtoul(p, &end, 10);
    if (end == p) return false;
    *out = (uint32_t)v;
    return true;
}

static bool json_get_float(const char *line, const char *key, float *out) {
    if (!line || !key || !out) return false;
    char pattern[48];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    if (n <= 0 || n >= (int)sizeof(pattern)) return false;

    const char *p = strstr(line, pattern);
    if (!p) return false;
    p += (size_t)n;
    char *end = NULL;
    float v = strtof(p, &end);
    if (end == p) return false;
    *out = v;
    return true;
}

static bool json_get_bool(const char *line, const char *key, bool *out) {
    if (!line || !key || !out) return false;
    char pattern[48];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    if (n <= 0 || n >= (int)sizeof(pattern)) return false;

    const char *p = strstr(line, pattern);
    if (!p) return false;
    p += (size_t)n;
    if (strncmp(p, "true", 4) == 0) {
        *out = true;
        return true;
    }
    if (strncmp(p, "false", 5) == 0) {
        *out = false;
        return true;
    }
    return false;
}

static void default_record(phx_results_view_record_t *rec) {
    if (!rec) return;
    memset(rec, 0, sizeof(*rec));
    copy_text(rec->assay, sizeof(rec->assay), "TEST");
    copy_text(rec->unit, sizeof(rec->unit), "");
    copy_text(rec->qc, sizeof(rec->qc), "");
    copy_text(rec->status, sizeof(rec->status), "invalid");
    copy_text(rec->severity, sizeof(rec->severity), "alert");
    copy_text(rec->label, sizeof(rec->label), "invalid");
    copy_text(rec->reference_range, sizeof(rec->reference_range), "");
    rec->reportable = false;
}

static void parse_common_record(phx_results_view_record_t *rec, const char *line) {
    uint32_t u32 = 0;
    float f = 0.0f;
    bool b = false;

    if (json_get_u32(line, "recordId", &u32) ||
        json_get_u32(line, "resultRecordId", &u32)) {
        rec->record_id = u32;
    }
    if (json_get_float(line, "value", &f) ||
        json_get_float(line, "concentration", &f)) {
        rec->value = f;
    }
    (void)json_get_string(line, "assay", rec->assay, sizeof(rec->assay));
    (void)json_get_string(line, "assayCode", rec->assay, sizeof(rec->assay));
    (void)json_get_string(line, "unit", rec->unit, sizeof(rec->unit));
    if (!json_get_string(line, "qc", rec->qc, sizeof(rec->qc))) {
        (void)json_get_string(line, "verdict", rec->qc, sizeof(rec->qc));
    }
    (void)json_get_string(line, "status", rec->status, sizeof(rec->status));
    (void)json_get_string(line, "severity", rec->severity, sizeof(rec->severity));
    (void)json_get_string(line, "label", rec->label, sizeof(rec->label));
    (void)json_get_string(line, "referenceRange",
                          rec->reference_range, sizeof(rec->reference_range));
    if (json_get_bool(line, "reportable", &b)) {
        rec->reportable = b;
    }
}

static bool parse_detail(phx_results_view_t *view, const char *line) {
    default_record(&view->detail);
    parse_common_record(&view->detail, line);
    view->mode = PHX_RESULTS_VIEW_DETAIL;
    view->count = 1;
    view->total_count = 1;
    view->page = 0;
    view->total_pages = 1;
    view->selected = 0;
    return true;
}

static bool parse_indexed_string(const char *line, uint8_t index, const char *suffix,
                                 char *dst, size_t dst_cap) {
    char key[24];
    int n = snprintf(key, sizeof(key), "r%u%s", (unsigned)index, suffix);
    if (n <= 0 || n >= (int)sizeof(key)) return false;
    return json_get_string(line, key, dst, dst_cap);
}

static bool parse_indexed_u32(const char *line, uint8_t index, const char *suffix,
                              uint32_t *out) {
    char key[24];
    int n = snprintf(key, sizeof(key), "r%u%s", (unsigned)index, suffix);
    if (n <= 0 || n >= (int)sizeof(key)) return false;
    return json_get_u32(line, key, out);
}

static bool parse_indexed_float(const char *line, uint8_t index, const char *suffix,
                                float *out) {
    char key[24];
    int n = snprintf(key, sizeof(key), "r%u%s", (unsigned)index, suffix);
    if (n <= 0 || n >= (int)sizeof(key)) return false;
    return json_get_float(line, key, out);
}

static bool parse_indexed_bool(const char *line, uint8_t index, const char *suffix,
                               bool *out) {
    char key[24];
    int n = snprintf(key, sizeof(key), "r%u%s", (unsigned)index, suffix);
    if (n <= 0 || n >= (int)sizeof(key)) return false;
    return json_get_bool(line, key, out);
}

static bool parse_list(phx_results_view_t *view, const char *line) {
    uint32_t u32 = 0;
    view->mode = PHX_RESULTS_VIEW_LIST;
    view->count = 0;
    view->selected = 0;
    view->page = 0;
    view->total_pages = 1;
    view->total_count = 0;

    if (json_get_u32(line, "count", &u32)) view->total_count = (uint16_t)u32;
    if (json_get_u32(line, "page", &u32)) view->page = (uint16_t)u32;
    if (json_get_u32(line, "totalPages", &u32)) view->total_pages = (uint16_t)u32;

    for (uint8_t i = 0; i < PHX_RESULTS_VIEW_MAX_RECORDS; ++i) {
        phx_results_view_record_t *rec = &view->records[i];
        default_record(rec);
        if (!parse_indexed_u32(line, i, "Id", &rec->record_id)) {
            continue;
        }
        (void)parse_indexed_string(line, i, "Assay", rec->assay, sizeof(rec->assay));
        (void)parse_indexed_float(line, i, "Value", &rec->value);
        (void)parse_indexed_string(line, i, "Unit", rec->unit, sizeof(rec->unit));
        (void)parse_indexed_string(line, i, "Qc", rec->qc, sizeof(rec->qc));
        (void)parse_indexed_string(line, i, "Severity",
                                   rec->severity, sizeof(rec->severity));
        (void)parse_indexed_string(line, i, "Label", rec->label, sizeof(rec->label));
        (void)parse_indexed_bool(line, i, "Reportable", &rec->reportable);
        view->count++;
    }
    return true;
}

void phx_results_view_init(phx_results_view_t *view) {
    phx_results_view_clear(view);
}

void phx_results_view_clear(phx_results_view_t *view) {
    if (!view) return;
    memset(view, 0, sizeof(*view));
    view->mode = PHX_RESULTS_VIEW_NONE;
}

bool phx_results_view_visible(const phx_results_view_t *view) {
    return view && view->mode != PHX_RESULTS_VIEW_NONE;
}

bool phx_results_view_apply_reader_line(phx_results_view_t *view, const char *line) {
    if (!view || !line) return false;
    if (strstr(line, "\"op\":\"" PHX_DISPLAY_OP_RESULT_DETAIL "\"") != NULL ||
        strstr(line, "\"event\":\"" PHX_EVT_MEASURE_DONE "\"") != NULL) {
        return parse_detail(view, line);
    }
    if (strstr(line, "\"op\":\"" PHX_DISPLAY_OP_RESULTS_LIST "\"") != NULL) {
        return parse_list(view, line);
    }
    return false;
}

const char *phx_results_view_mode_str(phx_results_view_mode_t mode) {
    switch (mode) {
        case PHX_RESULTS_VIEW_DETAIL: return "detail";
        case PHX_RESULTS_VIEW_LIST:   return "list";
        default:                      return "none";
    }
}
