/*
 * Phoenix NFC frontend — clean-room abstraction implementation.
 *
 * See phx_nfc.h. The block size is fixed at 4 bytes for ISO14443-A
 * Type 2 tags (NTAG / Mifare Ultralight); chip-specific bring-up files
 * can override the read/write_block backend with larger transfers.
 *
 * Read flow:
 *   field on → inventory → read_block × N until full → field off
 *
 * Write flow:
 *   field on → inventory → write_block × N → field off
 */

#include "phx_nfc.h"

#include <string.h>

#include "esp_log.h"

#define NFC_BLOCK_SIZE 4u

static phx_nfc_backend_t s_backend;

void phx_nfc_set_backend(const phx_nfc_backend_t *backend) {
    if (backend) s_backend = *backend;
    else memset(&s_backend, 0, sizeof(s_backend));
}

phx_nfc_frontend_t phx_nfc_active_frontend(void) {
    return s_backend.kind;
}

const char *phx_nfc_frontend_str(phx_nfc_frontend_t f) {
    switch (f) {
        case PHX_NFC_FRONTEND_PN5180:    return "PN5180";
        case PHX_NFC_FRONTEND_ST25R3916: return "ST25R3916";
        case PHX_NFC_FRONTEND_MOCK:      return "mock";
        default:                         return "unknown";
    }
}

esp_err_t phx_nfc_init(void) {
    if (s_backend.open) return s_backend.open(s_backend.user);
    return ESP_OK;
}

esp_err_t phx_nfc_deinit(void) {
    if (s_backend.close) return s_backend.close(s_backend.user);
    return ESP_OK;
}

esp_err_t phx_nfc_detect_tag(phx_nfc_tag_t *tag_out, bool *present_out) {
    if (present_out) *present_out = false;
    if (!s_backend.field || !s_backend.inventory) return ESP_ERR_NOT_SUPPORTED;
    esp_err_t e = s_backend.field(true, s_backend.user);
    if (e != ESP_OK) return e;
    phx_nfc_tag_t tag = {0};
    e = s_backend.inventory(&tag, s_backend.user);
    s_backend.field(false, s_backend.user);
    if (e == ESP_OK) {
        if (tag_out) *tag_out = tag;
        if (present_out) *present_out = (tag.uid_len > 0);
    }
    return e;
}

esp_err_t phx_nfc_read_cartridge_metadata(uint8_t *buf, size_t cap, size_t *read_out) {
    if (!buf) return ESP_ERR_INVALID_ARG;
    if (!s_backend.field || !s_backend.inventory || !s_backend.read_block) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    esp_err_t e = s_backend.field(true, s_backend.user);
    if (e != ESP_OK) return e;

    phx_nfc_tag_t tag = {0};
    e = s_backend.inventory(&tag, s_backend.user);
    if (e != ESP_OK) { s_backend.field(false, s_backend.user); return e; }

    size_t total = 0;
    /* NTAG21x layout: user data starts at block 4. We don't know the
     * exact length a priori; we read until the buffer is full or the
     * frontend signals EOF (ESP_ERR_INVALID_SIZE / read_out=0). The
     * cartridge metadata decoder itself enforces the length-1 header. */
    for (uint16_t block = 4; total + NFC_BLOCK_SIZE <= cap; ++block) {
        size_t got = 0;
        e = s_backend.read_block(block, buf + total, NFC_BLOCK_SIZE, &got, s_backend.user);
        if (e == ESP_ERR_INVALID_SIZE || got == 0) { e = ESP_OK; break; }
        if (e != ESP_OK) break;
        total += got;
        if (got < NFC_BLOCK_SIZE) break;
    }
    s_backend.field(false, s_backend.user);
    if (read_out) *read_out = total;
    return e;
}

esp_err_t phx_nfc_write_cartridge_metadata(const uint8_t *buf, size_t len) {
    if (!buf || len == 0) return ESP_ERR_INVALID_ARG;
    if (!s_backend.field || !s_backend.inventory || !s_backend.write_block) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    esp_err_t e = s_backend.field(true, s_backend.user);
    if (e != ESP_OK) return e;
    phx_nfc_tag_t tag = {0};
    e = s_backend.inventory(&tag, s_backend.user);
    if (e != ESP_OK) { s_backend.field(false, s_backend.user); return e; }

    uint16_t block = 4;
    size_t offset = 0;
    while (offset < len) {
        uint8_t chunk[NFC_BLOCK_SIZE] = {0};
        size_t take = (len - offset) >= NFC_BLOCK_SIZE ? NFC_BLOCK_SIZE : (len - offset);
        memcpy(chunk, &buf[offset], take);
        e = s_backend.write_block(block, chunk, NFC_BLOCK_SIZE, s_backend.user);
        if (e != ESP_OK) break;
        offset += take;
        block++;
    }
    s_backend.field(false, s_backend.user);
    return e;
}

