#pragma once

/*
 * Polaris One — Factory / Periodic / Service QC workflow (clean-room, C-138).
 *
 * A deterministic, host-testable QC workflow modelled on the OBSERVED DX365
 * production/periodic-QC behaviour (docs/READER_QC_KIWA_STEP_REVIEW.md) — no
 * proprietary firmware, files or keys are reproduced; only the externally
 * observed step sequence is used as a specification.
 *
 * Three session types:
 *   FACTORY_FINAL — end-of-line: PCB barcodes, FW capture, calibration write,
 *                   white/colorimetric/fluorescent checks, LED ring, USB flip,
 *                   buttons, display/touch, sticker/UDI.
 *   PERIODIC      — recurring field check: colorimetric QC cartridge always,
 *                   fluorescent QC cartridge on Pro-class readers. (Igloo-A
 *                   class = colorimetric only.)
 *   SERVICE       — re-verify calibration + QC cartridges + key hardware.
 *
 * The evaluator is a PURE function of a flat input struct (like phx_qc /
 * phx_selftest): the reader/host fills per-step outcomes from real probes or
 * operator confirmations, calls evaluate(), and gets a structured report +
 * a patient-data-free JSON export. Defaults are FAIL-CLOSED: a required step
 * that was not performed fails the session.
 *
 * REGULATORY (IVDR Class A): a QC run is a TECHNICAL instrument check, never a
 * patient diagnosis. QC tolerances come from cartridge metadata / config — no
 * clinical cut-offs are hard-coded here, no AI/inference, and reports carry no
 * patient data. The report is flagged non-reportable as a clinical result.
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_identity.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_FQC_SERIAL_LEN   24
#define PHX_FQC_ID_LEN       24   /* operator / station */
#define PHX_FQC_VERSION_LEN  16
#define PHX_FQC_CALVER_LEN   32
#define PHX_FQC_HINT_LEN     40

typedef enum {
    PHX_FQC_SESSION_FACTORY_FINAL = 0,
    PHX_FQC_SESSION_PERIODIC,
    PHX_FQC_SESSION_SERVICE,
} phx_fqc_session_t;

typedef enum {
    PHX_FQC_PENDING = 0,
    PHX_FQC_PASS,
    PHX_FQC_WARN,
    PHX_FQC_FAIL,
    PHX_FQC_SKIP,
} phx_fqc_status_t;

/* Fixed, deterministic step order (the report always emits these in order). */
typedef enum {
    PHX_FQC_STEP_BOTTOM_PCB_BARCODE = 0,
    PHX_FQC_STEP_TOP_PCB_BARCODE,
    PHX_FQC_STEP_CAMERA_PCB_BARCODE,
    PHX_FQC_STEP_FW_VERSION_READER,
    PHX_FQC_STEP_FW_VERSION_DISPLAY,
    PHX_FQC_STEP_CALIBRATION_WRITE,
    PHX_FQC_STEP_WHITE_REFERENCE,
    PHX_FQC_STEP_COLORIMETRIC_QC,
    PHX_FQC_STEP_FLUORESCENT_QC,
    PHX_FQC_STEP_LED_RING,
    PHX_FQC_STEP_USB_FLIP,
    PHX_FQC_STEP_UPPER_BUTTON,
    PHX_FQC_STEP_RESET_BUTTON,
    PHX_FQC_STEP_DISPLAY_TOUCH,
    PHX_FQC_STEP_STICKER_UDI,
    PHX_FQC_STEP_COUNT,
} phx_fqc_step_id_t;

/* Per-step raw outcome the caller supplies (uniform driver for all steps;
 * convenience setters fill it from barcodes / QC measurements). */
typedef struct {
    bool     attempted;   /* the step was performed this cycle */
    bool     ok;          /* the underlying check passed */
    uint16_t error_code;  /* device/operator error (0 = none) */
} phx_fqc_step_input_t;

