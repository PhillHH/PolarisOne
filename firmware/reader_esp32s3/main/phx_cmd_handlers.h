#pragma once

/*
 * Phoenix command handlers — clean-room.
 *
 * Self-contained JSON-result builders that the envelope dispatch in
 * reader_main.c calls for each high-level method. Keeping the handlers
 * out of reader_main.c lets the dispatch stay short and lets unit
 * tests target the handlers directly.
 *
 * Convention: each handler writes a result JSON object (no envelope
 * wrapper) into the supplied buffer and returns the byte count, or a
 * negative value on error.
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Returns >0 on success (bytes written, excluding NUL),
 * 0 if not implemented for the platform,
 * -1 on argument error,
 * -2 on internal failure. */
int phx_cmd_factory_test_start(char *buf, size_t cap);
int phx_cmd_factory_test_status(char *buf, size_t cap);
int phx_cmd_factory_test_abort(char *buf, size_t cap);

int phx_cmd_secure_wipe(const char *token, char *buf, size_t cap);

int phx_cmd_assay_list(char *buf, size_t cap);
int phx_cmd_assay_get(const char *code, char *buf, size_t cap);

int phx_cmd_cartridge_status(char *buf, size_t cap);

int phx_cmd_logs_export(uint32_t since_seq, uint32_t max_records,
                        void (*line_emitter)(const char *line, void *u),
                        void *user);

int phx_cmd_rtc_set(int64_t unix_seconds, char *buf, size_t cap);
int phx_cmd_rtc_get(char *buf, size_t cap);

#ifdef __cplusplus
}
#endif
