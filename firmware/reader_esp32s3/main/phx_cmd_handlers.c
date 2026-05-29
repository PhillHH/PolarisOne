/*
 * Phoenix command handlers — clean-room.
 */

#include "phx_cmd_handlers.h"

#include <stdio.h>
#include <string.h>

#include "phx_assay_catalog.h"
#include "phx_audit_log.h"
#include "phx_cartridge.h"
#include "phx_factory.h"
#include "phx_logs_export.h"
#include "phx_rtc.h"
#include "phx_secure_wipe.h"

#if __has_include("esp_timer.h")
#  include "esp_timer.h"
#endif

static uint32_t now_ms(void) {
#if __has_include("esp_timer.h")
    return (uint32_t)(esp_timer_get_time() / 1000);
#else
    return 0;
#endif
}

/* ---------- factory test ---------- */

int phx_cmd_factory_test_start(char *buf, size_t cap) {
    if (!buf || cap == 0) return -1;
    esp_err_t e = phx_factory_start();
    return snprintf(buf, cap,
                    "{\"started\":%s,\"error\":%d}",
                    e == ESP_OK ? "true" : "false", (int)e);
}

int phx_cmd_factory_test_abort(char *buf, size_t cap) {
    if (!buf || cap == 0) return -1;
    phx_factory_abort();
    return snprintf(buf, cap, "{\"aborted\":true}");
}

int phx_cmd_factory_test_status(char *buf, size_t cap) {
    if (!buf || cap == 0) return -1;
    phx_factory_status_t st = phx_factory_status();
    int n = snprintf(buf, cap,
                     "{\"state\":\"%s\",\"current_step\":%u,\"total_steps\":%u,"
                     "\"passed\":%u,\"failed\":%u,\"duration_ms\":%u,\"steps\":[",
                     phx_factory_state_str(st.state),
                     (unsigned)st.current_step,
                     (unsigned)st.total_steps,
                     (unsigned)st.passed,
                     (unsigned)st.failed,
                     (unsigned)st.duration_ms);
    if (n < 0 || n >= (int)cap) return n;
    for (uint8_t i = 0; i < st.total_steps && n + 32 < (int)cap; ++i) {
        n += snprintf(buf + n, cap - (size_t)n,
                      "%s{\"name\":\"%s\",\"result\":\"%s\",\"measured\":%d,\"error\":%u}",
                      i == 0 ? "" : ",",
                      st.steps[i].name,
                      phx_factory_step_result_str(st.steps[i].result),
                      (int)st.steps[i].measured,
                      (unsigned)st.steps[i].error_code);
    }
    if (n + 2 < (int)cap) {
        buf[n++] = ']';
        buf[n++] = '}';
        buf[n] = 0;
    }
    return n;
}

/* ---------- secure wipe ---------- */

int phx_cmd_secure_wipe(const char *token, char *buf, size_t cap) {
    if (!buf || cap == 0) return -1;
    esp_err_t e = phx_secure_wipe_begin(token);
    /* If it succeeds, the device reboots and we never get here. We
     * only return on the rejection path. */
    phx_wipe_status_t st = phx_secure_wipe_status();
    return snprintf(buf, cap,
                    "{\"accepted\":%s,\"state\":\"%s\",\"error\":%d}",
                    (e == ESP_OK) ? "true" : "false",
                    phx_secure_wipe_state_str(st.state),
                    (int)st.last_error);
}

/* ---------- assay catalog ---------- */

int phx_cmd_assay_list(char *buf, size_t cap) {
    if (!buf || cap == 0) return -1;
    int n = snprintf(buf, cap, "{\"count\":%u,\"items\":[", phx_assay_count());
    if (n < 0 || n >= (int)cap) return n;
    for (uint16_t i = 0; i < phx_assay_count() && n + 64 < (int)cap; ++i) {
        const phx_assay_default_t *a = phx_assay_by_index(i);
        if (!a) break;
        n += snprintf(buf + n, cap - (size_t)n,
                      "%s{\"code\":\"%s\",\"name\":\"%s\",\"loinc\":\"%s\","
                      "\"unit\":\"%s\",\"family\":\"%s\",\"intent\":\"%s\"}",
                      i == 0 ? "" : ",",
                      a->code, a->name, a->loinc, a->unit,
                      phx_assay_family_str(a->family),
                      phx_assay_intent_str(a->intent));
    }
    if (n + 2 < (int)cap) {
        buf[n++] = ']';
        buf[n++] = '}';
        buf[n] = 0;
    }
    return n;
}

