/*
 * Polaris One — transient patient run context (clean-room).
 * See phx_run_context.h for the data-protection / Class A posture.
 */

#include "phx_run_context.h"

#include <stdio.h>
#include <string.h>

void phx_run_context_clear(phx_run_context_t *ctx) {
    if (!ctx) return;
    memset(ctx, 0, sizeof(*ctx));   /* scrub: no residual patient data */
    ctx->sex = PHX_SEX_UNKNOWN;
}

static bool valid_number_char(char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           c == '-' || c == '_';
}

static phx_sex_t sanitise_sex(phx_sex_t s) {
    switch (s) {
        case PHX_SEX_MALE:
        case PHX_SEX_FEMALE:
        case PHX_SEX_OTHER:
        case PHX_SEX_UNKNOWN:
            return s;
        default:
            return PHX_SEX_UNKNOWN;
    }
}

bool phx_run_context_set(phx_run_context_t *ctx,
                         const char *patient_number,
                         phx_sex_t sex,
                         uint16_t age_years, bool age_set) {
    if (!ctx) return false;
    phx_run_context_clear(ctx);

    if (!patient_number) return false;
    size_t n = strnlen(patient_number, PHX_PATIENT_NUMBER_MAX);
    if (n == 0 || n >= PHX_PATIENT_NUMBER_MAX) return false;   /* empty or too long */
    for (size_t i = 0; i < n; ++i) {
        if (!valid_number_char(patient_number[i])) return false; /* reject names/PII/JSON-unsafe */
    }
    memcpy(ctx->patient_number, patient_number, n);
    ctx->patient_number[n] = '\0';

    ctx->sex = sanitise_sex(sex);
    if (age_set && age_years <= 150u) {
        ctx->age_years = age_years;
        ctx->age_set = true;
    } else {
        ctx->age_years = 0;
        ctx->age_set = false;
    }
    ctx->present = true;
    return true;
}

const char *phx_sex_str(phx_sex_t s) {
    switch (s) {
        case PHX_SEX_MALE:   return "M";
        case PHX_SEX_FEMALE: return "F";
        case PHX_SEX_OTHER:  return "O";
        default:             return "U";
    }
}

phx_sex_t phx_sex_from_str(const char *s) {
    if (!s || !s[0]) return PHX_SEX_UNKNOWN;
    switch (s[0]) {
        case 'M': case 'm': return PHX_SEX_MALE;
        case 'F': case 'f': return PHX_SEX_FEMALE;
        case 'O': case 'o': case 'X': case 'x': case 'D': case 'd':
            return PHX_SEX_OTHER;
        default: return PHX_SEX_UNKNOWN;
    }
}

int phx_run_context_to_json(const phx_run_context_t *ctx, char *buf, size_t cap) {
    if (!buf || cap == 0) return -1;
    if (!ctx || !ctx->present) {
        return snprintf(buf, cap, "{\"present\":false}");
    }
    /* patient_number charset is JSON-safe by construction (no quotes/backslash). */
    if (ctx->age_set) {
        return snprintf(buf, cap,
                        "{\"present\":true,\"patientNumber\":\"%s\",\"sex\":\"%s\",\"age\":%u}",
                        ctx->patient_number, phx_sex_str(ctx->sex),
                        (unsigned)ctx->age_years);
    }
    return snprintf(buf, cap,
                    "{\"present\":true,\"patientNumber\":\"%s\",\"sex\":\"%s\"}",
                    ctx->patient_number, phx_sex_str(ctx->sex));
}
