#pragma once

/*
 * Phoenix UI internationalization (i18n).
 *
 * Compact string-table lookup by key + locale. Strings are baked into
 * the firmware at build time (no dynamic loading) to keep the table
 * tamper-resistant and to avoid font/codepage surprises.
 *
 * Supported locales (initial set):
 *   en  English
 *   de  German
 *   fr  French
 *   es  Spanish
 *   pl  Polish
 *
 * Add more by extending the s_strings array in phx_i18n.c.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_LOCALE_EN = 0,
    PHX_LOCALE_DE,
    PHX_LOCALE_FR,
    PHX_LOCALE_ES,
    PHX_LOCALE_PL,
    PHX_LOCALE_COUNT,
} phx_locale_t;

typedef enum {
    PHX_STR_BOOT = 0,
    PHX_STR_IDLE,
    PHX_STR_INSERT_CARTRIDGE,
    PHX_STR_READING_CARTRIDGE,
    PHX_STR_APPLY_SAMPLE,
    PHX_STR_MEASURING,
    PHX_STR_DONE,
    PHX_STR_RESULT_POSITIVE,
    PHX_STR_RESULT_NEGATIVE,
    PHX_STR_ERROR_GENERIC,
    PHX_STR_ERROR_NO_CONTROL,
    PHX_STR_ERROR_LOW_BATTERY,
    PHX_STR_CARTRIDGE_EXPIRED,
    PHX_STR_FIRMWARE_UPDATE,
    PHX_STR_PLEASE_WAIT,
    PHX_STR_COUNT,
} phx_str_id_t;

void          phx_i18n_set_locale(phx_locale_t locale);
phx_locale_t  phx_i18n_get_locale(void);

const char   *phx_i18n_get(phx_str_id_t id);
const char   *phx_i18n_locale_str(phx_locale_t l);
phx_locale_t  phx_i18n_locale_from_code(const char *iso_code);

#ifdef __cplusplus
}
#endif
