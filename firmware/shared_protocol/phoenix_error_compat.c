#include "phoenix_error_compat.h"

#include "phoenix_protocol.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static const phx_error_compat_t s_legacy_errors[] = {
    { PHX_ERR_CARTRIDGE_UNSUPPORTED, 771,   "unsupportedLftInfoVersion",
      "cartridge_metadata_unsupported_version" },
    { PHX_ERR_TIMEOUT,               13059, "nfcReadTimeout",
      "nfc_read_timeout" },
    { PHX_ERR_IO_ERROR,              1538,  "cartridgeCannotReadData",
      "cartridge_read_failed" },
    { PHX_ERR_IO_ERROR,              1540,  "cartridgeCannotReadData",
      "cartridge_read_failed" },
    { PHX_ERR_IO_ERROR,              1541,  "cartridgeCannotReadData",
      "cartridge_read_failed" },
    { PHX_ERR_IO_ERROR,              1542,  "cartridgeCannotReadData",
      "cartridge_read_failed" },
    { PHX_ERR_CARTRIDGE_EXPIRED,     10101, "cartridgeExpired",
      "cartridge_expired" },
    { PHX_ERR_CARTRIDGE_MISMATCH,    -1,    "measurementAnotherCartridge",
      "measurement_cartridge_mismatch" },
    { PHX_ERR_CONTROL_FAILED,        -1,    "noControlLineFound",
      "control_line_not_found" },
};

static bool parse_i32(const char *s, int32_t *out) {
    if (!s || !*s || !out) return false;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (!end || *end != '\0') return false;
    if (v < INT32_MIN || v > INT32_MAX) return false;
    *out = (int32_t)v;
    return true;
}

const phx_error_compat_t *phx_error_compat_lookup_legacy_code(int32_t legacy_code) {
    for (size_t i = 0; i < sizeof(s_legacy_errors) / sizeof(s_legacy_errors[0]); ++i) {
        if (s_legacy_errors[i].legacy_code == legacy_code) {
            return &s_legacy_errors[i];
        }
    }
    return NULL;
}

const phx_error_compat_t *phx_error_compat_lookup(const char *code_or_alias) {
    if (!code_or_alias || !*code_or_alias) return NULL;

    int32_t legacy_code = 0;
    if (parse_i32(code_or_alias, &legacy_code)) {
        return phx_error_compat_lookup_legacy_code(legacy_code);
    }

    for (size_t i = 0; i < sizeof(s_legacy_errors) / sizeof(s_legacy_errors[0]); ++i) {
        const phx_error_compat_t *m = &s_legacy_errors[i];
        if (m->legacy_alias && strcmp(code_or_alias, m->legacy_alias) == 0) {
            return m;
        }
    }
    return NULL;
}

const char *phx_error_stable_code(const char *code_or_alias) {
    const phx_error_compat_t *compat = phx_error_compat_lookup(code_or_alias);
    if (compat && compat->phoenix_code) {
        return compat->phoenix_code;
    }
    return (code_or_alias && *code_or_alias) ? code_or_alias : PHX_ERR_IO_ERROR;
}
