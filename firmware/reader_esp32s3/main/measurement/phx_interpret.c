/*
 * Polaris One — result interpretation / labelling (clean-room).
 * See phx_interpret.h for the contract and the Class A note.
 */

#include "phx_interpret.h"

#include <stdio.h>
#include <string.h>

static void set_label(phx_interp_t *r, const char *s) {
    snprintf(r->label, sizeof(r->label), "%s", s ? s : "");
}

static void format_range(phx_interp_t *r, const phx_interp_input_t *in) {
    const char *unit = (in->unit && in->unit[0]) ? in->unit : "";
    if (in->qualitative) {
        if (in->low != 0.0f || in->high != 0.0f) {
            snprintf(r->range_text, sizeof(r->range_text), "%g - %g %s",
                     (double)in->low, (double)in->high, unit);
        } else {
            snprintf(r->range_text, sizeof(r->range_text), ">= %g %s",
                     (double)in->cutoff, unit);
        }
    } else {
        snprintf(r->range_text, sizeof(r->range_text), "%g - %g %s",
                 (double)in->low, (double)in->high, unit);
    }
    /* trim a trailing space when the unit is empty */
    size_t n = strlen(r->range_text);
    while (n > 0 && r->range_text[n - 1] == ' ') r->range_text[--n] = '\0';
}

phx_interp_t phx_interpret(const phx_interp_input_t *in) {
    phx_interp_t r;
    memset(&r, 0, sizeof(r));
    r.status = PHX_INTERP_INVALID;
    r.severity = PHX_INTERP_SEV_ALERT;
    set_label(&r, "invalid");
    r.range_text[0] = '\0';
    r.reportable = false;

    if (!in) return r;
    format_range(&r, in);

    if (!in->valid || !in->reportable) {
        /* QC/validity gate already failed — never present a normal label. */
        return r;
    }
    r.reportable = true;

    if (in->qualitative) {
        if (in->value >= in->cutoff) {
            r.status = PHX_INTERP_POSITIVE;
            r.severity = PHX_INTERP_SEV_ALERT;
            set_label(&r, "positive");
        } else {
            r.status = PHX_INTERP_NEGATIVE;
            r.severity = PHX_INTERP_SEV_OK;
            set_label(&r, "negative");
        }
        return r;
    }

    /* Quantitative: classify against the reference window [low, high].
     * Colour scheme (per the device): in range -> green (SEV_OK); out of
     * reference -> dark orange (SEV_WARN); the status (LOW vs HIGH) lets
     * the display shade below vs above. Red (SEV_ALERT) is reserved for
     * invalid / QC-blocked results. */
    if (in->high > in->low) {
        if (in->value < in->low) {
            r.status = PHX_INTERP_LOW;
            r.severity = PHX_INTERP_SEV_WARN;   /* below reference -> dark orange */
            set_label(&r, "low");
        } else if (in->value > in->high) {
            r.status = PHX_INTERP_HIGH;
            r.severity = PHX_INTERP_SEV_WARN;   /* above reference -> orange */
            set_label(&r, "high");
        } else {
            r.status = PHX_INTERP_NORMAL;
            r.severity = PHX_INTERP_SEV_OK;
            set_label(&r, "optimal");
        }
    } else {
        /* No usable reference window — report the value without a verdict. */
        r.status = PHX_INTERP_NORMAL;
        r.severity = PHX_INTERP_SEV_OK;
        set_label(&r, "result");
    }
    return r;
}

const char *phx_interp_status_str(phx_interp_status_t s) {
    switch (s) {
        case PHX_INTERP_LOW:      return "low";
        case PHX_INTERP_NORMAL:   return "normal";
        case PHX_INTERP_HIGH:     return "high";
        case PHX_INTERP_NEGATIVE: return "negative";
        case PHX_INTERP_POSITIVE: return "positive";
        default:                  return "invalid";
    }
}

const char *phx_interp_severity_str(phx_interp_severity_t s) {
    switch (s) {
        case PHX_INTERP_SEV_OK:    return "ok";
        case PHX_INTERP_SEV_WARN:  return "warn";
        case PHX_INTERP_SEV_ALERT: return "alert";
        default:                   return "alert";
    }
}

/* ---- A7: device-compatible status code + reference band ----------------- */

phx_interp_band_t phx_interp_range_band(float value, float low, float high) {
    if (!(high > low)) return PHX_INTERP_RANGE_IN;   /* no usable window */
    if (value >= low && value <= high) return PHX_INTERP_RANGE_IN;
    float band = (high - low) * 0.10f;
    if (value >= low - band && value <= high + band) return PHX_INTERP_RANGE_BOUNDARY;
    return PHX_INTERP_RANGE_OUT;
}

phx_conc_status_t phx_interp_status_code(const phx_interp_t *r,
                                         const phx_interp_input_t *in,
                                         bool control_below_threshold) {
    if (control_below_threshold) return PHX_CONC_STATUS_CONTROL_BELOW_THRESHOLD;
    if (!r || !in) return PHX_CONC_STATUS_NOT_VALID;
    if (!r->reportable || r->status == PHX_INTERP_INVALID)
        return PHX_CONC_STATUS_NOT_VALID;
    /* A valid qualitative read does not use the quantitative range codes;
     * map it to VALID_RANGE ("a valid measurement"). */
    if (in->qualitative) return PHX_CONC_STATUS_VALID_RANGE;
    /* Quantitative. Order matters: the lower-bound/zero case wins first. */
    if (in->value <= 0.0f || in->value == in->low)
        return PHX_CONC_STATUS_EQUALS_LOWER_OR_ZERO;
    if (in->high > in->low) {
        if (in->value < in->low)  return PHX_CONC_STATUS_BELOW_LOWER_BOUND;
        if (in->value > in->high) return PHX_CONC_STATUS_ABOVE_UPPER_BOUND;
        return PHX_CONC_STATUS_VALID_RANGE;
    }
    return PHX_CONC_STATUS_VALID_RANGE;   /* no window: a valid number */
}

const char *phx_conc_status_str(phx_conc_status_t s) {
    switch (s) {
        case PHX_CONC_STATUS_VALID_RANGE:             return "valid_range";
        case PHX_CONC_STATUS_BELOW_LOWER_BOUND:       return "below_lower";
        case PHX_CONC_STATUS_EQUALS_LOWER_OR_ZERO:    return "equals_lower_or_zero";
        case PHX_CONC_STATUS_ABOVE_UPPER_BOUND:       return "above_upper";
        case PHX_CONC_STATUS_CONTROL_BELOW_THRESHOLD: return "control_below_threshold";
        default:                                      return "not_valid";
    }
}
