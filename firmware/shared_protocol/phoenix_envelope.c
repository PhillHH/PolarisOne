#include "phoenix_envelope.h"

#include "phoenix_error_compat.h"

#include <stdio.h>
#include <string.h>

static const char *find_key(const char *json, size_t len, const char *key) {
    size_t key_len = strlen(key);
    if (key_len + 4 > len) return NULL;
    for (size_t i = 0; i + key_len + 2 < len; ++i) {
        if (json[i] != '"') continue;
        if (memcmp(&json[i + 1], key, key_len) != 0) continue;
        if (json[i + 1 + key_len] != '"') continue;
        size_t j = i + 2 + key_len;
        while (j < len && (json[j] == ' ' || json[j] == '\t')) j++;
        if (j >= len || json[j] != ':') continue;
        j++;
        while (j < len && (json[j] == ' ' || json[j] == '\t')) j++;
        return &json[j];
    }
    return NULL;
}

static int copy_quoted_string(const char *start, size_t remaining, char *dst, size_t dst_cap) {
    if (remaining == 0 || start[0] != '"') return -1;
    size_t i = 1;
    size_t o = 0;
    while (i < remaining && o + 1 < dst_cap) {
        char c = start[i];
        if (c == '"') {
            dst[o] = 0;
            return (int)o;
        }
        if (c == '\\' && i + 1 < remaining) {
            char n = start[i + 1];
            char out = n;
            switch (n) {
                case 'n': out = '\n'; break;
                case 't': out = '\t'; break;
                case 'r': out = '\r'; break;
                case '"': out = '"';  break;
                case '\\': out = '\\'; break;
                case '/': out = '/';  break;
                default: out = n;     break;
            }
            dst[o++] = out;
            i += 2;
            continue;
        }
        dst[o++] = c;
        i++;
    }
    dst[o] = 0;
    return -1;
}

static int locate_object(const char *start, size_t remaining, size_t *len_out) {
    if (remaining == 0) return -1;
    if (start[0] != '{') return -1;
    int depth = 0;
    bool in_string = false;
    bool escape = false;
    for (size_t i = 0; i < remaining; ++i) {
        char c = start[i];
        if (in_string) {
            if (escape) { escape = false; continue; }
            if (c == '\\') { escape = true; continue; }
            if (c == '"') in_string = false;
            continue;
        }
        if (c == '"') { in_string = true; continue; }
        if (c == '{') depth++;
        else if (c == '}') {
            depth--;
            if (depth == 0) {
                *len_out = i + 1;
                return 0;
            }
        }
    }
    return -1;
}

static void escape_json_string(const char *src, char *dst, size_t dst_cap) {
    if (!dst || dst_cap == 0) return;
    if (!src) src = "";
    size_t o = 0;
    for (size_t i = 0; src[i] && o + 1 < dst_cap; ++i) {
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
            for (size_t k = 0; esc[k] && o + 1 < dst_cap; ++k) {
                dst[o++] = esc[k];
            }
        } else if (c >= 0x20) {
            dst[o++] = (char)c;
        }
    }
    dst[o] = 0;
}

phx_env_status_t phx_envelope_parse_request(const char *json, size_t len, phx_request_t *out) {
    if (!json || !out || len == 0) return PHX_ENV_ERR_NULL;
    memset(out, 0, sizeof(*out));

    const char *m = find_key(json, len, "method");
    if (!m) return PHX_ENV_ERR_NO_METHOD;
    size_t m_remaining = len - (size_t)(m - json);
    if (copy_quoted_string(m, m_remaining, out->method, sizeof(out->method)) < 0) {
        return PHX_ENV_ERR_TRUNCATED;
    }

    const char *r = find_key(json, len, "reqId");
    if (!r) return PHX_ENV_ERR_NO_REQ_ID;
    size_t r_remaining = len - (size_t)(r - json);
    if (copy_quoted_string(r, r_remaining, out->req_id, sizeof(out->req_id)) < 0) {
        return PHX_ENV_ERR_TRUNCATED;
    }

    const char *p = find_key(json, len, "params");
    if (p) {
        size_t p_remaining = len - (size_t)(p - json);
        size_t obj_len = 0;
        if (locate_object(p, p_remaining, &obj_len) == 0) {
            out->params_ptr = p;
            out->params_len = obj_len;
            out->has_params = true;
        }
    }

    return PHX_ENV_OK;
}

