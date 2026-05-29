#pragma once

/*
 * Clean-room compatibility mapping for legacy numeric reader errors observed
 * in the Care workflow. Phoenix still emits stable PHX_ERR_* strings as the
 * primary contract; legacy numbers/aliases are optional metadata for host
 * adapters that need to show older UI-specific messages.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *phoenix_code;
    int32_t legacy_code;          /* -1 when the source was alias-only */
    const char *legacy_alias;     /* neutralized observed host alias, if any */
    const char *legacy_reason;    /* stable machine-readable reason */
} phx_error_compat_t;

const phx_error_compat_t *phx_error_compat_lookup(const char *code_or_alias);

const phx_error_compat_t *phx_error_compat_lookup_legacy_code(int32_t legacy_code);

const char *phx_error_stable_code(const char *code_or_alias);

#ifdef __cplusplus
}
#endif
