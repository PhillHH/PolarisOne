#pragma once

/*
 * Polaris One — measurement results history store (clean-room).
 *
 * Backs the on-device results/history screen: a list of past
 * measurements (record id, pseudonymous patient number, assay code,
 * date, value/unit, QC verdict, reportable), with pagination, per-record
 * delete (the trash icon), delete-all (erase), and per-record export
 * (the document icon).
 *
 * DATA-PROTECTION / IVDR Class A posture (binding refinement of Ground
 * Rule 7):
 *   - Records carry a PSEUDONYMOUS patient NUMBER only — never a name
 *     (the accepted identifier comes from phx_run_context, charset
 *     [A-Za-z0-9_-]).
 *   - The history is a bounded ring (oldest overwritten) → limited
 *     retention by construction.
 *   - The operator can delete any single record and erase the whole
 *     history; end-of-life secure-wipe also clears it. This gives the
 *     GDPR erasure / minimisation controls the device needs.
 *   - Default firmware builds keep this store RAM-only. NVS persistence
 *     is available only when PHX_RESULTS_ENABLE_NVS=1 is set explicitly
 *     for a privacy-reviewed build. This keeps the normal reader from
 *     silently becoming a patient-results database.
 *
 * The record/list/delete/paginate/export logic is pure and host-testable;
 * NVS persistence sits behind __has_include("nvs.h").
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_RESULTS_MAX        64
#define PHX_RESULTS_ID_LEN     32   /* pseudonymous patient/sample number */
#define PHX_RESULTS_ASSAY_LEN  16   /* e.g. "HbA1c" */
#define PHX_RESULTS_UNIT_LEN    12
#define PHX_RESULTS_QC_LEN       8   /* "PASS"/"WARN"/"FAIL" */
#define PHX_RESULTS_STATUS_LEN  16
#define PHX_RESULTS_LABEL_LEN   16
#define PHX_RESULTS_RANGE_LEN   40

typedef struct {
    uint32_t record_id;     /* assigned by the store, stable until deleted */
    int64_t  ts_unix;       /* result time (0 if RTC unset) */
    char     patient_number[PHX_RESULTS_ID_LEN];   /* pseudonymous; may be empty */
    char     assay_code[PHX_RESULTS_ASSAY_LEN];
    float    value;
    char     unit[PHX_RESULTS_UNIT_LEN];
    uint8_t  result_code;
    char     qc_verdict[PHX_RESULTS_QC_LEN];
    bool     reportable;
    char     interpretation_status[PHX_RESULTS_STATUS_LEN];
    char     interpretation_severity[PHX_RESULTS_STATUS_LEN];
    char     interpretation_label[PHX_RESULTS_LABEL_LEN];
    char     reference_range[PHX_RESULTS_RANGE_LEN];
    uint8_t  interpretation_status_code; /* DX365-compatible 0..5 (phx_interp_status_code); 0 = NOT_VALID */
} phx_result_record_t;

/* Initialise the store (loads persisted records if NVS is present). */
void phx_results_init(void);

/* Append a record. `rec->record_id` is ignored; the store assigns and
 * returns the new id. When the ring is full the oldest record is dropped.
 * Strings are copied bounded; the caller must pass JSON-safe values
 * (patient_number is pre-validated by phx_run_context). */
uint32_t phx_results_add(const phx_result_record_t *rec);

uint16_t phx_results_count(void);
bool     phx_results_persistence_enabled(void);

/* Fetch by display index, newest first (0 = most recent). */
bool phx_results_get_by_index(uint16_t index, phx_result_record_t *out);
bool phx_results_get_by_id(uint32_t record_id, phx_result_record_t *out);

/* Trash icon: delete a single record. Returns true if found+removed. */
bool phx_results_delete_by_id(uint32_t record_id);

/* Erase the whole history. */
void phx_results_delete_all(void);

/* Fill `out[]` with up to `page_size` records for the given 0-based page
 * (newest first). Returns the number written; writes the total page count
 * to `total_pages_out` (>=1). */
uint16_t phx_results_page(uint16_t page, uint16_t page_size,
                          phx_result_record_t *out, uint16_t out_cap,
                          uint16_t *total_pages_out);

/* Serialise one record to a JSON object (the export / document action). */
int phx_results_export_json(const phx_result_record_t *rec, char *buf, size_t cap);

#ifdef __cplusplus
}
#endif
