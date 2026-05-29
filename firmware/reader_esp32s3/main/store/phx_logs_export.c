/*
 * Phoenix logs export — clean-room.
 */

#include "phx_logs_export.h"

#include <stdio.h>
#include <string.h>

static void escape_into(const char *src, char *dst, size_t cap) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = 0; return; }
    size_t o = 0;
    for (size_t i = 0; src[i] && o + 2 < cap; ++i) {
        unsigned char c = (unsigned char)src[i];
        const char *esc = NULL;
        switch (c) {
            case '"':  esc = "\\\""; break;
            case '\\': esc = "\\\\"; break;
            case '\n': esc = "\\n";  break;
            case '\r': esc = "\\r";  break;
            case '\t': esc = "\\t";  break;
            default: break;
        }
        if (esc) {
            for (int k = 0; esc[k] && o + 2 < cap; ++k) dst[o++] = esc[k];
        } else if (c >= 0x20) {
            dst[o++] = (char)c;
        }
    }
    dst[o] = 0;
}

static void format_event_json(const phx_audit_event_t *ev, char *line, size_t cap) {
    char detail[PHX_AUDIT_DETAIL_LEN * 2 + 2];
    escape_into(ev->detail, detail, sizeof(detail));
    snprintf(line, cap,
             "{\"seq\":%u,\"ts_unix\":%lld,\"uptime_ms\":%u,"
             "\"kind\":\"%s\",\"severity\":\"%s\",\"code\":%u,\"detail\":\"%s\"}\n",
             (unsigned)ev->seq,
             (long long)ev->ts_unix,
             (unsigned)ev->uptime_ms,
             phx_audit_kind_str(ev->kind),
             phx_audit_severity_str(ev->severity),
             (unsigned)ev->code,
             detail);
}

int phx_logs_export(const phx_logs_filter_t *filter,
                    phx_logs_line_fn emit, void *user) {
    if (!emit) return -1;
    uint32_t head = phx_audit_head_seq();
    uint32_t count = phx_audit_count();
    if (count == 0 || head == 0) return 0;

    uint32_t oldest = head - count;
    uint32_t start = oldest;
    if (filter && filter->kind == PHX_LOGS_FILTER_SINCE_SEQ) {
        if (filter->since_seq > start) start = filter->since_seq;
    }

    uint32_t max = (filter && filter->max_records > 0)
                   ? filter->max_records : count;
    uint32_t emitted = 0;

    char line[PHX_AUDIT_DETAIL_LEN * 4 + 96];
    for (uint32_t seq = start; seq < head && emitted < max; ++seq) {
        phx_audit_event_t ev;
        if (phx_audit_read(seq, &ev) != ESP_OK) continue;
        if (filter && filter->kind == PHX_LOGS_FILTER_SEVERITY_MIN) {
            if ((int)ev.severity < (int)filter->min_severity) continue;
        }
        format_event_json(&ev, line, sizeof(line));
        emit(line, user);
        emitted++;
    }
    return (int)emitted;
}

int phx_logs_export_summary(phx_logs_line_fn emit, void *user) {
    if (!emit) return -1;
    char line[160];
    uint32_t head = phx_audit_head_seq();
    uint32_t count = phx_audit_count();
    uint32_t oldest = (head >= count) ? (head - count) : 0;
    snprintf(line, sizeof(line),
             "{\"summary\":true,\"head\":%u,\"count\":%u,\"oldest\":%u}\n",
             (unsigned)head, (unsigned)count, (unsigned)oldest);
    emit(line, user);
    return 1;
}