typedef struct {
    phx_fqc_session_t session;
    bool              fluorescent_required;  /* Pro-class: fluorescent QC required */

    /* identity / metadata placeholders (copied verbatim into the report/JSON;
     * caller must pass JSON-safe, patient-free values) */
    char serial[PHX_FQC_SERIAL_LEN];      /* reader serial / UDI placeholder */
    char operator_id[PHX_FQC_ID_LEN];
    char station_id[PHX_FQC_ID_LEN];
    char fw_reader[PHX_FQC_VERSION_LEN];
    char fw_display[PHX_FQC_VERSION_LEN];
    char calibration_version[PHX_FQC_CALVER_LEN];  /* version/hash placeholder */

    uint32_t counter;     /* timestamp/counter placeholder stamped onto steps */

    phx_fqc_step_input_t step[PHX_FQC_STEP_COUNT];
} phx_fqc_input_t;

typedef struct {
    phx_fqc_step_id_t id;
    const char       *name;        /* static human-readable name */
    bool              required;     /* required for this session type */
    phx_fqc_status_t  status;
    uint16_t          error_code;
    char              hint[PHX_FQC_HINT_LEN];
    uint32_t          at_counter;   /* timestamp/counter placeholder */
} phx_fqc_step_t;

typedef struct {
    phx_fqc_session_t session;
    char serial[PHX_FQC_SERIAL_LEN];
    char operator_id[PHX_FQC_ID_LEN];
    char station_id[PHX_FQC_ID_LEN];
    char fw_reader[PHX_FQC_VERSION_LEN];
    char fw_display[PHX_FQC_VERSION_LEN];
    char calibration_version[PHX_FQC_CALVER_LEN];

    phx_fqc_step_t steps[PHX_FQC_STEP_COUNT];
    uint8_t        step_count;
    uint8_t        pass_count;
    uint8_t        warn_count;
    uint8_t        fail_count;
    uint8_t        skip_count;
    uint8_t        failed_required_count;
    phx_fqc_status_t verdict;     /* PASS / WARN / FAIL */
    bool           reportable;    /* always false — a QC run is not a patient result */
} phx_fqc_report_t;

/* Zeroed input with the session set and fail-closed defaults. */
phx_fqc_input_t phx_factory_qc_input_default(phx_fqc_session_t session);

/* Convenience setters (fill the uniform step[] driver). */
void phx_factory_qc_set(phx_fqc_input_t *in, phx_fqc_step_id_t step,
                        bool attempted, bool ok, uint16_t error_code);
/* Barcode step: attempted+ok when `code` is non-NULL and >= 4 chars. */
void phx_factory_qc_set_barcode(phx_fqc_input_t *in, phx_fqc_step_id_t step,
                                const char *code);
/* Identity-aware barcode setter: checks the parsed identity role matches the
 * filmed DX365 factory step (bottom/top/camera PCB or final reader sticker).
 * This bridges phx_identity into the QC workflow while still leaving actual
 * image/DataMatrix decoding outside this module. */
void phx_factory_qc_set_identity(phx_fqc_input_t *in, phx_fqc_step_id_t step,
                                 const phx_identity_t *identity);
/* QC-cartridge measurement: attempted=true; ok when low < high and
 * low <= value <= high (tolerances come from cartridge metadata). */
void phx_factory_qc_set_qc_value(phx_fqc_input_t *in, phx_fqc_step_id_t step,
                                 float value, float low, float high);

/* Is a step required for the given session (fluorescent gated by
 * fluorescent_required)? */
bool phx_factory_qc_step_required(phx_fqc_session_t session,
                                  phx_fqc_step_id_t step,
                                  bool fluorescent_required);

/* Pure, deterministic evaluation. NULL input -> a FAIL report. */
phx_fqc_report_t phx_factory_qc_evaluate(const phx_fqc_input_t *in);

/* JSON export — NO patient data. Returns bytes written (excl. NUL) or -1. */
int phx_factory_qc_report_to_json(const phx_fqc_report_t *r, char *buf, int cap);

const char *phx_fqc_status_str(phx_fqc_status_t s);
const char *phx_fqc_session_str(phx_fqc_session_t s);
const char *phx_fqc_step_name(phx_fqc_step_id_t id);

#ifdef __cplusplus
}
#endif
