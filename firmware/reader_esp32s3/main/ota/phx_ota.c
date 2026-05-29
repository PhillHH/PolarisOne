/*
 * Phoenix OTA update engine — clean-room implementation.
 *
 * See phx_ota.h for the public contract.
 *
 * Implements the state diagram from docs/OTA_FLOW_SPEC.md:
 *
 *   Idle -> Checking -> Available -> Downloading -> Uploading ->
 *     Verifying -> ReadyToApply -> Installing -> RebootWait -> Success
 *
 * Any of those states can transition to Errored. RebootWait expires
 * to Errored after PHX_OTA_REBOOT_TIMEOUT_MS without
 * phx_ota_confirm_reboot_success.
 */

#include "phx_ota.h"

#include <stdlib.h>
#include <string.h>

struct phx_ota {
    phx_ota_backend_t       backend;
    phx_ota_state_t         state;
    phx_ota_status_value_t  status;
    phx_ota_err_t           last_error;
    char                    current_version[PHX_OTA_VERSION_LEN];
    char                    product[PHX_OTA_PRODUCT_LEN];
    uint32_t                hardware_revision;
    phx_ota_manifest_t      pending;
    bool                    has_pending;
    phx_ota_manifest_t      preverified_manifest;
    bool                    manifest_preverified;
    char                    req_id[PHX_OTA_REQ_ID_LEN];
    uint32_t                total_bytes;
    uint32_t                bytes_written;
    uint32_t                reboot_started_ms;
    bool                    reboot_timer_started;
    phx_ota_journal_entry_t journal[PHX_OTA_JOURNAL_DEPTH];
    uint16_t                journal_count;
};

static void journal_append(phx_ota_t *o, phx_ota_component_t c,
                           uint32_t offset, uint32_t bytes,
                           phx_ota_err_t err, uint32_t ts_ms) {
    if (!o) return;
    if (o->journal_count < PHX_OTA_JOURNAL_DEPTH) {
        phx_ota_journal_entry_t *e = &o->journal[o->journal_count++];
        memset(e, 0, sizeof(*e));
        strncpy(e->req_id, o->req_id, sizeof(e->req_id) - 1);
        e->component = c;
        e->offset = offset;
        e->bytes_written = bytes;
        e->last_error = err;
        e->ts_ms = ts_ms;
        return;
    }
    /* Ring-overwrite oldest when journal is full. */
    memmove(&o->journal[0], &o->journal[1],
            sizeof(o->journal[0]) * (PHX_OTA_JOURNAL_DEPTH - 1));
    phx_ota_journal_entry_t *e = &o->journal[PHX_OTA_JOURNAL_DEPTH - 1];
    memset(e, 0, sizeof(*e));
    strncpy(e->req_id, o->req_id, sizeof(e->req_id) - 1);
    e->component = c;
    e->offset = offset;
    e->bytes_written = bytes;
    e->last_error = err;
    e->ts_ms = ts_ms;
}

static phx_ota_err_t go_error(phx_ota_t *o, phx_ota_err_t e) {
    o->state = PHX_OTA_ERRORED;
    o->status = PHX_OTA_STATUS_FAIL;
    o->last_error = e;
    journal_append(o, PHX_OTA_COMP_COUNT, 0, 0, e, 0);
    return e;
}

static int cmp_version(const char *a, const char *b) {
    /* Semantic compare of dotted numeric versions like "1.8.91".
     * Returns <0 if a<b, 0 if equal, >0 if a>b. Treats missing as 0
     * and ignores non-numeric suffixes inside a component. */
    while (*a || *b) {
        long va = 0, vb = 0;
        while (*a >= '0' && *a <= '9') { va = va * 10 + (*a - '0'); a++; }
        while (*b >= '0' && *b <= '9') { vb = vb * 10 + (*b - '0'); b++; }
        if (va < vb) return -1;
        if (va > vb) return 1;
        while (*a && *a != '.') a++;
        while (*b && *b != '.') b++;
        if (*a == '.') a++;
        if (*b == '.') b++;
    }
    return 0;
}

