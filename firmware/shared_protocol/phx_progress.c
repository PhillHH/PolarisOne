/*
 * Phoenix progress-streaming helper — clean-room.
 */

#include "phx_progress.h"

#include <stdio.h>
#include <string.h>

#include "phoenix_envelope.h"

typedef struct {
    bool     in_use;
    char     req_id[PHX_PROGRESS_REQ_ID_LEN];
    uint32_t last_emit_ms;
    float    last_fraction;
    bool     emitted_zero;
} phx_progress_slot_t;

static phx_progress_slot_t      s_slots[PHX_PROGRESS_MAX_STREAMS];
static uint32_t                 s_min_interval_ms = 200;
static phx_progress_emit_fn     s_emitter;
static void                    *s_emitter_user;

static phx_progress_slot_t *find_slot(const char *req_id) {
    if (!req_id) return NULL;
    for (int i = 0; i < PHX_PROGRESS_MAX_STREAMS; ++i) {
        if (s_slots[i].in_use && strcmp(s_slots[i].req_id, req_id) == 0) {
            return &s_slots[i];
        }
    }
    return NULL;
}

static phx_progress_slot_t *alloc_slot(const char *req_id) {
    for (int i = 0; i < PHX_PROGRESS_MAX_STREAMS; ++i) {
        if (!s_slots[i].in_use) {
            memset(&s_slots[i], 0, sizeof(s_slots[i]));
            s_slots[i].in_use = true;
            strncpy(s_slots[i].req_id, req_id, sizeof(s_slots[i].req_id) - 1);
            return &s_slots[i];
        }
    }
    return NULL;
}

esp_err_t phx_progress_set_emitter(phx_progress_emit_fn fn, void *user) {
    s_emitter = fn;
    s_emitter_user = user;
    return ESP_OK;
}

esp_err_t phx_progress_set_min_interval_ms(uint32_t ms) {
    s_min_interval_ms = ms;
    return ESP_OK;
}

esp_err_t phx_progress_begin(const char *req_id) {
    if (!req_id) return ESP_ERR_INVALID_ARG;
    if (find_slot(req_id)) return ESP_OK;
    return alloc_slot(req_id) ? ESP_OK : ESP_ERR_NO_MEM;
}

static void emit(phx_progress_slot_t *slot, float f) {
    if (!s_emitter) return;
    char buf[160];
    int n = phx_envelope_emit_progress(buf, sizeof(buf), slot->req_id, f, "fraction");
    if (n > 0) {
        /* Caller expects a newline-terminated line. */
        if (n < (int)sizeof(buf) - 1) {
            buf[n] = '\n';
            buf[n + 1] = 0;
        }
        s_emitter(buf, s_emitter_user);
    }
    slot->last_fraction = f;
}

esp_err_t phx_progress_update(const char *req_id, float fraction, uint32_t now_ms) {
    if (!req_id) return ESP_ERR_INVALID_ARG;
    if (fraction < 0.0f) fraction = 0.0f;
    if (fraction > 1.0f) fraction = 1.0f;

    phx_progress_slot_t *slot = find_slot(req_id);
    if (!slot) {
        slot = alloc_slot(req_id);
        if (!slot) return ESP_ERR_NO_MEM;
    }

    bool force = false;
    if (!slot->emitted_zero && fraction >= 0.0f) {
        slot->emitted_zero = true;
        force = true;
    }
    if (fraction >= 1.0f) force = true;

    uint32_t since = now_ms - slot->last_emit_ms;
    if (!force && since < s_min_interval_ms) return ESP_OK;

    slot->last_emit_ms = now_ms;
    emit(slot, fraction);
    return ESP_OK;
}

esp_err_t phx_progress_finish(const char *req_id, uint32_t now_ms) {
    if (!req_id) return ESP_ERR_INVALID_ARG;
    phx_progress_slot_t *slot = find_slot(req_id);
    if (!slot) return ESP_ERR_NOT_FOUND;
    slot->last_emit_ms = now_ms;
    emit(slot, 1.0f);
    slot->in_use = false;
    return ESP_OK;
}

esp_err_t phx_progress_cancel(const char *req_id) {
    if (!req_id) return ESP_ERR_INVALID_ARG;
    phx_progress_slot_t *slot = find_slot(req_id);
    if (!slot) return ESP_ERR_NOT_FOUND;
    slot->in_use = false;
    return ESP_OK;
}

uint8_t phx_progress_active_count(void) {
    uint8_t n = 0;
    for (int i = 0; i < PHX_PROGRESS_MAX_STREAMS; ++i) {
        if (s_slots[i].in_use) n++;
    }
    return n;
}
