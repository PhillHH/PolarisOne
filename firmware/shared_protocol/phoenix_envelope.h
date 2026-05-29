#pragma once

/*
 * Phoenix envelope helpers — clean-room implementation.
 *
 * The host USB protocol uses one JSON object per line:
 *
 *   Request:  {"reqId":"...", "method":"...", "params": {...}}
 *   Response: {"reqId":"...", "ok":true,  "result": {...}, "error":null,
 *              "meta": {"deviceId":"...", "source":"reader"}}
 *   Error:    {"reqId":"...", "ok":false, "result":null,
 *              "error": {"code":"...", "message":"..."}}
 *   Event:    {"event":"...", "payload":{...},
 *              "meta": {"deviceId":"...", "source":"reader"}}
 *   Progress: {"event":"phx_progress", "reqId":"...", "progress":0.42,
 *              "unit":"fraction"}
 *
 * The parser is intentionally minimal — it locates top-level string
 * fields and the params sub-object by brace counting. A full JSON
 * parser would pull in cJSON which we want to keep optional.
 *
 * Match docs/PROTOCOL_CONTRACT.md.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_ENV_MAX_REQ_ID_LEN  64
#define PHX_ENV_MAX_METHOD_LEN  64
#define PHX_ENV_MAX_CODE_LEN    32

typedef struct {
    char method[PHX_ENV_MAX_METHOD_LEN];
    char req_id[PHX_ENV_MAX_REQ_ID_LEN];
    const char *params_ptr;
    size_t params_len;
    bool has_params;
} phx_request_t;

typedef enum {
    PHX_ENV_OK = 0,
    PHX_ENV_ERR_NULL = 1,
    PHX_ENV_ERR_NO_METHOD = 2,
    PHX_ENV_ERR_NO_REQ_ID = 3,
    PHX_ENV_ERR_TRUNCATED = 4,
    PHX_ENV_ERR_BUFFER_TOO_SMALL = 5,
} phx_env_status_t;

phx_env_status_t phx_envelope_parse_request(
    const char *json, size_t len, phx_request_t *out);

int phx_envelope_emit_response(
    char *buf, size_t cap,
    const char *req_id,
    const char *result_json,
    const char *device_id,
    const char *source);

int phx_envelope_emit_error(
    char *buf, size_t cap,
    const char *req_id,
    const char *code,
    const char *message,
    const char *device_id,
    const char *source);

int phx_envelope_emit_event(
    char *buf, size_t cap,
    const char *event_name,
    const char *payload_json,
    const char *device_id,
    const char *source);

int phx_envelope_emit_progress(
    char *buf, size_t cap,
    const char *req_id,
    float progress,
    const char *unit);

#ifdef __cplusplus
}
#endif
