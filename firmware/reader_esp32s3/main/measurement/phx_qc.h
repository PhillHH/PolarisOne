#pragma once

/*
 * Polaris One — on-device QC gate / result object (clean-room).
 *
 * Before any measurement is reported, a single deterministic gate decides
 * whether the result is TECHNICALLY trustworthy to report. It aggregates
 * the independent validity signals the reader already produces — frame
 * quality, control-line presence/SNR, calibration validity, cartridge
 * metadata, optical/colour-chart drift, the measurement error code,
 * power state, and the hardware self-test probes — into one verdict:
 *
 *     PASS  — report normally
 *     WARN  — reportable, but flagged (e.g. low battery, stale calibration)
 *     FAIL  — NOT reportable; the reader must withhold the result
 *
 * REGULATORY SCOPE (IVDR Class A): this is a TECHNICAL quality gate, not a
 * diagnosis. It never interprets, alters, or grades the analyte result —
 * it only judges whether the measurement chain was in a valid state. It
 * therefore does not move the reader out of Class A (Ground Rule 7). It
 * uses NO AI / inference, and it stores and reads NO patient data.
 *
 * The evaluator is a pure function of a flat input struct, so it is fully
 * host-testable; reader_main.c flattens the live structs into the input
 * and calls it. Defaults are FAIL-CLOSED: an unpopulated input does not
 * pass.
 */

#include <stdbool.h>
#include <stdint.h>

#include "phx_measurement.h"   /* phx_measurement_error_t */

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_QC_PASS = 0,
    PHX_QC_WARN,
    PHX_QC_FAIL,
} phx_qc_verdict_t;

/* Machine-readable QC flags (bitmask). FAIL-class and WARN-class flags
 * are both reported; the verdict is derived from which are set. */
typedef enum {
    PHX_QC_FLAG_IMAGE_QUALITY       = 1u << 0,  /* FAIL: frame unreadable */
    PHX_QC_FLAG_NO_CONTROL_LINE     = 1u << 1,  /* FAIL: control line absent */
    PHX_QC_FLAG_MEASUREMENT_ERROR   = 1u << 2,  /* FAIL: pipeline error code */
    PHX_QC_FLAG_CALIBRATION_INVALID = 1u << 3,  /* FAIL: no valid curve */
    PHX_QC_FLAG_CARTRIDGE_MISSING   = 1u << 4,  /* FAIL: required cartridge absent */
    PHX_QC_FLAG_METADATA_MISSING    = 1u << 5,  /* FAIL: required metadata absent */
    PHX_QC_FLAG_CARTRIDGE_EXPIRED   = 1u << 6,  /* FAIL: expired cartridge */
    PHX_QC_FLAG_OPTICAL_DRIFT       = 1u << 7,  /* FAIL: colour-chart QC failed */
    PHX_QC_FLAG_CRITICAL_BATTERY    = 1u << 8,  /* FAIL: brownout risk */
    PHX_QC_FLAG_HARDWARE_FAULT      = 1u << 9,  /* FAIL: required self-test probe failed */
    PHX_QC_FLAG_SYNTHETIC_FRAME     = 1u << 10, /* FAIL: frame not from real optics (when a real read is required) */
    PHX_QC_FLAG_ENV_TEMP_FAIL       = 1u << 11, /* FAIL: ambient temp outside absolute operating range */
    PHX_QC_FLAG_LOW_CONTROL_SNR     = 1u << 12, /* WARN: control weak */
    PHX_QC_FLAG_CALIBRATION_STALE   = 1u << 13, /* WARN: curve old */
    PHX_QC_FLAG_CALIBRATION_UNSAVED = 1u << 14, /* WARN: valid but not persisted */
    PHX_QC_FLAG_LOW_BATTERY         = 1u << 15, /* WARN: low (not critical) */
    PHX_QC_FLAG_ENV_TEMP_WARN       = 1u << 16, /* WARN: ambient temp outside recommended range */
} phx_qc_flag_t;

