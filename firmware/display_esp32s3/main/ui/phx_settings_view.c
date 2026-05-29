#include "phx_settings_view.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "phoenix_protocol.h"

static void copy_text(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    if (!src) src = "";
    size_t n = strnlen(src, cap - 1u);
    memcpy(dst, src, n);
    dst[n] = 0;
}

static bool json_get_string(const char *line, const char *key,
                            char *dst, size_t dst_cap) {
    if (!line || !key || !dst || dst_cap == 0) return false;
    char pattern[48];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\":\"", key);
    if (n <= 0 || n >= (int)sizeof(pattern)) return false;

    const char *p = strstr(line, pattern);
    if (!p) return false;
    p += (size_t)n;

    size_t o = 0;
    while (*p && *p != '"' && o + 1u < dst_cap) {
        if (*p == '\\' && p[1]) ++p;
        dst[o++] = *p++;
    }
    dst[o] = 0;
    return *p == '"';
}

static bool json_get_u32(const char *line, const char *key, uint32_t *out) {
    if (!line || !key || !out) return false;
    char pattern[48];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    if (n <= 0 || n >= (int)sizeof(pattern)) return false;
    const char *p = strstr(line, pattern);
    if (!p) return false;
    p += (size_t)n;
    char *end = NULL;
    unsigned long v = strtoul(p, &end, 10);
    if (end == p) return false;
    *out = (uint32_t)v;
    return true;
}

static bool json_get_bool(const char *line, const char *key, bool *out) {
    if (!line || !key || !out) return false;
    char pattern[48];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    if (n <= 0 || n >= (int)sizeof(pattern)) return false;
    const char *p = strstr(line, pattern);
    if (!p) return false;
    p += (size_t)n;
    if (strncmp(p, "true", 4) == 0) {
        *out = true;
        return true;
    }
    if (strncmp(p, "false", 5) == 0) {
        *out = false;
        return true;
    }
    return false;
}

void phx_settings_view_init(phx_settings_view_t *view) {
    if (!view) return;
    memset(view, 0, sizeof(*view));
    copy_text(view->locale, sizeof(view->locale), "en");
    copy_text(view->timezone, sizeof(view->timezone), "UTC");
    copy_text(view->date_format, sizeof(view->date_format), "yyyy-MM-dd");
    copy_text(view->time_format, sizeof(view->time_format), "24h");
    copy_text(view->number_format, sizeof(view->number_format), "dot");
    copy_text(view->units, sizeof(view->units), "metric");
    view->sound_enabled = true;
    view->display_brightness = 80;
}

void phx_settings_view_clear(phx_settings_view_t *view) {
    if (!view) return;
    view->visible = false;
}

bool phx_settings_view_apply_reader_line(phx_settings_view_t *view, const char *line) {
    if (!view || !line) return false;
    if (strstr(line, "\"op\":\"" PHX_DISPLAY_OP_SETTINGS_SNAPSHOT "\"") == NULL) {
        return false;
    }

    phx_settings_view_init(view);
    (void)json_get_string(line, "locale", view->locale, sizeof(view->locale));
    (void)json_get_string(line, "timezone", view->timezone, sizeof(view->timezone));
    (void)json_get_string(line, "dateFormat", view->date_format, sizeof(view->date_format));
    (void)json_get_string(line, "timeFormat", view->time_format, sizeof(view->time_format));
    (void)json_get_string(line, "numberFormat", view->number_format, sizeof(view->number_format));
    (void)json_get_string(line, "units", view->units, sizeof(view->units));
    (void)json_get_string(line, "employeeName",
                          view->employee_name, sizeof(view->employee_name));
    (void)json_get_string(line, "qcDate", view->qc_date, sizeof(view->qc_date));
    (void)json_get_string(line, "qcValidUntil",
                          view->qc_valid_until, sizeof(view->qc_valid_until));
    (void)json_get_string(line, "qcStatus", view->qc_status, sizeof(view->qc_status));
    (void)json_get_bool(line, "wifiEnabled", &view->wifi_enabled);
    (void)json_get_bool(line, "soundEnabled", &view->sound_enabled);

    uint32_t brightness = view->display_brightness;
    if (json_get_u32(line, "displayBrightness", &brightness)) {
        if (brightness > 100u) brightness = 100u;
        view->display_brightness = (uint8_t)brightness;
    }
    view->visible = true;
    return true;
}
