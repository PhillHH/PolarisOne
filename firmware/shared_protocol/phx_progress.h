#pragma once

/*
 * Phoenix progress-streaming helper.
 *
 * Emits `phx_progress` envelope events at a throttled rate so that
 * long-running operations (CALIBRATE, MEASURE, OTA upload) can report
 * to the host without flooding the UART. The helper:
 *
 *   - tracks one stream per reqId;
 *   - throttles to at most one event per min_interval_ms;
 *   - always emits at 0.0, 1.0, and on explicit finalize, even if
 *     the throttle window hasn't expired;
 *   - keeps zero state on the heap — uses a fixed slot pool.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_PROGRESS_MAX_STREAMS 4
#define PHX_PROGRESS_REQ_ID_LEN  32

typedef void (*phx_progress_emit_fn)(const char *json_line, void *user);

esp_err_t phx_progress_set_emitter(phx_progress_emit_fn fn, void *user);
esp_err_t phx_progress_set_min_interval_ms(uint32_t ms);

/* Start a stream for req_id. Idempotent if the slot already exists. */
esp_err_t phx_progress_begin(const char *req_id);

/* Push a progress fraction in [0, 1]. The helper enforces the
 * throttle and emits an envelope line via the configured emitter. */
esp_err_t phx_progress_update(const char *req_id, float fraction, uint32_t now_ms);

/* Finalize: always emits a 1.0 progress and releases the slot. */
esp_err_t phx_progress_finish(const char *req_id, uint32_t now_ms);

/* Cancel: releases slot without emitting. */
esp_err_t phx_progress_cancel(const char *req_id);

uint8_t phx_progress_active_count(void);

#ifdef __cplusplus
}
#endif