static uint32_t compute_total_bytes(const phx_ota_manifest_t *m) {
    uint32_t total = 0;
    for (int i = 0; i < PHX_OTA_COMP_COUNT; ++i) {
        if (m->images[i].present) total += m->images[i].image_size;
    }
    return total;
}

static bool image_meta_same(const phx_ota_image_meta_t *a,
                            const phx_ota_image_meta_t *b) {
    return a->component == b->component &&
           a->flash_offset == b->flash_offset &&
           a->image_size == b->image_size &&
           memcmp(a->sha256, b->sha256, sizeof(a->sha256)) == 0 &&
           a->secure_version == b->secure_version &&
           a->compression == b->compression &&
           a->rollback_policy == b->rollback_policy &&
           a->present == b->present;
}

static bool manifest_same(const phx_ota_manifest_t *a,
                          const phx_ota_manifest_t *b) {
    if (!a || !b) return false;
    if (a->format_version != b->format_version ||
        strncmp(a->product, b->product, PHX_OTA_PRODUCT_LEN) != 0 ||
        a->hardware_mask != b->hardware_mask ||
        strncmp(a->version, b->version, PHX_OTA_VERSION_LEN) != 0 ||
        strncmp(a->min_version, b->min_version, PHX_OTA_VERSION_LEN) != 0 ||
        a->created_at_unix != b->created_at_unix) {
        return false;
    }
    for (int i = 0; i < PHX_OTA_COMP_COUNT; ++i) {
        if (!image_meta_same(&a->images[i], &b->images[i])) {
            return false;
        }
    }
    return true;
}

phx_ota_t *phx_ota_create(const phx_ota_backend_t *backend,
                          const char *current_version,
                          const char *product_id,
                          uint32_t hardware_revision) {
    if (!backend) return NULL;
    phx_ota_t *o = (phx_ota_t *)calloc(1, sizeof(*o));
    if (!o) return NULL;
    o->backend = *backend;
    o->state = PHX_OTA_IDLE;
    o->status = PHX_OTA_STATUS_SUCCESS;
    o->hardware_revision = hardware_revision;
    if (current_version) {
        strncpy(o->current_version, current_version, sizeof(o->current_version) - 1);
    }
    if (product_id) {
        strncpy(o->product, product_id, sizeof(o->product) - 1);
    }
    return o;
}

void phx_ota_destroy(phx_ota_t *o) { free(o); }

phx_ota_state_t        phx_ota_state(const phx_ota_t *o)        { return o ? o->state : PHX_OTA_ERRORED; }
phx_ota_status_value_t phx_ota_status(const phx_ota_t *o)       { return o ? o->status : PHX_OTA_STATUS_FAIL; }
phx_ota_err_t          phx_ota_last_error(const phx_ota_t *o)   { return o ? o->last_error : PHX_OTA_ERR_NULL; }

float phx_ota_progress_fraction(const phx_ota_t *o) {
    if (!o || o->total_bytes == 0) return 0.0f;
    float f = (float)o->bytes_written / (float)o->total_bytes;
    if (f < 0.0f) f = 0.0f;
    if (f > 1.0f) f = 1.0f;
    return f;
}

const phx_ota_journal_entry_t *phx_ota_journal(const phx_ota_t *o, uint16_t *count_out) {
    if (!o) { if (count_out) *count_out = 0; return NULL; }
    if (count_out) *count_out = o->journal_count;
    return o->journal;
}

/* ---------- Pre-upload lifecycle ---------- */

phx_ota_err_t phx_ota_check_started(phx_ota_t *o) {
    if (!o) return PHX_OTA_ERR_NULL;
    if (o->state != PHX_OTA_IDLE && o->state != PHX_OTA_ERRORED) {
        return PHX_OTA_ERR_INVALID_STATE;
    }
    o->state = PHX_OTA_CHECKING;
    o->status = PHX_OTA_STATUS_PROGRESS;
    return PHX_OTA_OK;
}

