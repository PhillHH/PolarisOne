/*
 * Polaris One — on-device QC gate / result object (clean-room).
 * See phx_qc.h for the contract and regulatory scope.
 */

#include "phx_qc.h"

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

phx_qc_input_t phx_qc_input_default(void) {
    phx_qc_input_t in = {0};            /* fail-closed: all status false/0 */
    in.measurement_error = PHX_MEAS_ERR_NULL_INPUT; /* non-OK until proven */
    in.min_control_snr      = 3.0f;
    in.low_battery_pct      = 15;
    in.critical_battery_pct = 5;
    in.require_cartridge    = true;
    in.require_metadata     = true;
    in.require_real_frame   = true;   /* synthetic frame is not a reportable result */
    return in;
}

static phx_qc_hint_t pick_hint(uint32_t f) {
    /* Most urgent / most-actionable first. */
    if (f & PHX_QC_FLAG_HARDWARE_FAULT)    return PHX_QC_HINT_SERVICE_REQUIRED;
    if (f & PHX_QC_FLAG_SYNTHETIC_FRAME)   return PHX_QC_HINT_RERUN_TEST;
    if (f & PHX_QC_FLAG_OPTICAL_DRIFT)     return PHX_QC_HINT_SERVICE_REQUIRED;
    if (f & PHX_QC_FLAG_ENV_TEMP_FAIL)     return PHX_QC_HINT_CHECK_ENVIRONMENT;
    if (f & PHX_QC_FLAG_CRITICAL_BATTERY)  return PHX_QC_HINT_CHARGE_BATTERY;
    if (f & PHX_QC_FLAG_IMAGE_QUALITY)     return PHX_QC_HINT_RECAPTURE_IMAGE;
    if (f & (PHX_QC_FLAG_CARTRIDGE_MISSING |
             PHX_QC_FLAG_METADATA_MISSING |
             PHX_QC_FLAG_CARTRIDGE_EXPIRED)) return PHX_QC_HINT_CHECK_CARTRIDGE;
    if (f & (PHX_QC_FLAG_NO_CONTROL_LINE |
             PHX_QC_FLAG_MEASUREMENT_ERROR)) return PHX_QC_HINT_RERUN_TEST;
    if (f & (PHX_QC_FLAG_CALIBRATION_INVALID |
             PHX_QC_FLAG_CALIBRATION_STALE |
             PHX_QC_FLAG_CALIBRATION_UNSAVED)) return PHX_QC_HINT_RECALIBRATE;
    if (f & PHX_QC_FLAG_ENV_TEMP_WARN)     return PHX_QC_HINT_CHECK_ENVIRONMENT;
    if (f & PHX_QC_FLAG_LOW_BATTERY)       return PHX_QC_HINT_CHARGE_BATTERY;
    if (f & PHX_QC_FLAG_LOW_CONTROL_SNR)   return PHX_QC_HINT_RERUN_TEST;
    return PHX_QC_HINT_NONE;
}

