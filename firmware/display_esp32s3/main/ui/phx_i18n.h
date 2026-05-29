#pragma once

/*
 * Phoenix UI internationalization (i18n).
 *
 * Compact string-table lookup by key + locale. Strings are baked into
 * the firmware at build time (no dynamic loading) to keep the table
 * tamper-resistant and to avoid font/codepage surprises.
 *
 * Supported locales:
 *   EU/common Europe pack: en,de,fr,es,it,pt,nl,pl,cs,sk,sl,hr,hu,ro,
 *   bg,el,da,sv,fi,et,lv,lt,ga,mt,no,is,uk,ru,tr,sr,sq,mk
 *   Additional requested markets: zh, ar.
 *
 * Add more by extending the locale enum here, phoenix_locales.h, and
 * the locale table in phx_i18n.c.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PHX_LOCALE_EN = 0,
    PHX_LOCALE_DE,
    PHX_LOCALE_FR,
    PHX_LOCALE_ES,
    PHX_LOCALE_IT,
    PHX_LOCALE_PT,
    PHX_LOCALE_NL,
    PHX_LOCALE_PL,
    PHX_LOCALE_CS,
    PHX_LOCALE_SK,
    PHX_LOCALE_SL,
    PHX_LOCALE_HR,
    PHX_LOCALE_HU,
    PHX_LOCALE_RO,
    PHX_LOCALE_BG,
    PHX_LOCALE_EL,
    PHX_LOCALE_DA,
    PHX_LOCALE_SV,
    PHX_LOCALE_FI,
    PHX_LOCALE_ET,
    PHX_LOCALE_LV,
    PHX_LOCALE_LT,
    PHX_LOCALE_GA,
    PHX_LOCALE_MT,
    PHX_LOCALE_NO,
    PHX_LOCALE_IS,
    PHX_LOCALE_UK,
    PHX_LOCALE_RU,
    PHX_LOCALE_TR,
    PHX_LOCALE_SR,
    PHX_LOCALE_SQ,
    PHX_LOCALE_MK,
    PHX_LOCALE_ZH,
    PHX_LOCALE_AR,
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
    PHX_STR_MENU_START,
    PHX_STR_MENU_CALIBRATE,
    PHX_STR_MENU_STATUS,
    PHX_STR_MENU_SETTINGS,
    PHX_STR_UNAVAILABLE,
    PHX_STR_NO_ACTION,
    PHX_STR_COUNT,
} phx_str_id_t;

void          phx_i18n_set_locale(phx_locale_t locale);
phx_locale_t  phx_i18n_get_locale(void);

const char   *phx_i18n_get(phx_str_id_t id);
const char   *phx_i18n_locale_str(phx_locale_t l);
phx_locale_t  phx_i18n_locale_from_code(const char *iso_code);
bool          phx_i18n_locale_is_rtl(phx_locale_t l);
const char   *phx_i18n_supported_locales_csv(void);

#ifdef __cplusplus
}
#endif