phx_ota_err_t phx_ota_mark_available(phx_ota_t *o, const phx_ota_manifest_t *m) {
    if (!o || !m) return PHX_OTA_ERR_NULL;
    if (o->state != PHX_OTA_CHECKING) return PHX_OTA_ERR_INVALID_STATE;

    if (strncmp(m->product, o->product, sizeof(m->product)) != 0) {
        return go_error(o, PHX_OTA_ERR_WRONG_PRODUCT);
    }
    if (o->hardware_revision != 0) {
        if (o->hardware_revision >= 32 ||
            (m->hardware_mask & (1u << o->hardware_revision)) == 0) {
            return go_error(o, PHX_OTA_ERR_WRONG_HARDWARE);
        }
    }
    if (cmp_version(m->version, o->current_version) <= 0) {
        return go_error(o, PHX_OTA_ERR_DOWNGRADE_REFUSED);
    }
    if (m->min_version[0] != 0 &&
        cmp_version(o->current_version, m->min_version) < 0) {
        return go_error(o, PHX_OTA_ERR_DOWNGRADE_REFUSED);
    }

    o->pending = *m;
    o->has_pending = true;
    o->state = PHX_OTA_AVAILABLE;
    o->status = PHX_OTA_STATUS_PROGRESS;
    return PHX_OTA_OK;
}

phx_ota_err_t phx_ota_mark_no_update(phx_ota_t *o) {
    if (!o) return PHX_OTA_ERR_NULL;
    if (o->state != PHX_OTA_CHECKING) return PHX_OTA_ERR_INVALID_STATE;
    o->state = PHX_OTA_IDLE;
    o->status = PHX_OTA_STATUS_SUCCESS;
    return PHX_OTA_OK;
}

/* ---------- Upload + verify ---------- */

phx_ota_err_t phx_ota_verify_manifest_signature(phx_ota_t *o,
                                                const phx_ota_manifest_t *m,
                                                const uint8_t *signature,
                                                uint32_t signature_len) {
    if (!o || !m) return PHX_OTA_ERR_NULL;
    if (!o->backend.verify_manifest_signature) return PHX_OTA_ERR_NO_BACKEND;
    phx_ota_err_t e = o->backend.verify_manifest_signature(
        m, signature, signature_len, o->backend.user);
    if (e != PHX_OTA_OK) {
        o->manifest_preverified = false;
        return e;
    }
    o->preverified_manifest = *m;
    o->manifest_preverified = true;
    return PHX_OTA_OK;
}

phx_ota_err_t phx_ota_begin_upload(phx_ota_t *o, const char *req_id,
                                   const phx_ota_manifest_t *m) {
    if (!o || !req_id || !m) return PHX_OTA_ERR_NULL;
    if (o->state != PHX_OTA_AVAILABLE && o->state != PHX_OTA_DOWNLOADING) {
        return PHX_OTA_ERR_INVALID_STATE;
    }

    if (o->backend.verify_manifest_signature &&
        (!o->manifest_preverified ||
         !manifest_same(&o->preverified_manifest, m))) {
        phx_ota_err_t e = o->backend.verify_manifest_signature(
            m, NULL, 0, o->backend.user);
        if (e != PHX_OTA_OK) return go_error(o, PHX_OTA_ERR_SIGNATURE_INVALID);
    }

    /* Safety: refuse upload if backend reports low/empty battery. */
    if (o->backend.read_power_state) {
        uint8_t bat = 0;
        bool charging = false;
        phx_ota_err_t e = o->backend.read_power_state(&bat, &charging, o->backend.user);
        if (e != PHX_OTA_OK) return go_error(o, e);
        if (bat < 30 && !charging) return go_error(o, PHX_OTA_ERR_BATTERY_LOW);
    }

    strncpy(o->req_id, req_id, sizeof(o->req_id) - 1);
    o->pending = *m;
    o->has_pending = true;
    o->total_bytes = compute_total_bytes(m);
    o->bytes_written = 0;
    o->state = PHX_OTA_UPLOADING;
    o->status = PHX_OTA_STATUS_PROGRESS;

    if (o->backend.begin_component) {
        for (int i = 0; i < PHX_OTA_COMP_COUNT; ++i) {
            if (!m->images[i].present) continue;
            phx_ota_err_t e = o->backend.begin_component(
                m->images[i].component, m->images[i].image_size, o->backend.user);
            if (e != PHX_OTA_OK) return go_error(o, e);
        }
    }
    return PHX_OTA_OK;
}

