#pragma once

/*
 * Phoenix cartridge auto-mount.
 *
 * Polls the NFC frontend at a configurable interval. On detection of
 * an ISO14443-A tag, reads the cartridge metadata blob, validates the
 * V4 codec, and exposes a "mounted cartridge" state. Generates
 * cartridge.presence events on transitions.
 *
 * Decouples the envelope command handlers from the polling and gives
 * the measurement pipeline a deterministic way to fetch the active
 * cartridge metadata.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "phx_cartridge_metadata.h"
#include "phx_nfc.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_CART_MOUNT_BUFFER_BYTES 1024u

typedef enum {
    PHX_CART_MOUNT_STATE_EMPTY = 0,
    PHX_CART_MOUNT_STATE_DETECTING,
    PHX_CART_MOUNT_STATE_READING,
    PHX_CART_MOUNT_STATE_VALIDATING,
    PHX_CART_MOUNT_STATE_MOUNTED,
    PHX_CART_MOUNT_STATE_REJECTED,
    PHX_CART_MOUNT_STATE_ERROR,
} phx_cart_mount_state_t;

typedef struct {
    phx_cart_mount_state_t  state;
    phx_nfc_tag_t           tag;
    phx_cart_metadata_t     metadata;
    phx_cart_status_t       last_decode_status;
    bool                    metadata_present;
    bool                    cartridge_present;
    uint32_t                last_change_uptime_ms;
} phx_cart_mount_status_t;

typedef void (*phx_cart_mount_event_cb_t)(const phx_cart_mount_status_t *s, void *user);

esp_err_t phx_cart_mount_init(uint32_t poll_interval_ms);
esp_err_t phx_cart_mount_set_callback(phx_cart_mount_event_cb_t cb, void *user);

/* Drive one poll cycle. Call periodically from a task or the main loop. */
esp_err_t phx_cart_mount_tick(uint32_t now_ms);

phx_cart_mount_status_t phx_cart_mount_status(void);
const char             *phx_cart_mount_state_str(phx_cart_mount_state_t s);

/* Force eject (e.g. on user request or after error). */
esp_err_t phx_cart_mount_eject(void);

#ifdef __cplusplus
}
#endif