int phx_envelope_emit_response(char *buf, size_t cap,
                               const char *req_id,
                               const char *result_json,
                               const char *device_id,
                               const char *source) {
    if (!buf || cap == 0) return -1;
    char req[PHX_ENV_MAX_REQ_ID_LEN * 2];
    char dev[96];
    char src[64];
    escape_json_string(req_id, req, sizeof(req));
    escape_json_string(device_id, dev, sizeof(dev));
    escape_json_string(source, src, sizeof(src));
    return snprintf(buf, cap,
        "{\"reqId\":\"%s\",\"ok\":true,\"result\":%s,\"error\":null,"
        "\"meta\":{\"deviceId\":\"%s\",\"source\":\"%s\"}}",
        req,
        result_json ? result_json : "null",
        dev,
        src);
}

int phx_envelope_emit_error(char *buf, size_t cap,
                            const char *req_id,
                            const char *code,
                            const char *message,
                            const char *device_id,
                            const char *source) {
    if (!buf || cap == 0) return -1;
    char req[PHX_ENV_MAX_REQ_ID_LEN * 2];
    char err_code[96];
    char msg[256];
    char reason[96];
    char alias[96];
    char dev[96];
    char src[64];
    const phx_error_compat_t *compat = phx_error_compat_lookup(code);
    const char *stable_code = compat ? compat->phoenix_code : (code ? code : "IO_ERROR");
    escape_json_string(req_id, req, sizeof(req));
    escape_json_string(stable_code, err_code, sizeof(err_code));
    escape_json_string(message, msg, sizeof(msg));
    escape_json_string(device_id, dev, sizeof(dev));
    escape_json_string(source, src, sizeof(src));
    if (compat) {
        escape_json_string(compat->legacy_reason, reason, sizeof(reason));
        escape_json_string(compat->legacy_alias, alias, sizeof(alias));
        if (compat->legacy_code >= 0) {
            return snprintf(buf, cap,
                "{\"reqId\":\"%s\",\"ok\":false,\"result\":null,"
                "\"error\":{\"code\":\"%s\",\"message\":\"%s\","
                "\"compat\":{\"legacyCode\":%d,\"legacyAlias\":\"%s\","
                "\"legacyReason\":\"%s\"}},"
                "\"meta\":{\"deviceId\":\"%s\",\"source\":\"%s\"}}",
                req,
                err_code,
                msg,
                (int)compat->legacy_code,
                alias,
                reason,
                dev,
                src);
        }
        return snprintf(buf, cap,
            "{\"reqId\":\"%s\",\"ok\":false,\"result\":null,"
            "\"error\":{\"code\":\"%s\",\"message\":\"%s\","
            "\"compat\":{\"legacyAlias\":\"%s\",\"legacyReason\":\"%s\"}},"
            "\"meta\":{\"deviceId\":\"%s\",\"source\":\"%s\"}}",
            req,
            err_code,
            msg,
            alias,
            reason,
            dev,
            src);
    }
    return snprintf(buf, cap,
        "{\"reqId\":\"%s\",\"ok\":false,\"result\":null,"
        "\"error\":{\"code\":\"%s\",\"message\":\"%s\"},"
        "\"meta\":{\"deviceId\":\"%s\",\"source\":\"%s\"}}",
        req,
        err_code,
        msg,
        dev,
        src);
}

int phx_envelope_emit_event(char *buf, size_t cap,
                            const char *event_name,
                            const char *payload_json,
                            const char *device_id,
                            const char *source) {
    if (!buf || cap == 0) return -1;
    char event[96];
    char dev[96];
    char src[64];
    escape_json_string(event_name, event, sizeof(event));
    escape_json_string(device_id, dev, sizeof(dev));
    escape_json_string(source, src, sizeof(src));
    return snprintf(buf, cap,
        "{\"event\":\"%s\",\"payload\":%s,"
        "\"meta\":{\"deviceId\":\"%s\",\"source\":\"%s\"}}",
        event,
        payload_json ? payload_json : "null",
        dev,
        src);
}

int phx_envelope_emit_progress(char *buf, size_t cap,
                               const char *req_id,
                               float progress,
                               const char *unit) {
    if (!buf || cap == 0) return -1;
    char req[PHX_ENV_MAX_REQ_ID_LEN * 2];
    char unit_escaped[64];
    escape_json_string(req_id, req, sizeof(req));
    escape_json_string(unit ? unit : "fraction", unit_escaped, sizeof(unit_escaped));
    return snprintf(buf, cap,
        "{\"event\":\"phx_progress\",\"reqId\":\"%s\",\"progress\":%.4f,\"unit\":\"%s\"}",
        req,
        progress,
        unit_escaped);
}
