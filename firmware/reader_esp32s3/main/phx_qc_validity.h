#pragma once

/*
 * Polaris One — QC validity policy (clean-room, C-142).
 *
 * The Igloo Reader Pro IFU (docs/DX365_IFU_API_REVIEW_2026-05-29.md) defines a
 * one-year QC validity window: factory QC is valid for one year from the QC
 * date, the user sees the valid-until date under Settings/About, and a
 * successful QC run (with a QC cartridge) extends validity by another year. A
 * QC run is a normal measurement flow but is NOT a patient result.
 *
 * This module is the PURE, deterministic policy helper for that window:
 *   - record():   successful QC -> valid_until = qc_date + 1 year (leap-safe:
 *                 2024-02-29 + 1y -> 2025-02-28); a failed QC leaves the
 *                 previous valid-until unchanged.
 *   - evaluate(): turns stored qc_date/valid_until + today into a
 *                 Settings/About model: status (valid / expiring-soon /
 *                 expired / unknown), days remaining, source.
 *   - an unknown RTC (no valid `today`) yields UNKNOWN, never a silent PASS.
 *
 * Calendar dates are civil {year,month,day}; comparisons use Howard Hinnant's
 * public-domain days-from-civil algorithm. No RTC/NVS/network access here; the
 * caller supplies dates. No patient data, no AI — IVDR Class A safe.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_QC_VALIDITY_EXPIRING_DAYS_DEFAULT 30

typedef struct {
    int16_t year;   /* full year (e.g. 2026); 0 = unset/unknown */
    uint8_t month;  /* 1..12 */
    uint8_t day;    /* 1..31 */
} phx_civil_date_t;

typedef enum {
    PHX_QC_VALIDITY_UNKNOWN = 0,   /* RTC unknown, or no QC on record */
    PHX_QC_VALIDITY_VALID,
    PHX_QC_VALIDITY_EXPIRING_SOON,
    PHX_QC_VALIDITY_EXPIRED,
} phx_qc_validity_status_t;

typedef enum {
    PHX_QC_SOURCE_NONE = 0,
    PHX_QC_SOURCE_FACTORY,   /* maps from phx_fqc FACTORY_FINAL */
    PHX_QC_SOURCE_PERIODIC,  /* maps from phx_fqc PERIODIC */
    PHX_QC_SOURCE_SERVICE,   /* maps from phx_fqc SERVICE */
} phx_qc_source_t;

typedef struct {
    phx_civil_date_t          qc_date;
    phx_civil_date_t          valid_until;
    phx_qc_validity_status_t  status;
    int32_t                   days_remaining; /* valid_until - today; meaningful unless UNKNOWN */
    phx_qc_source_t           source;
} phx_qc_validity_t;

/* ---- date primitives ---- */
bool    phx_is_leap_year(int16_t year);
bool    phx_civil_date_valid(phx_civil_date_t d);
int64_t phx_days_from_civil(phx_civil_date_t d);            /* days since 1970-01-01 (valid date) */
phx_civil_date_t phx_civil_add_one_year(phx_civil_date_t d); /* leap-safe Feb-29 clamp */

/* ---- policy ---- */
/* On a passing QC with a valid qc_date, returns qc_date + 1 year; otherwise
 * returns prev_valid_until unchanged (a failed QC never extends validity). */
phx_civil_date_t phx_qc_validity_record(phx_civil_date_t prev_valid_until,
                                        phx_civil_date_t qc_date,
                                        bool qc_passed);

/* Build the Settings/About model. `expiring_threshold_days` <= 0 uses the
 * default (30). `today` invalid -> UNKNOWN; valid_until invalid (no QC) ->
 * EXPIRED when today is known. */
phx_qc_validity_t phx_qc_validity_evaluate(phx_civil_date_t qc_date,
                                           phx_civil_date_t valid_until,
                                           phx_civil_date_t today,
                                           phx_qc_source_t source,
                                           int32_t expiring_threshold_days);

/* ---- presentation ---- */
/* "YYYY-MM-DD" for a valid date, "" for an unset/invalid one. */
void phx_civil_date_str(phx_civil_date_t d, char *buf, int cap);

/* JSON / view-model export — NO patient data. Returns bytes written or -1. */
int  phx_qc_validity_to_json(const phx_qc_validity_t *v, char *buf, int cap);

const char *phx_qc_validity_status_str(phx_qc_validity_status_t s);
const char *phx_qc_source_str(phx_qc_source_t s);

#ifdef __cplusplus
}
#endif