/* Single most-actionable operator hint. */
typedef enum {
    PHX_QC_HINT_NONE = 0,
    PHX_QC_HINT_RECAPTURE_IMAGE,
    PHX_QC_HINT_CHECK_CARTRIDGE,
    PHX_QC_HINT_RECALIBRATE,
    PHX_QC_HINT_CHARGE_BATTERY,
    PHX_QC_HINT_SERVICE_REQUIRED,
    PHX_QC_HINT_RERUN_TEST,
    PHX_QC_HINT_CHECK_ENVIRONMENT,
} phx_qc_hint_t;

/* Flat, primitive inputs — reader_main.c fills these from the live
 * structs. All "ok/present/valid" fields default to false (fail-closed). */
typedef struct {
    /* frame quality (from phx_image_quality) */
    bool     image_quality_passed;
    float    image_quality_score;   /* 0..1 */
    uint32_t image_quality_flags;   /* raw phx_img_quality flags (informational) */

    /* measurement (from phx_strip_result_t) */
    bool                    control_detected;
    float                   control_snr;
    bool                    test_detected;
    phx_measurement_error_t measurement_error;

    /* calibration */
    bool calibration_valid;
    bool calibration_stored;        /* persisted blob present in NVS */
    bool calibration_stale;         /* valid but past its re-cal interval */

    /* cartridge */
    bool cartridge_present;
    bool metadata_present;
    bool cartridge_expired;

    /* optical / colour chart */
    bool color_chart_checked;       /* was an optical QC performed this cycle */
    bool color_chart_valid;         /* its pass/fail (only meaningful if checked) */
    float color_chart_drift;        /* worst drift fraction (informational) */

    /* power */
    bool    battery_valid;
    bool    charging;
    uint8_t battery_pct;            /* 0..100 */

    /* hardware self-test probes */
    bool camera_ok;
    bool nfc_ok;
    bool battery_probe_ok;

    /* policy thresholds (0 => library default) */
    float   min_control_snr;        /* default 3.0 */
    uint8_t low_battery_pct;        /* default 15 */
    uint8_t critical_battery_pct;   /* default 5 */
    bool    require_cartridge;      /* a normal patient run requires one */
    bool    require_metadata;

    /* Frame provenance: a reportable clinical result must come from a real
     * optical read (see phx_acquire). `frame_synthetic` is set when the
     * frame came from the bring-up synthetic fallback; `require_real_frame`
     * (default true) then blocks it from being reportable. */
    bool    frame_synthetic;
    bool    require_real_frame;

    /* Environmental conditions (OPTIONAL ambient-temperature sensor; see
     * phx_temp_comp). When `environment_checked` is false — i.e. the reader
     * has no temperature sensor, or none was read this cycle — the
     * environment never affects the verdict (results are NOT withheld on a
     * sensor-less reader). When checked: out-of-absolute-range => FAIL,
     * marginal (outside recommended but within absolute) => WARN. The caller
     * derives these two bools from phx_temp_comp_classify_env(). */
    bool    environment_checked;
    bool    environment_out_of_range;   /* env_status == PHX_TEMP_ENV_FAIL */
    bool    environment_marginal;       /* env_status == PHX_TEMP_ENV_WARN */
} phx_qc_input_t;

typedef struct {
    phx_qc_verdict_t verdict;
    uint32_t         flags;                  /* OR of phx_qc_flag_t */
    phx_qc_hint_t    hint;
    float            qc_score;               /* 0..1 aggregate */
    bool             block_reportable_result;/* true when verdict == FAIL */
} phx_qc_result_t;

/* Returns an input pre-set with default thresholds and require_* = true,
 * and every status field FAIL-CLOSED (false / error). Caller overwrites
 * the status fields with live values. */
phx_qc_input_t phx_qc_input_default(void);

/* Pure, deterministic evaluation. NULL input -> FAIL. */
phx_qc_result_t phx_qc_evaluate(const phx_qc_input_t *in);

const char *phx_qc_verdict_str(phx_qc_verdict_t v);
const char *phx_qc_hint_str(phx_qc_hint_t h);

#ifdef __cplusplus
}
#endif
