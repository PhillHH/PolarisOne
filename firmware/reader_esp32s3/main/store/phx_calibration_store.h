#pragma once

/*
 * Phoenix calibration store — persists phx_calibration_t to NVS so
 * the reader keeps its factory + field calibration across reboots and
 * OTA updates.
 *
 * The on-flash format is a versioned blob:
 *
 *   uint16_t format_version    (PHX_CAL_STORE_VERSION)
 *   uint8_t  valid_flag
 *   uint8_t  reserved
 *   float    x_bias
 *   float    y_bias
 *   float    scale_factor
 *   float    color_matrix[9]
 *   uint32_t crc32                (CRC32 over all preceding bytes)
 *
 * Total: 56 bytes. Stored at NVS namespace "phoenix", key "calibration".
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "phoenix_model.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_CAL_STORE_VERSION   0x0001u
#define PHX_CAL_STORE_NAMESPACE "phoenix"
#define PHX_CAL_STORE_KEY       "calibration"
#define PHX_CAL_STORE_BLOB_BYTES 56

esp_err_t phx_calibration_store_save(const phx_calibration_t *cal);
esp_err_t phx_calibration_store_load(phx_calibration_t *cal);
esp_err_t phx_calibration_store_erase(void);

bool      phx_calibration_store_present(void);

/* Serialize/deserialize the on-flash blob; exposed for tests and for
 * shipping a profile over the wire. */
esp_err_t phx_calibration_store_pack(const phx_calibration_t *cal,
                                     uint8_t *buf, size_t cap,
                                     size_t *written_out);
esp_err_t phx_calibration_store_unpack(const uint8_t *buf, size_t len,
                                       phx_calibration_t *cal);

uint32_t  phx_crc32(const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif
