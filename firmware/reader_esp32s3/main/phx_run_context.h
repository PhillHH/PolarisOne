#pragma once

/*
 * Polaris One — transient patient run context (clean-room).
 *
 * When the operator runs a test they may label it with a PSEUDONYMOUS
 * patient NUMBER (not a name), a sex, and an age. This context is attached
 * to the result output so the host report / LIMS can use it.
 *
 * DATA-PROTECTION / IVDR Class A posture (binding):
 *   - The context lives in RAM ONLY. It is NEVER written to NVS / flash —
 *     the reader keeps no patient database (consistent with Ground Rule 7
 *     and GDPR data minimisation). It is cleared after the run and lost on
 *     power-down.
 *   - The patient identifier is a pseudonymous NUMBER / code, not a name.
 *     The accepted character set excludes spaces, quotes and control
 *     characters, both for JSON safety and to discourage entering names.
 *   - Sex and age are minimal demographic context only; nothing here is a
 *     diagnosis, so Class A is unaffected.
 *
 * Pure data + validation; host-testable.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_PATIENT_NUMBER_MAX 32   /* incl. NUL */

typedef enum {
    PHX_SEX_UNKNOWN = 0,
    PHX_SEX_MALE,
    PHX_SEX_FEMALE,
    PHX_SEX_OTHER,
} phx_sex_t;

typedef struct {
    bool      present;                          /* a context has been set */
    char      patient_number[PHX_PATIENT_NUMBER_MAX];
    phx_sex_t sex;
    uint16_t  age_years;                        /* valid only if age_set */
    bool      age_set;
} phx_run_context_t;

/* Wipe the context (RAM scrub). Call after a run and at boot. */
void phx_run_context_clear(phx_run_context_t *ctx);

/* Set the context. `patient_number` is validated: 1..PHX_PATIENT_NUMBER_MAX-1
 * chars from [A-Za-z0-9_-] (pseudonymous id). `age_years` is honoured only
 * when `age_set` is true and age <= 150. Returns false (and clears) on an
 * invalid patient number. sex/age are sanitised. */
bool phx_run_context_set(phx_run_context_t *ctx,
                         const char *patient_number,
                         phx_sex_t sex,
                         uint16_t age_years, bool age_set);

/* Serialise to a compact JSON object:
 *   {"patientNumber":"...","sex":"M|F|O|U","age":NN}
 * (age omitted when not set). Returns the snprintf length, or writes
 * {"present":false} when no context is set. */
int phx_run_context_to_json(const phx_run_context_t *ctx, char *buf, size_t cap);

const char *phx_sex_str(phx_sex_t s);
phx_sex_t   phx_sex_from_str(const char *s);

#ifdef __cplusplus
}
#endif