phx_qc_result_t phx_qc_evaluate(const phx_qc_input_t *in) {
    phx_qc_result_t r = {0};
    if (!in) {
        r.verdict = PHX_QC_FAIL;
        r.flags = PHX_QC_FLAG_HARDWARE_FAULT;
        r.hint = PHX_QC_HINT_SERVICE_REQUIRED;
        r.block_reportable_result = true;
        return r;
    }

    const float   min_snr = (in->min_control_snr > 0.0f) ? in->min_control_snr : 3.0f;
    const uint8_t low_b    = in->low_battery_pct ? in->low_battery_pct : 15;
    const uint8_t crit_b   = in->critical_battery_pct ? in->critical_battery_pct : 5;

    uint32_t flags = 0;
    bool fail = false;
    bool warn = false;

    /* ---------- FAIL conditions (block the reportable result) ---------- */
    if (!in->image_quality_passed) { flags |= PHX_QC_FLAG_IMAGE_QUALITY;       fail = true; }
    if (!in->control_detected)     { flags |= PHX_QC_FLAG_NO_CONTROL_LINE;     fail = true; }
    if (in->measurement_error != PHX_MEAS_OK) { flags |= PHX_QC_FLAG_MEASUREMENT_ERROR; fail = true; }
    if (!in->calibration_valid)    { flags |= PHX_QC_FLAG_CALIBRATION_INVALID; fail = true; }
    if (in->require_cartridge && !in->cartridge_present) { flags |= PHX_QC_FLAG_CARTRIDGE_MISSING; fail = true; }
    if (in->require_metadata && !in->metadata_present)   { flags |= PHX_QC_FLAG_METADATA_MISSING;  fail = true; }
    if (in->cartridge_expired)     { flags |= PHX_QC_FLAG_CARTRIDGE_EXPIRED;   fail = true; }
    if (in->color_chart_checked && !in->color_chart_valid) { flags |= PHX_QC_FLAG_OPTICAL_DRIFT; fail = true; }
    if (in->battery_valid && !in->charging && in->battery_pct <= crit_b) {
        flags |= PHX_QC_FLAG_CRITICAL_BATTERY; fail = true;
    }
    /* Hardware: the camera is always essential; NFC only when a cartridge is
     * required; the battery probe matters only on battery power (brownout
     * cannot be ruled out without it). */
    bool hw_fault = !in->camera_ok
                 || (in->require_cartridge && !in->nfc_ok)
                 || (!in->battery_probe_ok && !in->charging);
    if (hw_fault) { flags |= PHX_QC_FLAG_HARDWARE_FAULT; fail = true; }
    /* A synthetic (bring-up) frame is never a reportable clinical result. */
    if (in->require_real_frame && in->frame_synthetic) {
        flags |= PHX_QC_FLAG_SYNTHETIC_FRAME; fail = true;
    }
    /* Environment (only gates when an ambient reading was evaluated). An
     * out-of-absolute-range temperature makes the result untrustworthy. */
    if (in->environment_checked && in->environment_out_of_range) {
        flags |= PHX_QC_FLAG_ENV_TEMP_FAIL; fail = true;
    }

    /* ---------- WARN conditions (reportable, but flagged) ---------- */
    if (in->control_detected && in->control_snr < min_snr) { flags |= PHX_QC_FLAG_LOW_CONTROL_SNR; warn = true; }
    if (in->calibration_valid && in->calibration_stale)    { flags |= PHX_QC_FLAG_CALIBRATION_STALE; warn = true; }
    if (in->calibration_valid && !in->calibration_stored)  { flags |= PHX_QC_FLAG_CALIBRATION_UNSAVED; warn = true; }
    if (in->battery_valid && !in->charging &&
        in->battery_pct > crit_b && in->battery_pct <= low_b) {
        flags |= PHX_QC_FLAG_LOW_BATTERY; warn = true;
    }
    if (in->environment_checked && !in->environment_out_of_range &&
        in->environment_marginal) {
        flags |= PHX_QC_FLAG_ENV_TEMP_WARN; warn = true;
    }

    r.flags = flags;
    r.verdict = fail ? PHX_QC_FAIL : (warn ? PHX_QC_WARN : PHX_QC_PASS);
    r.block_reportable_result = fail;
    r.hint = pick_hint(flags);

    /* ---------- aggregate qc_score (0..1; informational) ---------- */
    float img_term = in->image_quality_passed ? clampf(in->image_quality_score, 0.0f, 1.0f) : 0.0f;
    float snr_term = in->control_detected ? clampf(in->control_snr / (2.0f * min_snr), 0.0f, 1.0f) : 0.0f;
    float cal_term = in->calibration_valid ? (in->calibration_stale ? 0.6f : 1.0f) : 0.0f;
    float opt_term = (in->color_chart_checked && !in->color_chart_valid) ? 0.0f : 1.0f;
    float cart_term;
    if (in->require_cartridge && !in->cartridge_present)      cart_term = 0.0f;
    else if (in->require_metadata && !in->metadata_present)   cart_term = 0.3f;
    else if (in->cartridge_expired)                           cart_term = 0.0f;
    else                                                      cart_term = 1.0f;
    float pow_term;
    if (!in->battery_valid || in->charging)                   pow_term = 1.0f;
    else if (in->battery_pct <= crit_b)                       pow_term = 0.0f;
    else if (in->battery_pct <= low_b)                        pow_term = 0.5f;
    else                                                      pow_term = 1.0f;
    float hw_term = hw_fault ? 0.0f : 1.0f;

    /* Environment is a multiplicative penalty rather than a re-weighting, so
     * the score is unchanged when no ambient reading was evaluated (the
     * weights above already sum to 1.0). */
    float env_penalty = 1.0f;
    if (in->environment_checked) {
        if (in->environment_out_of_range)  env_penalty = 0.0f;
        else if (in->environment_marginal) env_penalty = 0.85f;
    }

    r.qc_score = clampf((0.25f * img_term + 0.22f * snr_term + 0.18f * cal_term
                      + 0.10f * opt_term + 0.10f * cart_term + 0.07f * pow_term
                      + 0.08f * hw_term) * env_penalty, 0.0f, 1.0f);
    return r;
}

const char *phx_qc_verdict_str(phx_qc_verdict_t v) {
    switch (v) {
        case PHX_QC_PASS: return "PASS";
        case PHX_QC_WARN: return "WARN";
        case PHX_QC_FAIL: return "FAIL";
        default:          return "UNKNOWN";
    }
}

const char *phx_qc_hint_str(phx_qc_hint_t h) {
    switch (h) {
        case PHX_QC_HINT_NONE:             return "none";
        case PHX_QC_HINT_RECAPTURE_IMAGE:  return "recapture_image";
        case PHX_QC_HINT_CHECK_CARTRIDGE:  return "check_cartridge";
        case PHX_QC_HINT_RECALIBRATE:      return "recalibrate";
        case PHX_QC_HINT_CHARGE_BATTERY:   return "charge_battery";
        case PHX_QC_HINT_SERVICE_REQUIRED: return "service_required";
        case PHX_QC_HINT_RERUN_TEST:       return "rerun_test";
        case PHX_QC_HINT_CHECK_ENVIRONMENT:return "check_environment";
        default:                           return "none";
    }
}