phx_ota_err_t phx_ota_feed_chunk(phx_ota_t *o, phx_ota_component_t c,
                                 uint32_t offset, const uint8_t *data, uint32_t len) {
    if (!o || !data) return PHX_OTA_ERR_NULL;
    if (o->state != PHX_OTA_UPLOADING) return PHX_OTA_ERR_INVALID_STATE;
    if (c >= PHX_OTA_COMP_COUNT) return PHX_OTA_ERR_UNKNOWN_COMPONENT;
    if (!o->pending.images[c].present) return PHX_OTA_ERR_UNKNOWN_COMPONENT;
    uint32_t image_size = o->pending.images[c].image_size;
    if (offset > image_size) {
        return go_error(o, PHX_OTA_ERR_BAD_OFFSET);
    }
    if (len > image_size - offset) {
        return go_error(o, PHX_OTA_ERR_TOO_LARGE);
    }
    if (o->backend.write_chunk) {
        phx_ota_err_t e = o->backend.write_chunk(c, offset, data, len, o->backend.user);
        if (e != PHX_OTA_OK) return go_error(o, e);
    }
    o->bytes_written += len;
    journal_append(o, c, offset, len, PHX_OTA_OK, 0);
    return PHX_OTA_OK;
}

phx_ota_err_t phx_ota_finish_upload(phx_ota_t *o,
                                    const uint8_t *signature,
                                    uint32_t signature_len) {
    if (!o) return PHX_OTA_ERR_NULL;
    if (o->state != PHX_OTA_UPLOADING) return PHX_OTA_ERR_INVALID_STATE;

    o->state = PHX_OTA_VERIFYING;
    o->status = PHX_OTA_STATUS_PROGRESS;

    if (o->backend.verify_manifest_signature) {
        bool already_verified = o->manifest_preverified &&
            manifest_same(&o->preverified_manifest, &o->pending);
        if (!already_verified || (signature && signature_len > 0)) {
            phx_ota_err_t e = o->backend.verify_manifest_signature(
                &o->pending, signature, signature_len, o->backend.user);
            if (e != PHX_OTA_OK) return go_error(o, PHX_OTA_ERR_SIGNATURE_INVALID);
        }
    }
    if (o->backend.end_component) {
        for (int i = 0; i < PHX_OTA_COMP_COUNT; ++i) {
            if (!o->pending.images[i].present) continue;
            phx_ota_err_t e = o->backend.end_component(
                o->pending.images[i].component,
                o->pending.images[i].sha256, o->backend.user);
            if (e != PHX_OTA_OK) return go_error(o, e);
        }
    }

    o->state = PHX_OTA_READY_TO_APPLY;
    o->status = PHX_OTA_STATUS_PROGRESS;
    return PHX_OTA_OK;
}

/* ---------- Apply / install ---------- */