/* ---------- Mock backend for host tests and bring-up ---------- */

typedef struct {
    uint8_t *buffer;
    size_t   capacity;
    size_t   used;
    bool     field_on;
    bool     tag_present;
} phx_nfc_mock_state_t;

static phx_nfc_mock_state_t s_mock;

static esp_err_t mock_open(void *user)  { (void)user; return ESP_OK; }
static esp_err_t mock_close(void *user) { (void)user; return ESP_OK; }
static esp_err_t mock_field(bool on, void *user) {
    (void)user;
    s_mock.field_on = on;
    return ESP_OK;
}
static esp_err_t mock_inventory(phx_nfc_tag_t *tag, void *user) {
    (void)user;
    if (!s_mock.field_on || !s_mock.tag_present) return ESP_ERR_NOT_FOUND;
    if (!tag) return ESP_ERR_INVALID_ARG;
    tag->kind = PHX_NFC_TAG_NTAG21X;
    tag->uid_len = 7;
    static const uint8_t fake_uid[7] = { 0x04, 0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02 };
    memcpy(tag->uid, fake_uid, sizeof(fake_uid));
    tag->atqa = 0x0044;
    tag->sak = 0x00;
    return ESP_OK;
}
static esp_err_t mock_read_block(uint16_t block, uint8_t *buf, size_t cap,
                                 size_t *read_out, void *user) {
    (void)user;
    if (block < 4) { if (read_out) *read_out = 0; return ESP_ERR_INVALID_ARG; }
    if (!s_mock.buffer) return ESP_ERR_INVALID_STATE;
    size_t offset = (size_t)(block - 4) * NFC_BLOCK_SIZE;
    if (offset >= s_mock.used) { if (read_out) *read_out = 0; return ESP_OK; }
    size_t take = s_mock.used - offset;
    if (take > NFC_BLOCK_SIZE) take = NFC_BLOCK_SIZE;
    if (take > cap) take = cap;
    memcpy(buf, &s_mock.buffer[offset], take);
    if (read_out) *read_out = take;
    return ESP_OK;
}
static esp_err_t mock_write_block(uint16_t block, const uint8_t *buf, size_t len, void *user) {
    (void)user;
    if (block < 4) return ESP_ERR_INVALID_ARG;
    if (!s_mock.buffer) return ESP_ERR_INVALID_STATE;
    size_t offset = (size_t)(block - 4) * NFC_BLOCK_SIZE;
    if (offset + len > s_mock.capacity) return ESP_ERR_NO_MEM;
    memcpy(&s_mock.buffer[offset], buf, len);
    if (offset + len > s_mock.used) s_mock.used = offset + len;
    s_mock.tag_present = true;
    return ESP_OK;
}

esp_err_t phx_nfc_clear_cartridge_metadata(void) {
    if (s_backend.kind == PHX_NFC_FRONTEND_MOCK) {
        if (!s_mock.buffer) return ESP_ERR_INVALID_STATE;
        memset(s_mock.buffer, 0, s_mock.capacity);
        s_mock.used = 0;
        s_mock.tag_present = true;
        return ESP_OK;
    }
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t phx_nfc_install_mock_backend(uint8_t *buffer, size_t buffer_len) {
    if (!buffer || buffer_len < NFC_BLOCK_SIZE) return ESP_ERR_INVALID_ARG;
    s_mock.buffer = buffer;
    s_mock.capacity = buffer_len;
    s_mock.used = 0;
    s_mock.field_on = false;
    s_mock.tag_present = true; /* default: a blank cartridge is "there" */
    phx_nfc_backend_t b = {
        .kind = PHX_NFC_FRONTEND_MOCK,
        .open = mock_open,
        .close = mock_close,
        .field = mock_field,
        .inventory = mock_inventory,
        .read_block = mock_read_block,
        .write_block = mock_write_block,
        .user = NULL,
    };
    phx_nfc_set_backend(&b);
    return ESP_OK;
}
