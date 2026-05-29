#pragma once

/*
 * Phoenix manifest signature verifier — clean-room wrapper.
 *
 * Wraps mbedTLS for OTA manifest signatures. The signing public key is
 * embedded into the firmware at build time (`PHX_SIG_TRUSTED_PUBKEY_*`) and
 * verified against an efuse-stored hash at boot if secure boot is available.
 *
 * Public-key algorithms supported (algorithm byte = first byte of the
 * signature blob):
 *
 *   0x01  Ed25519           — 64-byte signature (not supported by ESP-IDF
 *                              mbedTLS builds used here)
 *   0x02  ECDSA-P256        — 64-byte raw r||s signature over SHA-256(message)
 *
 * Math from IETF RFC 8032 (EdDSA) and FIPS 186-4 (ECDSA). No vendor-
 * specific code is carried over.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_SIG_PUBKEY_MAX_BYTES   65   /* ECDSA-P256 uncompressed */
#define PHX_SIG_SIG_MAX_BYTES      64

typedef enum {
    PHX_SIG_ALG_UNKNOWN = 0,
    PHX_SIG_ALG_ED25519 = 1,
    PHX_SIG_ALG_ECDSA_P256 = 2,
} phx_sig_alg_t;

typedef struct {
    phx_sig_alg_t alg;
    uint8_t       pubkey[PHX_SIG_PUBKEY_MAX_BYTES];
    uint8_t       pubkey_len;
    bool          locked;        /* true once verified vs. efuse */
} phx_sig_trusted_key_t;

esp_err_t phx_sig_init(void);

/* Register a trusted public key. Multiple may be registered; verify()
 * tries each in turn. */
esp_err_t phx_sig_register_key(const phx_sig_trusted_key_t *key);

esp_err_t phx_sig_clear_keys(void);

/* Verify a signature blob (first byte = algorithm tag) against the
 * supplied message bytes. Returns ESP_OK if any registered key
 * verifies, ESP_ERR_INVALID_CRC if no key matches, or a transport
 * error from mbedTLS. */
esp_err_t phx_sig_verify(const uint8_t *message, size_t message_len,
                         const uint8_t *signature, size_t signature_len);

const char *phx_sig_alg_str(phx_sig_alg_t a);
uint8_t     phx_sig_key_count(void);

#ifdef __cplusplus
}
#endif