phx_ota_err_t phx_ota_apply(phx_ota_t *o, phx_ota_apply_mode_t mode) {
    if (!o) return PHX_OTA_ERR_NULL;
    if (o->state != PHX_OTA_READY_TO_APPLY) return PHX_OTA_ERR_INVALID_STATE;

    if (mode == PHX_OTA_APPLY_DELAYED) {
        o->state = PHX_OTA_DELAYED;
        o->status = PHX_OTA_STATUS_DELAYED;
        return PHX_OTA_OK;
    }

    o->state = PHX_OTA_INSTALLING;
    o->status = PHX_OTA_STATUS_PROGRESS;

    /* Reader-display strategy from OTA_FLOW_SPEC §"Reader And Display Strategy":
     * push display image first, ask it to reboot, then reboot reader. */
    if (o->pending.images[PHX_OTA_COMP_DISPLAY].present &&
        o->backend.send_display_image) {
        /* Backend already received the bytes during write_chunk; here we
         * only signal the display ESP to validate + activate. Backend
         * decides how to bridge that. send_display_image is invoked with
         * NULL data to mean "finalize", non-NULL to mean "stream more".
         * Phoenix passes NULL/0 — backend is expected to know what it
         * staged during write_chunk. */
        phx_ota_err_t e = o->backend.send_display_image(NULL, 0, o->backend.user);
        if (e != PHX_OTA_OK) {
            /* Display update failure must not brick reader per the spec. */
            journal_append(o, PHX_OTA_COMP_DISPLAY, 0, 0, e, 0);
            return go_error(o, PHX_OTA_ERR_DISPLAY_FAILED);
        }
        if (o->backend.request_display_reboot) {
            phx_ota_err_t r = o->backend.request_display_reboot(o->backend.user);
            if (r != PHX_OTA_OK) {
                journal_append(o, PHX_OTA_COMP_DISPLAY, 0, 0, r, 0);
                return go_error(o, PHX_OTA_ERR_DISPLAY_FAILED);
            }
        }
    }

    o->state = PHX_OTA_REBOOT_WAIT;
    o->status = PHX_OTA_STATUS_PROGRESS;
    o->reboot_started_ms = 0;
    o->reboot_timer_started = false;

    if (o->backend.self_reboot) {
        /* Returns OK on schedule; reboot itself is async. */
        phx_ota_err_t e = o->backend.self_reboot(o->backend.user);
        if (e != PHX_OTA_OK) return go_error(o, e);
    }
    return PHX_OTA_OK;
}

phx_ota_err_t phx_ota_trigger_delayed(phx_ota_t *o) {
    if (!o) return PHX_OTA_ERR_NULL;
    if (o->state != PHX_OTA_DELAYED) return PHX_OTA_ERR_INVALID_STATE;
    o->state = PHX_OTA_READY_TO_APPLY;
    return phx_ota_apply(o, PHX_OTA_APPLY_NOW);
}

phx_ota_err_t phx_ota_confirm_reboot_success(phx_ota_t *o, const char *new_version) {
    if (!o) return PHX_OTA_ERR_NULL;
    if (o->state != PHX_OTA_REBOOT_WAIT) return PHX_OTA_ERR_INVALID_STATE;
    if (new_version && cmp_version(new_version, o->current_version) < 0) {
        return go_error(o, PHX_OTA_ERR_DOWNGRADE_REFUSED);
    }
    if (new_version) {
        memset(o->current_version, 0, sizeof(o->current_version));
        strncpy(o->current_version, new_version, sizeof(o->current_version) - 1);
    }
    o->state = PHX_OTA_SUCCESS;
    o->status = PHX_OTA_STATUS_SUCCESS;
    return PHX_OTA_OK;
}

phx_ota_err_t phx_ota_tick(phx_ota_t *o, uint32_t now_ms) {
    if (!o) return PHX_OTA_ERR_NULL;
    if (o->state == PHX_OTA_REBOOT_WAIT) {
        if (!o->reboot_timer_started) {
            o->reboot_started_ms = now_ms;
            o->reboot_timer_started = true;
        }
        if (now_ms - o->reboot_started_ms >= PHX_OTA_REBOOT_TIMEOUT_MS) {
            return go_error(o, PHX_OTA_ERR_TIMEOUT);
        }
    }
    return PHX_OTA_OK;
}

