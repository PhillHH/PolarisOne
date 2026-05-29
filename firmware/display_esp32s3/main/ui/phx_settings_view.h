#pragma once

/*
 * Polaris One display settings view model.
 *
 * Parses the compact Reader->Display settings snapshot used by the round
 * display. User settings remain owned by the Reader NVS store; this module
 * only holds a small presentation cache.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_SETTINGS_VIEW_LOCALE_LEN    12
#define PHX_SETTINGS_VIEW_TEXT_LEN      32
#define PHX_SETTINGS_VIEW_EMPLOYEE_LEN  40

typedef struct {
    bool visible;
    char locale[PHX_SETTINGS_VIEW_LOCALE_LEN];
    char timezone[PHX_SETTINGS_VIEW_TEXT_LEN];
    char date_format[PHX_SETTINGS_VIEW_TEXT_LEN];
    char time_format[PHX_SETTINGS_VIEW_TEXT_LEN];
    char number_format[PHX_SETTINGS_VIEW_TEXT_LEN];
    char units[PHX_SETTINGS_VIEW_TEXT_LEN];
    char employee_name[PHX_SETTINGS_VIEW_EMPLOYEE_LEN];
    char qc_date[PHX_SETTINGS_VIEW_TEXT_LEN];
    char qc_valid_until[PHX_SETTINGS_VIEW_TEXT_LEN];  /* C-142: "YYYY-MM-DD" or "" (Settings/About) */
    char qc_status[PHX_SETTINGS_VIEW_TEXT_LEN];       /* C-142: valid/expiring_soon/expired/unknown */
    bool wifi_enabled;
    bool sound_enabled;
    uint8_t display_brightness;
} phx_settings_view_t;

void phx_settings_view_init(phx_settings_view_t *view);
void phx_settings_view_clear(phx_settings_view_t *view);
bool phx_settings_view_apply_reader_line(phx_settings_view_t *view, const char *line);

#ifdef __cplusplus
}
#endif