int phx_cmd_assay_get(const char *code, char *buf, size_t cap) {
    if (!buf || cap == 0 || !code) return -1;
    const phx_assay_default_t *a = phx_assay_lookup_by_code(code);
    if (!a) {
        return snprintf(buf, cap, "{\"found\":false,\"code\":\"%s\"}", code);
    }
    return snprintf(buf, cap,
        "{\"found\":true,\"code\":\"%s\",\"name\":\"%s\",\"loinc\":\"%s\","
        "\"unit\":\"%s\",\"family\":\"%s\",\"intent\":\"%s\","
        "\"incubation_s\":%u,\"low\":%.3f,\"high\":%.3f,"
        "\"placeholder_5pl\":{\"a\":%.3f,\"b\":%.3f,\"c\":%.3f,\"d\":%.3f,\"g\":%.3f}}",
        a->code, a->name, a->loinc, a->unit,
        phx_assay_family_str(a->family),
        phx_assay_intent_str(a->intent),
        (unsigned)a->typical_incubation_seconds,
        a->expected_low_boundary,
        a->expected_high_boundary,
        a->placeholder_test_5pl.a,
        a->placeholder_test_5pl.b,
        a->placeholder_test_5pl.c,
        a->placeholder_test_5pl.d,
        a->placeholder_test_5pl.g);
}

/* ---------- cartridge status ---------- */

int phx_cmd_cartridge_status(char *buf, size_t cap) {
    if (!buf || cap == 0) return -1;
    phx_cart_mount_status_t st = phx_cart_mount_status();
    return snprintf(buf, cap,
        "{\"state\":\"%s\",\"cartridge_present\":%s,\"metadata_present\":%s,"
        "\"decode_status\":%d,\"tag_uid_len\":%u,\"last_change_ms\":%u,"
        "\"metadata\":{\"name\":\"%s\",\"lot\":\"%s\",\"ref\":\"%s\","
        "\"exp_year\":%u,\"exp_month\":%u,\"strip_count\":%u}}",
        phx_cart_mount_state_str(st.state),
        st.cartridge_present ? "true" : "false",
        st.metadata_present ? "true" : "false",
        (int)st.last_decode_status,
        (unsigned)st.tag.uid_len,
        (unsigned)st.last_change_uptime_ms,
        st.metadata_present ? st.metadata.name : "",
        st.metadata_present ? st.metadata.lot : "",
        st.metadata_present ? st.metadata.ref_number : "",
        (unsigned)(st.metadata_present ? st.metadata.expiration_year : 0),
        (unsigned)(st.metadata_present ? st.metadata.expiration_month : 0),
        (unsigned)(st.metadata_present ? st.metadata.strip_count : 0));
}

/* ---------- logs export ---------- */

int phx_cmd_logs_export(uint32_t since_seq, uint32_t max_records,
                        void (*line_emitter)(const char *line, void *u),
                        void *user) {
    if (!line_emitter) return -1;
    phx_logs_filter_t f = {
        .kind = (since_seq > 0) ? PHX_LOGS_FILTER_SINCE_SEQ : PHX_LOGS_FILTER_ALL,
        .since_seq = since_seq,
        .max_records = max_records,
    };
    return phx_logs_export(&f, line_emitter, user);
}

/* ---------- RTC ---------- */

int phx_cmd_rtc_set(int64_t unix_seconds, char *buf, size_t cap) {
    if (!buf || cap == 0) return -1;
    esp_err_t e = phx_rtc_set_from_host(unix_seconds);
    return snprintf(buf, cap,
                    "{\"accepted\":%s,\"now\":%lld,\"error\":%d}",
                    e == ESP_OK ? "true" : "false",
                    (long long)phx_rtc_now_unix(),
                    (int)e);
}

int phx_cmd_rtc_get(char *buf, size_t cap) {
    if (!buf || cap == 0) return -1;
    phx_rtc_status_t st = phx_rtc_status();
    return snprintf(buf, cap,
        "{\"valid\":%s,\"unix_seconds\":%lld,\"age_ms\":%u,"
        "\"set_by_host\":%s,\"set_by_sntp\":%s,\"set_by_hw\":%s,\"now_ms\":%u}",
        phx_rtc_is_valid() ? "true" : "false",
        (long long)st.unix_seconds,
        (unsigned)st.age_ms,
        st.set_by_host ? "true" : "false",
        st.set_by_sntp ? "true" : "false",
        st.set_by_hw_rtc ? "true" : "false",
        (unsigned)now_ms());
}
