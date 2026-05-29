#pragma once

/*
 * Phoenix NFC frontend — clean-room abstraction.
 *
 * The reader needs to read and write a cartridge metadata blob (the V4
 * binary defined in docs/CARTRIDGE_METADATA_SPEC.md) from a passive
 * ISO/IEC 14443-A tag stored on each cartridge. The actual radio
 * frontend is one of:
 *
 *   - NXP PN5180 (SPI or UART bridge)
 *   - ST ST25R3916 (SPI)
 *   - or any later equivalent
 *
 * This module hides the frontend choice behind a backend struct and
 * exposes a tag-level API: probe → presence detection → read/write
 * cartridge metadata payload. The data buffer format is defined by
 * phx_cartridge_metadata, not by the radio frontend.
 *
 * No proprietary register sequences from any specific firmware were
 * carried over.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_NFC_MAX_PAYLOAD_BYTES 1024

typedef enum {
    PHX_NFC_FRONTEND_UNKNOWN = 0,
    PHX_NFC_FRONTEND_PN5180,
    PHX_NFC_FRONTEND_ST25R3916,
    PHX_NFC_FRONTEND_MOCK,
} phx_nfc_frontend_t;

typedef enum {
    PHX_NFC_TAG_UNKNOWN = 0,
    PHX_NFC_TAG_NTAG21X,
    PHX_NFC_TAG_MIFARE_ULTRALIGHT,
    PHX_NFC_TAG_ISO14443A_4,
} phx_nfc_tag_kind_t;

typedef struct {
    phx_nfc_tag_kind_t kind;
    uint8_t            uid[10];
    uint8_t            uid_len;
    uint16_t           atqa;
    uint8_t            sak;
} phx_nfc_tag_t;

/* Backend interface. The frontend driver fills these in. */
typedef esp_err_t (*phx_nfc_open_fn)(void *user);
typedef esp_err_t (*phx_nfc_close_fn)(void *user);
typedef esp_err_t (*phx_nfc_field_fn)(bool on, void *user);
typedef esp_err_t (*phx_nfc_inventory_fn)(phx_nfc_tag_t *tag_out, void *user);
typedef esp_err_t (*phx_nfc_read_block_fn)(uint16_t block, uint8_t *buf, size_t cap,
                                           size_t *read_out, void *user);
typedef esp_err_t (*phx_nfc_write_block_fn)(uint16_t block, const uint8_t *buf, size_t len,
                                            void *user);

typedef struct {
    phx_nfc_frontend_t      kind;
    phx_nfc_open_fn         open;
    phx_nfc_close_fn        close;
    phx_nfc_field_fn        field;
    phx_nfc_inventory_fn    inventory;
    phx_nfc_read_block_fn   read_block;
    phx_nfc_write_block_fn  write_block;
    void                   *user;
} phx_nfc_backend_t;

void          phx_nfc_set_backend(const phx_nfc_backend_t *backend);
phx_nfc_frontend_t phx_nfc_active_frontend(void);
const char   *phx_nfc_frontend_str(phx_nfc_frontend_t f);

esp_err_t phx_nfc_init(void);
esp_err_t phx_nfc_deinit(void);

esp_err_t phx_nfc_detect_tag(phx_nfc_tag_t *tag_out, bool *present_out);

esp_err_t phx_nfc_read_cartridge_metadata(uint8_t *buf, size_t cap, size_t *read_out);
esp_err_t phx_nfc_write_cartridge_metadata(const uint8_t *buf, size_t len);
esp_err_t phx_nfc_clear_cartridge_metadata(void);

/* Convenience mock backend (uses an in-memory buffer) for host tests
 * and bring-up before real hardware. */
esp_err_t phx_nfc_install_mock_backend(uint8_t *buffer, size_t buffer_len);

#ifdef __cplusplus
}
#endif
