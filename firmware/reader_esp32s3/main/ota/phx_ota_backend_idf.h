#pragma once

/*
 * Phoenix OTA backend — ESP-IDF integration.
 *
 * Wires the platform-agnostic phx_ota state machine to ESP-IDF's
 * esp_ota_* partition writes, esp_restart, and the existing
 * reader-to-display UART for transferring the display image.
 *
 * Component integrity is checked with SHA-256 against the Phoenix manifest.
 * Manifest authenticity uses ECDSA-P256/SHA-256 when require_signature is
 * true. The public key is supplied as raw X||Y coordinates and the detached
 * signature is raw r||s, both 64 bytes.
 */

#include "esp_err.h"
#include "phx_ota.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_OTA_P256_PUBLIC_KEY_LEN 64u
#define PHX_OTA_P256_SIGNATURE_LEN  64u

typedef enum {
    PHX_OTA_SIG_NONE = 0,
    PHX_OTA_SIG_ECDSA_P256_SHA256_RAW = 1,
} phx_ota_signature_scheme_t;

typedef struct {
    /* Display image transfer over the existing reader-display UART. The
     * backend buffers the staged display bytes during write_chunk and
     * pumps them in send_display_image. */
    int  display_uart_num;
    bool require_signature;   /* if false, accepts unsigned packages (dev only) */
    phx_ota_signature_scheme_t signature_scheme;
    uint8_t signature_public_key_p256[PHX_OTA_P256_PUBLIC_KEY_LEN];
} phx_ota_backend_idf_config_t;

/* Install the ESP-IDF OTA backend into the supplied phx_ota_backend_t.
 * Caller passes the resulting struct to phx_ota_create. */
esp_err_t phx_ota_backend_idf_install(phx_ota_backend_t *out_backend,
                                      const phx_ota_backend_idf_config_t *cfg);

/* Reset internal state between updates. Call before begin_upload. */
void phx_ota_backend_idf_reset(void);

#ifdef __cplusplus
}
#endif
