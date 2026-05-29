/*
 * Polaris One — measurement results history store (clean-room).
 * See phx_results_store.h for the contract and data-protection posture.
 *
 * Core logic is a newest-last in-RAM array (append; oldest dropped when
 * full). NVS persistence is compile-time opt-in, so the default build does
 * not silently retain patient-linked result history across reboot.
 */

#include "phx_results_store.h"

#include <stdio.h>
#include <string.h>

#ifndef PHX_RESULTS_ENABLE_NVS
#  define PHX_RESULTS_ENABLE_NVS 0
#endif

#if PHX_RESULTS_ENABLE_NVS && __has_include("nvs.h")
#  include "nvs.h"
#  define PHX_RESULTS_HAVE_NVS 1
#  define PHX_RESULTS_NS "phx_results"
#else
#  define PHX_RESULTS_HAVE_NVS 0
#endif

/* records[0] = oldest, records[count-1] = newest. */
static phx_result_record_t s_rec[PHX_RESULTS_MAX];
static uint16_t            s_count;
static uint32_t            s_next_id = 1;

/* ---- NVS persistence (optional) ---- */
static void results_persist(void) {
#if PHX_RESULTS_HAVE_NVS
    nvs_handle_t h;
    if (nvs_open(PHX_RESULTS_NS, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u32(h, "next_id", s_next_id);
    nvs_set_u16(h, "count", s_count);
    nvs_set_blob(h, "recs", s_rec, sizeof(phx_result_record_t) * s_count);
    nvs_commit(h);
    nvs_close(h);
#endif
}

void phx_results_init(void) {
    s_count = 0;
    s_next_id = 1;
    memset(s_rec, 0, sizeof(s_rec));
#if PHX_RESULTS_HAVE_NVS
    nvs_handle_t h;
    if (nvs_open(PHX_RESULTS_NS, NVS_READONLY, &h) != ESP_OK) return;
    uint16_t count = 0;
    if (nvs_get_u16(h, "count", &count) == ESP_OK && count <= PHX_RESULTS_MAX) {
        size_t blen = sizeof(phx_result_record_t) * count;
        if (nvs_get_blob(h, "recs", s_rec, &blen) == ESP_OK) {
            s_count = count;
        }
    }
    nvs_get_u32(h, "next_id", &s_next_id);
    if (s_next_id == 0) s_next_id = 1;
    nvs_close(h);
#endif
}

static void copy_bounded(char *dst, size_t cap, const char *src) {
    if (cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t n = strnlen(src, cap - 1);
    memcpy(dst, src, n);
    dst[n] = '\0';
}

uint32_t phx_results_add(const phx_result_record_t *rec) {
    if (!rec) return 0;

    if (s_count >= PHX_RESULTS_MAX) {
        /* Drop the oldest (index 0) — bounded retention. */
        memmove(&s_rec[0], &s_rec[1],
                sizeof(phx_result_record_t) * (PHX_RESULTS_MAX - 1));
        s_count = PHX_RESULTS_MAX - 1;
    }

    phx_result_record_t *slot = &s_rec[s_count];
    memset(slot, 0, sizeof(*slot));
    slot->record_id = s_next_id++;
    slot->ts_unix = rec->ts_unix;
    copy_bounded(slot->patient_number, sizeof(slot->patient_number), rec->patient_number);
    copy_bounded(slot->assay_code, sizeof(slot->assay_code), rec->assay_code);
    slot->value = rec->value;
    copy_bounded(slot->unit, sizeof(slot->unit), rec->unit);
    slot->result_code = rec->result_code;
    copy_bounded(slot->qc_verdict, sizeof(slot->qc_verdict), rec->qc_verdict);
    slot->reportable = rec->reportable;
    copy_bounded(slot->interpretation_status, sizeof(slot->interpretation_status),
                 rec->interpretation_status);
    copy_bounded(slot->interpretation_severity, sizeof(slot->interpretation_severity),
                 rec->interpretation_severity);
    copy_bounded(slot->interpretation_label, sizeof(slot->interpretation_label),
                 rec->interpretation_label);
    copy_bounded(slot->reference_range, sizeof(slot->reference_range), rec->reference_range);
    slot->interpretation_status_code = rec->interpretation_status_code;
    s_count++;

    results_persist();
    return slot->record_id;
}

uint16_t phx_results_count(void) { return s_count; }

bool phx_results_persistence_enabled(void) {
    return PHX_RESULTS_HAVE_NVS != 0;
}

bool phx_results_get_by_index(uint16_t index, phx_result_record_t *out) {
    if (!out || index >= s_count) return false;
    /* newest first */
    *out = s_rec[s_count - 1 - index];
    return true;
}

bool phx_results_get_by_id(uint32_t record_id, phx_result_record_t *out) {
    for (uint16_t i = 0; i < s_count; ++i) {
        if (s_rec[i].record_id == record_id) {
            if (out) *out = s_rec[i];
            return true;
        }
    }
    return false;
}

bool phx_results_delete_by_id(uint32_t record_id) {
    for (uint16_t i = 0; i < s_count; ++i) {
        if (s_rec[i].record_id == record_id) {
            memmove(&s_rec[i], &s_rec[i + 1],
                    sizeof(phx_result_record_t) * (s_count - 1 - i));
            s_count--;
            memset(&s_rec[s_count], 0, sizeof(phx_result_record_t));  /* scrub tail */
            results_persist();
            return true;
        }
    }
    return false;
}

void phx_results_delete_all(void) {
    memset(s_rec, 0, sizeof(s_rec));   /* scrub */
    s_count = 0;
    results_persist();
}

uint16_t phx_results_page(uint16_t page, uint16_t page_size,
                          phx_result_record_t *out, uint16_t out_cap,
                          uint16_t *total_pages_out) {
    if (page_size == 0) page_size = 1;
    uint16_t total_pages = (uint16_t)((s_count + page_size - 1) / page_size);
    if (total_pages == 0) total_pages = 1;
    if (total_pages_out) *total_pages_out = total_pages;
    if (!out || out_cap == 0) return 0;

    uint16_t start = (uint16_t)(page * page_size);
    uint16_t written = 0;
    for (uint16_t k = 0; k < page_size && written < out_cap; ++k) {
        uint16_t idx = (uint16_t)(start + k);   /* newest-first index */
        if (idx >= s_count) break;
        if (!phx_results_get_by_index(idx, &out[written])) break;
        written++;
    }
    return written;
}

static void json_escape(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }

    size_t o = 0;
    for (size_t i = 0; src[i] && o + 1u < cap; ++i) {
        char c = src[i];
        if ((c == '"' || c == '\\') && o + 2u < cap) {
            dst[o++] = '\\';
            dst[o++] = c;
        } else if ((unsigned char)c < 0x20u) {
            dst[o++] = '_';
        } else {
            dst[o++] = c;
        }
    }
    dst[o] = '\0';
}

int phx_results_export_json(const phx_result_record_t *rec, char *buf, size_t cap) {
    if (!rec || !buf || cap == 0) return -1;

    char patient[PHX_RESULTS_ID_LEN * 2];
    char assay[PHX_RESULTS_ASSAY_LEN * 2];
    char unit[PHX_RESULTS_UNIT_LEN * 2];
    char qc[PHX_RESULTS_QC_LEN * 2];
    char status[PHX_RESULTS_STATUS_LEN * 2];
    char severity[PHX_RESULTS_STATUS_LEN * 2];
    char label[PHX_RESULTS_LABEL_LEN * 2];
    char range[PHX_RESULTS_RANGE_LEN * 2];
    json_escape(patient, sizeof(patient), rec->patient_number);
    json_escape(assay, sizeof(assay), rec->assay_code);
    json_escape(unit, sizeof(unit), rec->unit);
    json_escape(qc, sizeof(qc), rec->qc_verdict);
    json_escape(status, sizeof(status), rec->interpretation_status);
    json_escape(severity, sizeof(severity), rec->interpretation_severity);
    json_escape(label, sizeof(label), rec->interpretation_label);
    json_escape(range, sizeof(range), rec->reference_range);

    return snprintf(buf, cap,
        "{\"recordId\":%u,\"ts\":%lld,\"patientNumber\":\"%s\",\"assay\":\"%s\","
        "\"value\":%.3f,\"unit\":\"%s\",\"resultCode\":%u,\"qc\":\"%s\","
        "\"reportable\":%s,"
        "\"interpretation\":{\"status\":\"%s\",\"severity\":\"%s\","
        "\"label\":\"%s\",\"referenceRange\":\"%s\",\"statusCode\":%u}}",
        (unsigned)rec->record_id,
        (long long)rec->ts_unix,
        patient,
        assay,
        rec->value,
        unit,
        (unsigned)rec->result_code,
        qc,
        rec->reportable ? "true" : "false",
        status,
        severity,
        label,
        range,
        (unsigned)rec->interpretation_status_code);
}