phx_ota_err_t phx_ota_abort(phx_ota_t *o, phx_ota_err_t reason) {
    if (!o) return PHX_OTA_ERR_NULL;
    return go_error(o, reason == PHX_OTA_OK ? PHX_OTA_ERR_INVALID_STATE : reason);
}

/* ---------- Diagnostics ---------- */

const char *phx_ota_state_str(phx_ota_state_t s) {
    switch (s) {
        case PHX_OTA_IDLE:           return "idle";
        case PHX_OTA_CHECKING:       return "checking";
        case PHX_OTA_AVAILABLE:      return "available";
        case PHX_OTA_DOWNLOADING:    return "downloading";
        case PHX_OTA_UPLOADING:      return "uploading";
        case PHX_OTA_VERIFYING:      return "verifying";
        case PHX_OTA_READY_TO_APPLY: return "ready_to_apply";
        case PHX_OTA_DELAYED:        return "delayed";
        case PHX_OTA_INSTALLING:     return "installing";
        case PHX_OTA_REBOOT_WAIT:    return "reboot_wait";
        case PHX_OTA_SUCCESS:        return "success";
        case PHX_OTA_ERRORED:        return "error";
        default:                     return "unknown";
    }
}

const char *phx_ota_status_str(phx_ota_status_value_t s) {
    switch (s) {
        case PHX_OTA_STATUS_SUCCESS:  return "SUCCESS";
        case PHX_OTA_STATUS_PROGRESS: return "PROGRESS";
        case PHX_OTA_STATUS_DELAYED:  return "DELAYED";
        case PHX_OTA_STATUS_FAIL:     return "FAIL";
        default:                      return "UNKNOWN";
    }
}

const char *phx_ota_err_str(phx_ota_err_t e) {
    switch (e) {
        case PHX_OTA_OK:                       return "OK";
        case PHX_OTA_ERR_INVALID_STATE:        return "INVALID_STATE";
        case PHX_OTA_ERR_NULL:                 return "NULL_INPUT";
        case PHX_OTA_ERR_WRONG_PRODUCT:        return "WRONG_PRODUCT";
        case PHX_OTA_ERR_WRONG_HARDWARE:       return "WRONG_HARDWARE";
        case PHX_OTA_ERR_DOWNGRADE_REFUSED:    return "DOWNGRADE_REFUSED";
        case PHX_OTA_ERR_SIGNATURE_INVALID:    return "SIGNATURE_INVALID";
        case PHX_OTA_ERR_SHA256_MISMATCH:      return "SHA256_MISMATCH";
        case PHX_OTA_ERR_BATTERY_LOW:          return "BATTERY_LOW";
        case PHX_OTA_ERR_NO_BACKEND:           return "NO_BACKEND";
        case PHX_OTA_ERR_WRITE_FAILED:         return "WRITE_FAILED";
        case PHX_OTA_ERR_DISPLAY_FAILED:       return "DISPLAY_FAILED";
        case PHX_OTA_ERR_TIMEOUT:              return "TIMEOUT";
        case PHX_OTA_ERR_BAD_OFFSET:           return "BAD_OFFSET";
        case PHX_OTA_ERR_TOO_LARGE:            return "TOO_LARGE";
        case PHX_OTA_ERR_UNKNOWN_COMPONENT:    return "UNKNOWN_COMPONENT";
        default:                               return "UNKNOWN";
    }
}

const char *phx_ota_component_str(phx_ota_component_t c) {
    switch (c) {
        case PHX_OTA_COMP_READER:          return "reader";
        case PHX_OTA_COMP_DISPLAY:         return "display";
        case PHX_OTA_COMP_BOOTLOADER:      return "bootloader";
        case PHX_OTA_COMP_PARTITION_TABLE: return "partition_table";
        default:                           return "unknown";
    }
}
