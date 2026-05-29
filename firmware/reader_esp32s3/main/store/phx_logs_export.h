#pragma once

/*
 * Phoenix logs export — clean-room.
 *
 * Streams the audit log to a host-supplied emitter callback in JSON
 * lines format. Used by the `phx_logs_download` envelope command. The
 * emitter is invoked one line at a time so the caller can write to
 * UART/stdio/cloud without buffering the full log.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "phx_audit_log.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*phx_logs_line_fn)(const char *line, void *user);

typedef enum {
    PHX_LOGS_FILTER_ALL = 0,
    PHX_LOGS_FILTER_SINCE_SEQ,
    PHX_LOGS_FILTER_SEVERITY_MIN,
} phx_logs_filter_kind_t;

typedef struct {
    phx_logs_filter_kind_t kind;
    uint32_t               since_seq;
    phx_audit_severity_t   min_severity;
    uint32_t               max_records;
} phx_logs_filter_t;

/* Stream filtered audit events as JSON lines to the emitter.
 * Returns the number of records emitted (negative on error). */
int phx_logs_export(const phx_logs_filter_t *filter,
                    phx_logs_line_fn emit, void *user);

/* Convenience: produce a single summary line with head/count/last_seq. */
int phx_logs_export_summary(phx_logs_line_fn emit, void *user);

#ifdef __cplusplus
}
#endif
