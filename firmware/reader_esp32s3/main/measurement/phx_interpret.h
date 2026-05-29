#pragma once

/*
 * Polaris One — result interpretation / labelling (clean-room).
 *
 * Turns a measured value plus the assay's PRE-DEFINED reference range /
 * cutoff into the result-detail presentation seen on the device:
 *   - a status (low / normal / high, or negative / positive),
 *   - a severity for colour (OK=green, WARN=amber, ALERT=red),
 *   - a default label string ("optimal", "low", "high", "positive",
 *     "negative", "invalid"),
 *   - a reference-range text ("4 - 6.5 %", "5 - 9 /uL").
 *
 * REGULATORY (IVDR Class A): this only APPLIES, deterministically, the
 * reference range / cutoff that the assay or cartridge already defines —
 * it does not invent cutoffs and uses no inference/AI. The diagnostic
 * intelligence lives in the assay definition; the reader instrument just
 * classifies a number against the supplied limits and formats it for
 * display. That keeps the reader a Class A measuring instrument
 * (Ground Rule 7). The label is a default; the UI/i18n layer may map the
 * status to assay-specific or localised wording.
 *
 * Pure, deterministic, host-testable.
 */

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_INTERP_INVALID = 0,  /* not reportable / outside measurable range */
    PHX_INTERP_LOW,          /* quantitative: below reference */
    PHX_INTERP_NORMAL,       /* quantitative: within reference */
    PHX_INTERP_HIGH,         /* quantitative: above reference */
    PHX_INTERP_NEGATIVE,     /* qualitative: below cutoff */
    PHX_INTERP_POSITIVE,     /* qualitative: at/above cutoff */
} phx_interp_status_t;

typedef enum {
    PHX_INTERP_SEV_OK = 0,   /* green  — value within reference / negative */
    PHX_INTERP_SEV_WARN,     /* dark orange — out of reference (below or above) */
    PHX_INTERP_SEV_ALERT,    /* red    — invalid / QC-blocked (or reactive positive) */
} phx_interp_severity_t;

typedef struct {
    bool        qualitative; /* assay intent: true = positive/negative */
    float       value;       /* measured concentration / signal */
    float       low;         /* reference low (quantitative); 0 if unused */
    float       high;        /* reference high (quantitative); 0 if unused */
    float       cutoff;      /* qualitative decision cutoff */
    const char *unit;        /* e.g. "%", "/uL" (may be NULL) */
    bool        valid;       /* measurement valid (e.g. control detected) */
    bool        reportable;  /* QC did not block the result */
} phx_interp_input_t;

typedef struct {
    phx_interp_status_t   status;
    phx_interp_severity_t severity;
    char                  label[16];      /* default display label */
    char                  range_text[40]; /* reference-range text */
    bool                  reportable;
} phx_interp_t;

/* Classify + format. Always returns a populated struct; an invalid or
 * non-reportable input yields PHX_INTERP_INVALID. */
phx_interp_t phx_interpret(const phx_interp_input_t *in);

const char *phx_interp_status_str(phx_interp_status_t s);
const char *phx_interp_severity_str(phx_interp_severity_t s);

#ifdef __cplusplus
}
#endif
