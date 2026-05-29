/*
 * Phoenix manifest signature verifier — clean-room wrapper.
 */

#include "phx_sig_verify.h"

#include <string.h>

#if __has_include("mbedtls/sha256.h")
#  include "mbedtls/sha256.h"
#  define PHX_SIG_HAVE_SHA 1
#endif

#if __has_include("mbedtls/ecp.h") && __has_include("mbedtls/ecdsa.h")
#  include "mbedtls/ecp.h"
#  include "mbedtls/ecdsa.h"
#  include "mbedtls/error.h"
#  define PHX_SIG_HAVE_ECDSA 1
#endif

#define PHX_SIG_MAX_KEYS 4

static phx_sig_trusted_key_t s_keys[PHX_SIG_MAX_KEYS];
static uint8_t              s_key_count;

esp_err_t phx_sig_init(void) {
    s_key_count = 0;
    memset(s_keys, 0, sizeof(s_keys));
    return ESP_OK;
}

esp_err_t phx_sig_register_key(const phx_sig_trusted_key_t *key) {
    if (!key) return ESP_ERR_INVALID_ARG;
    if (s_key_count >= PHX_SIG_MAX_KEYS) return ESP_ERR_NO_MEM;
    if (key->pubkey_len == 0 || key->pubkey_len > PHX_SIG_PUBKEY_MAX_BYTES) {
        return ESP_ERR_INVALID_ARG;
    }
    s_keys[s_key_count++] = *key;
    return ESP_OK;
}

esp_err_t phx_sig_clear_keys(void) {
    s_key_count = 0;
    memset(s_keys, 0, sizeof(s_keys));
    return ESP_OK;
}

uint8_t phx_sig_key_count(void) { return s_key_count; }

/* Ed25519: 64-byte raw signature. mbedTLS implementation is enabled
 * by MBEDTLS_ECDH_C + MBEDTLS_ECDSA_C with curve Curve25519, but
 * mbedTLS does not natively support Ed25519 in the ESP-IDF builds used here. */
static esp_err_t verify_ed25519(const phx_sig_trusted_key_t *key,
                                const uint8_t *msg, size_t msg_len,
                                const uint8_t *sig, size_t sig_len) {
    (void)key; (void)msg; (void)msg_len; (void)sig; (void)sig_len;
    /* TODO: integrate libsodium or external Ed25519 — mbedTLS does not
     * ship an EdDSA core. Returning NOT_SUPPORTED so callers fall back
     * to ECDSA-P256 or to the development "require_signature=false"
     * configuration. */
    return ESP_ERR_NOT_SUPPORTED;
}

static esp_err_t verify_ecdsa_p256(const phx_sig_trusted_key_t *key,
                                   const uint8_t *msg, size_t msg_len,
                                   const uint8_t *sig, size_t sig_len) {
#if PHX_SIG_HAVE_ECDSA && PHX_SIG_HAVE_SHA
    if (key->pubkey_len != 65 || key->pubkey[0] != 0x04) return ESP_ERR_INVALID_ARG;
    if (!sig || sig_len != PHX_SIG_SIG_MAX_BYTES) return ESP_ERR_INVALID_SIZE;

    uint8_t digest[32];
    mbedtls_sha256(msg, msg_len, digest, 0);

    mbedtls_ecp_keypair kp;
    mbedtls_mpi r;
    mbedtls_mpi s;
    mbedtls_ecp_keypair_init(&kp);
    mbedtls_mpi_init(&r);
    mbedtls_mpi_init(&s);

    int rc = mbedtls_ecp_group_load(&kp.MBEDTLS_PRIVATE(grp),
                                    MBEDTLS_ECP_DP_SECP256R1);
    if (rc == 0) {
        rc = mbedtls_ecp_point_read_binary(&kp.MBEDTLS_PRIVATE(grp),
                                           &kp.MBEDTLS_PRIVATE(Q),
                                           key->pubkey, key->pubkey_len);
    }
    if (rc == 0) {
        rc = mbedtls_ecp_check_pubkey(&kp.MBEDTLS_PRIVATE(grp),
                                      &kp.MBEDTLS_PRIVATE(Q));
    }
    if (rc == 0) {
        rc = mbedtls_mpi_read_binary(&r, sig, 32);
    }
    if (rc == 0) {
        rc = mbedtls_mpi_read_binary(&s, sig + 32, 32);
    }
    if (rc == 0) {
        rc = mbedtls_ecdsa_verify(&kp.MBEDTLS_PRIVATE(grp), digest,
                                  sizeof(digest), &kp.MBEDTLS_PRIVATE(Q),
                                  &r, &s);
    }

    mbedtls_mpi_free(&s);
    mbedtls_mpi_free(&r);
    mbedtls_ecp_keypair_free(&kp);
    return (rc == 0) ? ESP_OK : ESP_ERR_INVALID_CRC;
#else
    (void)key; (void)msg; (void)msg_len; (void)sig; (void)sig_len;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_sig_verify(const uint8_t *message, size_t message_len,
                         const uint8_t *signature, size_t signature_len) {
    if (!message || !signature) return ESP_ERR_INVALID_ARG;
    if (signature_len < 2) return ESP_ERR_INVALID_SIZE;
    if (s_key_count == 0) return ESP_ERR_INVALID_STATE;

    phx_sig_alg_t alg = (phx_sig_alg_t)signature[0];
    const uint8_t *sig = signature + 1;
    size_t sig_len = signature_len - 1;

    for (uint8_t i = 0; i < s_key_count; ++i) {
        if (s_keys[i].alg != alg) continue;
        esp_err_t e;
        switch (alg) {
            case PHX_SIG_ALG_ED25519:
                e = verify_ed25519(&s_keys[i], message, message_len, sig, sig_len);
                break;
            case PHX_SIG_ALG_ECDSA_P256:
                e = verify_ecdsa_p256(&s_keys[i], message, message_len, sig, sig_len);
                break;
            default:
                e = ESP_ERR_NOT_SUPPORTED;
                break;
        }
        if (e == ESP_OK) return ESP_OK;
    }
    return ESP_ERR_INVALID_CRC;
}

const char *phx_sig_alg_str(phx_sig_alg_t a) {
    switch (a) {
        case PHX_SIG_ALG_ED25519:    return "ed25519";
        case PHX_SIG_ALG_ECDSA_P256: return "ecdsa_p256";
        default:                     return "unknown";
    }
}
