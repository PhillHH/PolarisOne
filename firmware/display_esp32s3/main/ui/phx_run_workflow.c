#include "phx_run_workflow.h"
#include "phoenix_protocol.h"

#include <stdio.h>
#include <string.h>

static bool fits(int n, size_t cap) {
    return n > 0 && (size_t)n < cap;
}

static char normalize_sex(const char *sex) {
    if (!sex || !sex[0]) return 'U';
    char c = sex[0];
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    return (c == 'M' || c == 'F' || c == 'O') ? c : 'U';
}

static bool patient_char_ok(char c) {
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') ||
           c == '_' || c == '-';
}

static bool patient_number_ok(const char *s) {
    if (!s || !s[0]) return false;
    size_t len = 0;
    while (s[len]) {
        if (len + 1u >= PHX_DISPLAY_PATIENT_NUMBER_MAX) return false;
        if (!patient_char_ok(s[len])) return false;
        ++len;
    }
    return true;
}

static const char *find_key_value(const char *line, const char *key) {
    if (!line || !key) return NULL;
    char pattern[32];
    int n = snprintf(pattern, sizeof(pattern), "\"%s\":", key);
    if (!fits(n, sizeof(pattern))) return NULL;
    return strstr(line, pattern);
}

static bool json_get_bool(const char *line, const char *key, bool *out) {
    const char *p = find_key_value(line, key);
    if (!p || !out) return false;
    p = strchr(p, ':');
    if (!p) return false;
    ++p;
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

static bool json_get_u32(const char *line, const char *key, uint32_t *out) {
    const char *p = find_key_value(line, key);
    if (!p || !out) return false;
    p = strchr(p, ':');
    if (!p) return false;
    ++p;

    uint32_t v = 0;
    bool any = false;
    while (*p >= '0' && *p <= '9') {
        any = true;
        uint32_t digit = (uint32_t)(*p - '0');
        if (v > (UINT32_MAX - digit) / 10u) return false;
        v = v * 10u + digit;
        ++p;
    }
    if (!any) return false;
    *out = v;
    return true;
}

static bool json_get_short_string(const char *line, const char *key,
                                  char *out, size_t out_cap) {
    if (!out || out_cap == 0) return false;
    const char *p = find_key_value(line, key);
    if (!p) return false;
    p = strchr(p, ':');
    if (!p) return false;
    ++p;
    if (*p != '"') return false;
    ++p;
    size_t o = 0;
    while (*p && *p != '"' && o + 1u < out_cap) {
        out[o++] = *p++;
    }
    out[o] = 0;
    return o > 0 && *p == '"';
}

void phx_run_workflow_init(phx_run_workflow_t *wf) {
    if (!wf) return;
    memset(wf, 0, sizeof(*wf));
    wf->sex = 'U';
    wf->timer_enabled = true;
}

bool phx_run_workflow_set_context(phx_run_workflow_t *wf,
                                  const char *patient_number,
                                  const char *sex,
                                  uint16_t age_years,
                                  bool age_set) {
    if (!wf || !patient_number_ok(patient_number) ||
        (age_set && age_years > 150u)) {
        if (wf) phx_run_workflow_clear_context(wf);
        return false;
    }

    memset(wf->patient_number, 0, sizeof(wf->patient_number));
    snprintf(wf->patient_number, sizeof(wf->patient_number), "%s", patient_number);
    wf->sex = normalize_sex(sex);
    wf->age_years = age_years;
    wf->age_set = age_set;
    wf->context_present = true;
    return true;
}

void phx_run_workflow_clear_context(phx_run_workflow_t *wf) {
    if (!wf) return;
    memset(wf->patient_number, 0, sizeof(wf->patient_number));
    wf->sex = 'U';
    wf->age_years = 0;
    wf->age_set = false;
    wf->context_present = false;
}

bool phx_run_workflow_build_context_set(const phx_run_workflow_t *wf,
                                        char *out,
                                        size_t out_cap) {
    if (!wf || !wf->context_present || !out || out_cap == 0) return false;
    int n;
    if (wf->age_set) {
        n = snprintf(out, out_cap,
                     "{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\","
                     "\"action\":\"" PHX_UI_ACTION_RUN_CONTEXT_SET "\","
                     "\"patientNumber\":\"%s\",\"sex\":\"%c\",\"age\":%u}\n",
                     wf->patient_number,
                     wf->sex,
                     (unsigned)wf->age_years);
    } else {
        n = snprintf(out, out_cap,
                     "{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\","
                     "\"action\":\"" PHX_UI_ACTION_RUN_CONTEXT_SET "\","
                     "\"patientNumber\":\"%s\",\"sex\":\"%c\"}\n",
                     wf->patient_number,
                     wf->sex);
    }
    return fits(n, out_cap);
}

bool phx_run_workflow_build_context_clear(char *out, size_t out_cap) {
    if (!out || out_cap == 0) return false;
    int n = snprintf(out, out_cap,
                     "{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\","
                     "\"action\":\"" PHX_UI_ACTION_RUN_CONTEXT_CLEAR "\"}\n");
    return fits(n, out_cap);
}

bool phx_run_workflow_build_timer_status(char *out, size_t out_cap) {
    if (!out || out_cap == 0) return false;
    int n = snprintf(out, out_cap,
                     "{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\","
                     "\"action\":\"" PHX_UI_ACTION_TIMER_STATUS "\"}\n");
    return fits(n, out_cap);
}

bool phx_run_workflow_build_timer_start(uint32_t incubation_seconds,
                                        char *out,
                                        size_t out_cap) {
    if (!out || out_cap == 0 || incubation_seconds == 0) return false;
    int n = snprintf(out, out_cap,
                     "{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\","
                     "\"action\":\"" PHX_UI_ACTION_TIMER_START "\","
                     "\"incubationSeconds\":%u}\n",
                     (unsigned)incubation_seconds);
    return fits(n, out_cap);
}

bool phx_run_workflow_build_timer_stop(char *out, size_t out_cap) {
    if (!out || out_cap == 0) return false;
    int n = snprintf(out, out_cap,
                     "{\"op\":\"" PHX_DISPLAY_OP_UI_ACTION "\","
                     "\"action\":\"" PHX_UI_ACTION_TIMER_STOP "\"}\n");
    return fits(n, out_cap);
}

bool phx_run_workflow_apply_reader_line(phx_run_workflow_t *wf,
                                        const char *line) {
    if (!wf || !line) return false;

    if (strstr(line, "\"" PHX_DISPLAY_OP_INCUBATION_DONE "\"") ||
        strstr(line, "\"INCUBATION_DONE\"")) {
        wf->timer_visible = true;
        wf->timer_running = false;
        wf->timer_fired = true;
        wf->timer_remaining_ms = 0;
        return true;
    }

    if (strstr(line, "\"" PHX_DISPLAY_OP_TIMER_STATUS "\"")) {
        bool b = false;
        uint32_t v = 0;
        char state[16] = {0};

        wf->timer_visible = true;
        if (json_get_bool(line, "enabled", &b)) wf->timer_enabled = b;
        if (json_get_bool(line, "fired", &b)) wf->timer_fired = b;
        if (json_get_u32(line, "durationMs", &v)) wf->timer_duration_ms = v;
        if (json_get_u32(line, "remainingMs", &v)) wf->timer_remaining_ms = v;
        if (json_get_short_string(line, "state", state, sizeof(state))) {
            wf->timer_running = strcmp(state, "running") == 0;
            if (strcmp(state, "fired") == 0) wf->timer_fired = true;
        }
        return true;
    }

    if (strstr(line, "\"" PHX_DISPLAY_OP_UI_ACK "\"") &&
        strstr(line, "\"" PHX_UI_ACTION_RUN_CONTEXT_CLEAR "\"") &&
        strstr(line, "\"accepted\":true")) {
        phx_run_workflow_clear_context(wf);
        return true;
    }

    return false;
}
