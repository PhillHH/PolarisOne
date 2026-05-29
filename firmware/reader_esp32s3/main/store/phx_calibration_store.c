/*
 * Phoenix calibration store — clean-room implementation.
 *
 * The blob layout is little-endian throughout. CRC32 polynomial is the
 * standard 0xEDB88320 reversed polynomial (IEEE 802.3) computed at run
 * time so we don't depend on an IDF-specific helper that may or may not
 * be available on every chip.
 */

#include "phx_calibration_store.h"

#include <string.h>

#if __has_include("nvs.h")
#  include "nvs.h"
#  define PHX_CAL_HAVE_NVS 1
#else
#  define PHX_CAL_HAVE_NVS 0
#endif

/* ---------- Pack helpers ---------- */

static void put_u16(uint8_t *buf, size_t *pos, uint16_t v) {
    buf[(*pos)++] = (uint8_t)(v & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_u32(uint8_t *buf, size_t *pos, uint32_t v) {
    buf[(*pos)++] = (uint8_t)(v & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 8) & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 16) & 0xFFu);
    buf[(*pos)++] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_f32(uint8_t *buf, size_t *pos, float v) {
    uint32_t bits;
    memcpy(&bits, &v, sizeof(bits));
    put_u32(buf, pos, bits);
}

static uint16_t get_u16(const uint8_t *buf, size_t *pos) {
    uint16_t v = (uint16_t)buf[*pos] | ((uint16_t)buf[*pos + 1] << 8);
    *pos += 2;
    return v;
}

static uint32_t get_u32(const uint8_t *buf, size_t *pos) {
    uint32_t v = (uint32_t)buf[*pos]
               | ((uint32_t)buf[*pos + 1] << 8)
               | ((uint32_t)buf[*pos + 2] << 16)
               | ((uint32_t)buf[*pos + 3] << 24);
    *pos += 4;
    return v;
}

static float get_f32(const uint8_t *buf, size_t *pos) {
    uint32_t bits = get_u32(buf, pos);
    float v;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

/* ---------- CRC32 (IEEE 802.3, reflected) ---------- */

uint32_t phx_crc32(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

/* ---------- Pack / Unpack ---------- */

esp_err_t phx_calibration_store_pack(const phx_calibration_t *cal,
                                     uint8_t *buf, size_t cap,
                                     size_t *written_out) {
    if (!cal || !buf) return ESP_ERR_INVALID_ARG;
    if (cap < PHX_CAL_STORE_BLOB_BYTES) return ESP_ERR_NO_MEM;

    size_t pos = 0;
    put_u16(buf, &pos, PHX_CAL_STORE_VERSION);
    buf[pos++] = cal->valid ? 1u : 0u;
    buf[pos++] = 0u; /* reserved */
    put_f32(buf, &pos, cal->x_bias);
    put_f32(buf, &pos, cal->y_bias);
    put_f32(buf, &pos, cal->scale_factor);
    for (int i = 0; i < 9; ++i) {
        put_f32(buf, &pos, cal->color_matrix[i]);
    }
    uint32_t crc = phx_crc32(buf, pos);
    put_u32(buf, &pos, crc);
    if (written_out) *written_out = pos;
    return ESP_OK;
}

esp_err_t phx_calibration_store_unpack(const uint8_t *buf, size_t len,
                                       phx_calibration_t *cal) {
    if (!buf || !cal) return ESP_ERR_INVALID_ARG;
    if (len < PHX_CAL_STORE_BLOB_BYTES) return ESP_ERR_INVALID_SIZE;

    size_t pos = 0;
    uint16_t version = get_u16(buf, &pos);
    if (version != PHX_CAL_STORE_VERSION) return ESP_ERR_INVALID_VERSION;

    uint8_t valid_flag = buf[pos++];
    pos++; /* reserved */
    float xb = get_f32(buf, &pos);
    float yb = get_f32(buf, &pos);
    float sf = get_f32(buf, &pos);
    float cm[9];
    for (int i = 0; i < 9; ++i) cm[i] = get_f32(buf, &pos);

    uint32_t expected = get_u32(buf, &pos);
    uint32_t actual = phx_crc32(buf, pos - 4);
    if (expected != actual) return ESP_ERR_INVALID_CRC;

    cal->valid = (valid_flag != 0);
    cal->x_bias = xb;
    cal->y_bias = yb;
    cal->scale_factor = sf;
    for (int i = 0; i < 9; ++i) cal->color_matrix[i] = cm[i];
    return ESP_OK;
}

/* ---------- NVS-backed persistence ---------- */

esp_err_t phx_calibration_store_save(const phx_calibration_t *cal) {
    if (!cal) return ESP_ERR_INVALID_ARG;
    uint8_t blob[PHX_CAL_STORE_BLOB_BYTES];
    size_t written = 0;
    esp_err_t e = phx_calibration_store_pack(cal, blob, sizeof(blob), &written);
    if (e != ESP_OK) return e;
#if PHX_CAL_HAVE_NVS
    nvs_handle_t h;
    e = nvs_open(PHX_CAL_STORE_NAMESPACE, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_blob(h, PHX_CAL_STORE_KEY, blob, written);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e;
#else
    (void)written;
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_calibration_store_load(phx_calibration_t *cal) {
    if (!cal) return ESP_ERR_INVALID_ARG;
#if PHX_CAL_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_CAL_STORE_NAMESPACE, NVS_READONLY, &h);
    if (e != ESP_OK) return e;
    uint8_t blob[PHX_CAL_STORE_BLOB_BYTES];
    size_t len = sizeof(blob);
    e = nvs_get_blob(h, PHX_CAL_STORE_KEY, blob, &len);
    nvs_close(h);
    if (e != ESP_OK) return e;
    return phx_calibration_store_unpack(blob, len, cal);
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t phx_calibration_store_erase(void) {
#if PHX_CAL_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_CAL_STORE_NAMESPACE, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_erase_key(h, PHX_CAL_STORE_KEY);
    if (e == ESP_OK || e == ESP_ERR_NVS_NOT_FOUND) {
        nvs_commit(h);
    }
    nvs_close(h);
    return (e == ESP_ERR_NVS_NOT_FOUND) ? ESP_OK : e;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

bool phx_calibration_store_present(void) {
#if PHX_CAL_HAVE_NVS
    nvs_handle_t h;
    esp_err_t e = nvs_open(PHX_CAL_STORE_NAMESPACE, NVS_READONLY, &h);
    if (e != ESP_OK) return false;
    size_t len = 0;
    e = nvs_get_blob(h, PHX_CAL_STORE_KEY, NULL, &len);
    nvs_close(h);
    return e == ESP_OK && len == PHX_CAL_STORE_BLOB_BYTES;
#else
    return false;
#endif
}
