#pragma once

/*
 * Phoenix display-side OTA receiver — clean-room implementation.
 *
 * The reader pushes a display firmware image over the reader↔display
 * UART using the framing emitted by phx_ota_backend_idf:
 *
 *     "DXIM"  (4-byte magic)
 *     uint32_t length (little-endian)
 *     payload bytes
 *     uint8_t  sha256[32]
 *
 * This module runs on the display ESP. It parses the stream, stages
 * bytes to the next OTA partition via esp_ota_*, verifies SHA-256,
 * and on success arms the partition. Reader then sends
 * {"op":"phx_firmware_reboot"} which triggers reboot into the new image.
 *
 * No proprietary update logic from any other firmware was carried over.
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_DISPLAY_OTA_MAGIC "DXIM"
#define PHX_DISPLAY_OTA_MAX_IMAGE_BYTES (512u * 1024u)

typedef enum {
    PHX_DISPLAY_OTA_IDLE = 0,
    PHX_DISPLAY_OTA_WAIT_LENGTH,
    PHX_DISPLAY_OTA_RECEIVING,
    PHX_DISPLAY_OTA_VERIFYING,
    PHX_DISPLAY_OTA_READY,
    PHX_DISPLAY_OTA_ERROR,
} phx_display_ota_state_t;

typedef struct {
    phx_display_ota_state_t state;
    uint32_t expected_bytes;
    uint32_t received_bytes;
    uint8_t  digest[32];
    esp_err_t last_error;
} phx_display_ota_status_t;

esp_err_t phx_display_ota_init(void);
esp_err_t phx_display_ota_reset(void);

/* Feed UART bytes into the receiver. Returns ESP_OK while progressing,
 * ESP_ERR_INVALID_STATE on framing error, or other esp_err_t from
 * partition writes. Callers should keep feeding until the state machine
 * reaches PHX_DISPLAY_OTA_READY or PHX_DISPLAY_OTA_ERROR. */
esp_err_t phx_display_ota_feed(const uint8_t *data, size_t len);

/* Once state == READY, arm the staged partition and trigger reboot. */
esp_err_t phx_display_ota_apply(void);

phx_display_ota_status_t phx_display_ota_status(void);
const char *phx_display_ota_state_str(phx_display_ota_state_t s);

#ifdef __cplusplus
}
#endif
