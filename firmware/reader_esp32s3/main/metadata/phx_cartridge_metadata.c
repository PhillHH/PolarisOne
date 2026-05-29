#include "phx_cartridge_metadata.h"

#include <string.h>

typedef struct {
    uint8_t *buf;
    size_t cap;
    size_t pos;
} phx_writer_t;

typedef struct {
    const uint8_t *buf;
    size_t len;
    size_t pos;
} phx_reader_t;

static phx_cart_status_t put_u8(phx_writer_t *w, uint8_t v) {
    if (w->pos + 1u > w->cap) return PHX_CART_ERR_BUFFER_TOO_SMALL;
    w->buf[w->pos++] = v;
    return PHX_CART_OK;
}

static phx_cart_status_t put_u16(phx_writer_t *w, uint16_t v) {
    if (w->pos + 2u > w->cap) return PHX_CART_ERR_BUFFER_TOO_SMALL;
    w->buf[w->pos++] = (uint8_t)(v & 0xFFu);
    w->buf[w->pos++] = (uint8_t)((v >> 8) & 0xFFu);
    return PHX_CART_OK;
}

static phx_cart_status_t put_s16(phx_writer_t *w, int16_t v) {
    return put_u16(w, (uint16_t)v);
}

static phx_cart_status_t put_u32(phx_writer_t *w, uint32_t v) {
    if (w->pos + 4u > w->cap) return PHX_CART_ERR_BUFFER_TOO_SMALL;
    w->buf[w->pos++] = (uint8_t)(v & 0xFFu);
    w->buf[w->pos++] = (uint8_t)((v >> 8) & 0xFFu);
    w->buf[w->pos++] = (uint8_t)((v >> 16) & 0xFFu);
    w->buf[w->pos++] = (uint8_t)((v >> 24) & 0xFFu);
    return PHX_CART_OK;
}

static phx_cart_status_t put_f32(phx_writer_t *w, float v) {
    uint32_t bits = 0;
    memcpy(&bits, &v, sizeof(bits));
    return put_u32(w, bits);
}

static phx_cart_status_t put_fixed_string(phx_writer_t *w, const char *s, size_t fixed_len) {
    if (w->pos + fixed_len > w->cap) return PHX_CART_ERR_BUFFER_TOO_SMALL;
    size_t n = s ? strnlen(s, fixed_len) : 0u;
    memcpy(&w->buf[w->pos], s ? s : "", n);
    memset(&w->buf[w->pos + n], 0, fixed_len - n);
    w->pos += fixed_len;
    return PHX_CART_OK;
}

static phx_cart_status_t get_u8(phx_reader_t *r, uint8_t *out) {
    if (r->pos + 1u > r->len) return PHX_CART_ERR_TRUNCATED;
    *out = r->buf[r->pos++];
    return PHX_CART_OK;
}

static phx_cart_status_t get_u16(phx_reader_t *r, uint16_t *out) {
    if (r->pos + 2u > r->len) return PHX_CART_ERR_TRUNCATED;
    *out = (uint16_t)r->buf[r->pos] | ((uint16_t)r->buf[r->pos + 1u] << 8);
    r->pos += 2u;
    return PHX_CART_OK;
}

static phx_cart_status_t get_s16(phx_reader_t *r, int16_t *out) {
    uint16_t tmp = 0;
    phx_cart_status_t s = get_u16(r, &tmp);
    *out = (int16_t)tmp;
    return s;
}

static phx_cart_status_t get_u32(phx_reader_t *r, uint32_t *out) {
    if (r->pos + 4u > r->len) return PHX_CART_ERR_TRUNCATED;
    *out = (uint32_t)r->buf[r->pos] |
           ((uint32_t)r->buf[r->pos + 1u] << 8) |
           ((uint32_t)r->buf[r->pos + 2u] << 16) |
           ((uint32_t)r->buf[r->pos + 3u] << 24);
    r->pos += 4u;
    return PHX_CART_OK;
}

static phx_cart_status_t get_f32(phx_reader_t *r, float *out) {
    uint32_t bits = 0;
    phx_cart_status_t s = get_u32(r, &bits);
    memcpy(out, &bits, sizeof(bits));
    return s;
}

static phx_cart_status_t get_fixed_string(phx_reader_t *r, char *out,
                                          size_t out_cap, size_t fixed_len) {
    if (out_cap == 0u) return PHX_CART_ERR_NULL;
    if (r->pos + fixed_len > r->len) return PHX_CART_ERR_TRUNCATED;
    size_t n = fixed_len;
    for (size_t i = 0; i < fixed_len; ++i) {
        if (r->buf[r->pos + i] == 0u) {
            n = i;
            break;
        }
    }
    if (n >= out_cap) n = out_cap - 1u;
    memcpy(out, &r->buf[r->pos], n);
    out[n] = 0;
    r->pos += fixed_len;
    return PHX_CART_OK;
}

uint8_t phx_cart_algorithm_pack(uint8_t kind, uint8_t channel, bool raw_signal) {
    uint8_t out = (uint8_t)(kind & PHX_CART_ALGO_KIND_MASK);
    out |= (uint8_t)(channel & PHX_CART_ALGO_CHANNEL_MASK);
    if (raw_signal) out |= PHX_CART_ALGO_SIGNAL_RAW_TL;
    return out;
}

bool phx_cart_algorithm_valid(uint8_t algorithm) {
    if (algorithm == 0u) return true; /* Internal unset value used by old fixtures. */

    switch (algorithm) {
        case 1u:
        case 2u:
        case 3u:
        case 4u:
        case 5u:
        case 129u:
        case 130u:
        case 131u:
        case 132u:
        case 133u:
            return true;
        default:
            break;
    }

    if ((algorithm & PHX_CART_ALGO_RESERVED_MASK) != 0u) return false;
    uint8_t kind = (uint8_t)(algorithm & PHX_CART_ALGO_KIND_MASK);
    return kind == PHX_CART_ALGO_KIND_CUTOFF || kind == PHX_CART_ALGO_KIND_5PL;
}

static uint8_t pack_detection_byte(phx_cart_family_t cartridge,
                                   phx_detection_family_t detection) {
    uint8_t packed = 0u;
    switch (cartridge) {
        case PHX_CART_FAMILY_CASSETTE:
            packed |= PHX_CART_CAMERA_BRIGHTNESS_CART_CASSETTE;
            break;
        case PHX_CART_FAMILY_DIPSTICK:
            packed |= PHX_CART_CAMERA_BRIGHTNESS_CART_DIPSTICK;
            break;
        case PHX_CART_FAMILY_DRY_CHEMISTRY:
            packed |= PHX_CART_CAMERA_BRIGHTNESS_CART_DRY_CHEM;
            break;
        case PHX_CART_FAMILY_MICROFLUIDIC:
            packed |= PHX_CART_CAMERA_BRIGHTNESS_CART_MICROFLUIDIC;
            break;
        default:
            break;
    }

    switch (detection) {
        case PHX_DETECTION_TIME_RESOLVED_FLUORESCENCE:
            packed |= PHX_CART_CAMERA_BRIGHTNESS_DET_TRF;
            break;
        case PHX_DETECTION_FLUORESCENCE:
            packed |= PHX_CART_CAMERA_BRIGHTNESS_DET_FLUORESCENCE;
            break;
        case PHX_DETECTION_COLORIMETRIC:
        default:
            packed |= PHX_CART_CAMERA_BRIGHTNESS_DET_COLORIMETRIC;
            break;
    }
    return packed;
}

static phx_cart_status_t unpack_detection_byte(uint8_t packed,
                                               phx_cart_family_t *cartridge,
                                               phx_detection_family_t *detection) {
    if ((packed & (uint8_t)~(PHX_CART_CAMERA_BRIGHTNESS_CART_MASK |
                            PHX_CART_CAMERA_BRIGHTNESS_DET_MASK)) != 0u) {
        return PHX_CART_ERR_RANGE;
    }

    switch (packed & PHX_CART_CAMERA_BRIGHTNESS_CART_MASK) {
        case PHX_CART_CAMERA_BRIGHTNESS_CART_CASSETTE:
            *cartridge = PHX_CART_FAMILY_CASSETTE;
            break;
        case PHX_CART_CAMERA_BRIGHTNESS_CART_DIPSTICK:
            *cartridge = PHX_CART_FAMILY_DIPSTICK;
            break;
        case PHX_CART_CAMERA_BRIGHTNESS_CART_DRY_CHEM:
            *cartridge = PHX_CART_FAMILY_DRY_CHEMISTRY;
            break;
        case PHX_CART_CAMERA_BRIGHTNESS_CART_MICROFLUIDIC:
            *cartridge = PHX_CART_FAMILY_MICROFLUIDIC;
            break;
        default:
            return PHX_CART_ERR_RANGE;
    }

    switch (packed & PHX_CART_CAMERA_BRIGHTNESS_DET_MASK) {
        case PHX_CART_CAMERA_BRIGHTNESS_DET_TRF:
            *detection = PHX_DETECTION_TIME_RESOLVED_FLUORESCENCE;
            break;
        case PHX_CART_CAMERA_BRIGHTNESS_DET_FLUORESCENCE:
            *detection = PHX_DETECTION_FLUORESCENCE;
            break;
        case PHX_CART_CAMERA_BRIGHTNESS_DET_COLORIMETRIC:
            *detection = PHX_DETECTION_COLORIMETRIC;
            break;
        default:
            return PHX_CART_ERR_RANGE;
    }
    return PHX_CART_OK;
}

static uint8_t pack_result_byte(const phx_cart_range_t *range) {
    uint8_t out = (uint8_t)(range->result_code & 0x3Fu);
    if (range->hide_concentration) out |= 0x40u;
    if (range->is_normal) out |= 0x80u;
    return out;
}

static void unpack_result_byte(uint8_t packed, phx_cart_range_t *range) {
    range->result_code = (uint8_t)(packed & 0x3Fu);
    range->hide_concentration = (packed & 0x40u) != 0u;
    range->is_normal = (packed & 0x80u) != 0u;
}

static phx_cart_status_t validate_counts(const phx_cart_metadata_t *m) {
    if (m->strip_count == 0u || m->strip_count > PHX_CART_MAX_STRIPS) {
        return PHX_CART_ERR_RANGE;
    }
    if (m->expiration_month < 1u || m->expiration_month > 12u) {
        return PHX_CART_ERR_RANGE;
    }
    if (m->cartridge_family > PHX_CART_FAMILY_MICROFLUIDIC ||
        m->detection_family > PHX_DETECTION_TIME_RESOLVED_FLUORESCENCE) {
        return PHX_CART_ERR_RANGE;
    }
    for (uint8_t si = 0; si < m->strip_count; ++si) {
        const phx_cart_strip_t *s = &m->strips[si];
        if (s->control_marker_count > PHX_CART_MAX_CONTROL_MARKERS ||
            s->assay_count > PHX_CART_MAX_ASSAYS) {
            return PHX_CART_ERR_RANGE;
        }
        for (uint8_t ai = 0; ai < s->assay_count; ++ai) {
            const phx_cart_assay_t *a = &s->assays[ai];
            if (a->test_marker_count > PHX_CART_MAX_TEST_MARKERS ||
                a->range_count > PHX_CART_MAX_RANGES) {
                return PHX_CART_ERR_RANGE;
            }
            if (!phx_cart_algorithm_valid(a->algorithm)) {
                return PHX_CART_ERR_RANGE;
            }
            for (uint8_t ri = 0; ri < a->range_count; ++ri) {
                if (a->ranges[ri].result_code > 0x3Fu) {
                    return PHX_CART_ERR_RANGE;
                }
            }
        }
    }
    return PHX_CART_OK;
}

void phx_cart_metadata_init(phx_cart_metadata_t *meta) {
    if (!meta) return;
    memset(meta, 0, sizeof(*meta));
    meta->expiration_month = 1u;
    meta->cartridge_family = PHX_CART_FAMILY_CASSETTE;
    meta->detection_family = PHX_DETECTION_COLORIMETRIC;
}

phx_cart_status_t phx_cart_metadata_validate(const phx_cart_metadata_t *meta) {
    if (!meta) return PHX_CART_ERR_NULL;
    return validate_counts(meta);
}

phx_cart_status_t phx_cart_metadata_encoded_size(const phx_cart_metadata_t *meta,
                                                 size_t *size_out) {
    if (!meta || !size_out) return PHX_CART_ERR_NULL;
    phx_cart_status_t valid = validate_counts(meta);
    if (valid != PHX_CART_OK) return valid;

    size_t n = 1u + 2u + 4u + PHX_CART_NAME_LEN + 1u + PHX_CART_LOT_LEN +
               PHX_CART_REF_LEN + 1u + 1u + 1u + 1u;

    for (uint8_t si = 0; si < meta->strip_count; ++si) {
        const phx_cart_strip_t *s = &meta->strips[si];
        n += 1u + 2u + 2u + 2u + 2u + 2u;
        n += (size_t)s->control_marker_count * 3u;
        n += 1u;
        for (uint8_t ai = 0; ai < s->assay_count; ++ai) {
            const phx_cart_assay_t *a = &s->assays[ai];
            n += PHX_CART_ASSAY_CODE_LEN + 1u + 1u + 1u + (5u * 4u) + 1u;
            n += (size_t)a->test_marker_count * 3u;
            n += 4u + 1u + 1u;
            n += (size_t)a->range_count * (4u + 1u);
        }
    }

    *size_out = n + 2u; /* CRC footer */
    return PHX_CART_OK;
}

static uint8_t force_even_u8(uint8_t value) {
    if ((value & 1u) == 0u) return value;
    if (value >= 254u) return 254u;
    return (uint8_t)(value + 1u);
}

static uint8_t marker_deviation_from_size(uint8_t size) {
    uint16_t rounded = (uint16_t)(((uint16_t)size * 3u + 1u) / 2u);
    if ((rounded & 1u) != 0u) rounded++;
    if (rounded > 254u) rounded = 254u;
    return (uint8_t)rounded;
}

static phx_cart_status_t encode_marker(phx_writer_t *w,
                                       const phx_cart_marker_t *m,
                                       phx_cart_family_t cartridge_family) {
    phx_cart_status_t s = put_u8(w, force_even_u8(m->left));
    if (s != PHX_CART_OK) return s;
    uint8_t deviation = cartridge_family == PHX_CART_FAMILY_DRY_CHEMISTRY
                            ? 0u
                            : marker_deviation_from_size(m->size);
    s = put_u8(w, deviation);
    if (s != PHX_CART_OK) return s;
    return put_u8(w, force_even_u8(m->size));
}

static phx_cart_status_t decode_marker(phx_reader_t *r, phx_cart_marker_t *m) {
    phx_cart_status_t s = get_u8(r, &m->left);
    if (s != PHX_CART_OK) return s;
    s = get_u8(r, &m->deviation);
    if (s != PHX_CART_OK) return s;
    return get_u8(r, &m->size);
}

phx_cart_status_t phx_cart_metadata_encode(const phx_cart_metadata_t *meta,
                                           uint8_t *buf,
                                           size_t cap,
                                           size_t *written_out) {
    if (!meta || !buf) return PHX_CART_ERR_NULL;
    size_t needed = 0;
    phx_cart_status_t s = phx_cart_metadata_encoded_size(meta, &needed);
    if (s != PHX_CART_OK) return s;
    if (cap < needed) return PHX_CART_ERR_BUFFER_TOO_SMALL;

    phx_writer_t w = { .buf = buf, .cap = cap, .pos = 0u };
    s = put_u8(&w, PHX_CART_BINARY_VERSION);
    if (s != PHX_CART_OK) return s;
    size_t payload_len_pos = w.pos;
    s = put_u16(&w, 0u);
    if (s != PHX_CART_OK) return s;
    s = put_u32(&w, meta->metadata_id);
    if (s != PHX_CART_OK) return s;
    s = put_fixed_string(&w, meta->name, PHX_CART_NAME_LEN);
    if (s != PHX_CART_OK) return s;
    s = put_u8(&w, meta->manufacturer_ref);
    if (s != PHX_CART_OK) return s;
    s = put_fixed_string(&w, meta->lot, PHX_CART_LOT_LEN);
    if (s != PHX_CART_OK) return s;
    s = put_fixed_string(&w, meta->ref_number, PHX_CART_REF_LEN);
    if (s != PHX_CART_OK) return s;
    s = put_u8(&w, meta->expiration_year);
    if (s != PHX_CART_OK) return s;
    s = put_u8(&w, meta->expiration_month);
    if (s != PHX_CART_OK) return s;
    s = put_u8(&w, pack_detection_byte(meta->cartridge_family, meta->detection_family));
    if (s != PHX_CART_OK) return s;
    s = put_u8(&w, meta->strip_count);
    if (s != PHX_CART_OK) return s;

    for (uint8_t si = 0; si < meta->strip_count; ++si) {
        const phx_cart_strip_t *strip = &meta->strips[si];
        s = put_u8(&w, strip->control_marker_count);
        if (s != PHX_CART_OK) return s;
        s = put_s16(&w, strip->roi_x_mm100);
        if (s != PHX_CART_OK) return s;
        s = put_s16(&w, strip->roi_y_mm100);
        if (s != PHX_CART_OK) return s;
        s = put_s16(&w, strip->roi_w_mm100);
        if (s != PHX_CART_OK) return s;
        s = put_s16(&w, strip->roi_h_mm100);
        if (s != PHX_CART_OK) return s;
        s = put_u16(&w, strip->threshold);
        if (s != PHX_CART_OK) return s;
        for (uint8_t ci = 0; ci < strip->control_marker_count; ++ci) {
            s = encode_marker(&w, &strip->controls[ci], meta->cartridge_family);
            if (s != PHX_CART_OK) return s;
        }
        s = put_u8(&w, strip->assay_count);
        if (s != PHX_CART_OK) return s;
        for (uint8_t ai = 0; ai < strip->assay_count; ++ai) {
            const phx_cart_assay_t *assay = &strip->assays[ai];
            s = put_fixed_string(&w, assay->code, PHX_CART_ASSAY_CODE_LEN);
            if (s != PHX_CART_OK) return s;
            s = put_u8(&w, assay->exposure);
            if (s != PHX_CART_OK) return s;
            s = put_u8(&w, assay->expiration);
            if (s != PHX_CART_OK) return s;
            s = put_u8(&w, assay->algorithm);
            if (s != PHX_CART_OK) return s;
            for (uint8_t k = 0; k < 5u; ++k) {
                s = put_f32(&w, assay->coefficients[k]);
                if (s != PHX_CART_OK) return s;
            }
            s = put_u8(&w, assay->test_marker_count);
            if (s != PHX_CART_OK) return s;
            for (uint8_t ti = 0; ti < assay->test_marker_count; ++ti) {
                s = encode_marker(&w, &assay->test_markers[ti], meta->cartridge_family);
                if (s != PHX_CART_OK) return s;
            }
            s = put_f32(&w, assay->low_boundary);
            if (s != PHX_CART_OK) return s;
            s = put_u8(&w, assay->measure_unit);
            if (s != PHX_CART_OK) return s;
            s = put_u8(&w, assay->range_count);
            if (s != PHX_CART_OK) return s;
            for (uint8_t ri = 0; ri < assay->range_count; ++ri) {
                s = put_f32(&w, assay->ranges[ri].high_boundary);
                if (s != PHX_CART_OK) return s;
                s = put_u8(&w, pack_result_byte(&assay->ranges[ri]));
                if (s != PHX_CART_OK) return s;
            }
        }
    }

    uint16_t payload_len = (uint16_t)(w.pos - 1u);
    buf[payload_len_pos] = (uint8_t)(payload_len & 0xFFu);
    buf[payload_len_pos + 1u] = (uint8_t)((payload_len >> 8) & 0xFFu);
    uint16_t crc = phx_cart_crc16_xmodem(buf, w.pos);
    s = put_u16(&w, crc);
    if (s != PHX_CART_OK) return s;
    if (written_out) *written_out = w.pos;
    return PHX_CART_OK;
}

phx_cart_status_t phx_cart_metadata_total_length_from_header(const uint8_t *buf,
                                                             size_t len,
                                                             size_t *total_len_out) {
    if (!buf || !total_len_out) return PHX_CART_ERR_NULL;
    if (len < 3u) return PHX_CART_ERR_LENGTH;
    if (buf[0] != PHX_CART_BINARY_VERSION) return PHX_CART_ERR_UNSUPPORTED_VERSION;
    uint16_t payload_len = (uint16_t)buf[1] | ((uint16_t)buf[2] << 8);
    size_t total_len = (size_t)payload_len + 3u;
    *total_len_out = total_len;
    if (total_len > len) return PHX_CART_ERR_TRUNCATED;
    return PHX_CART_OK;
}

phx_cart_status_t phx_cart_metadata_decode(const uint8_t *buf,
                                           size_t len,
                                           phx_cart_metadata_t *out) {
    if (!buf || !out) return PHX_CART_ERR_NULL;
    if (len < 1u + 2u + 2u) return PHX_CART_ERR_LENGTH;

    uint16_t stored_crc = (uint16_t)buf[len - 2u] | ((uint16_t)buf[len - 1u] << 8);
    uint16_t actual_crc = phx_cart_crc16_xmodem(buf, len - 2u);
    if (stored_crc != actual_crc) return PHX_CART_ERR_CRC;

    phx_reader_t r = { .buf = buf, .len = len - 2u, .pos = 0u };
    phx_cart_metadata_t m;
    phx_cart_metadata_init(&m);

    uint8_t version = 0;
    phx_cart_status_t s = get_u8(&r, &version);
    if (s != PHX_CART_OK) return s;
    if (version != PHX_CART_BINARY_VERSION) return PHX_CART_ERR_UNSUPPORTED_VERSION;
    uint16_t payload_len = 0;
    s = get_u16(&r, &payload_len);
    if (s != PHX_CART_OK) return s;
    if ((size_t)payload_len != r.len - 1u) return PHX_CART_ERR_LENGTH;

    s = get_u32(&r, &m.metadata_id);
    if (s != PHX_CART_OK) return s;
    s = get_fixed_string(&r, m.name, sizeof(m.name), PHX_CART_NAME_LEN);
    if (s != PHX_CART_OK) return s;
    s = get_u8(&r, &m.manufacturer_ref);
    if (s != PHX_CART_OK) return s;
    s = get_fixed_string(&r, m.lot, sizeof(m.lot), PHX_CART_LOT_LEN);
    if (s != PHX_CART_OK) return s;
    s = get_fixed_string(&r, m.ref_number, sizeof(m.ref_number), PHX_CART_REF_LEN);
    if (s != PHX_CART_OK) return s;
    s = get_u8(&r, &m.expiration_year);
    if (s != PHX_CART_OK) return s;
    s = get_u8(&r, &m.expiration_month);
    if (s != PHX_CART_OK) return s;
    uint8_t detection = 0;
    s = get_u8(&r, &detection);
    if (s != PHX_CART_OK) return s;
    s = unpack_detection_byte(detection, &m.cartridge_family, &m.detection_family);
    if (s != PHX_CART_OK) return s;
    s = get_u8(&r, &m.strip_count);
    if (s != PHX_CART_OK) return s;
    if (m.strip_count == 0u || m.strip_count > PHX_CART_MAX_STRIPS) {
        return PHX_CART_ERR_RANGE;
    }

    for (uint8_t si = 0; si < m.strip_count; ++si) {
        phx_cart_strip_t *strip = &m.strips[si];
        s = get_u8(&r, &strip->control_marker_count);
        if (s != PHX_CART_OK) return s;
        if (strip->control_marker_count > PHX_CART_MAX_CONTROL_MARKERS) {
            return PHX_CART_ERR_RANGE;
        }
        s = get_s16(&r, &strip->roi_x_mm100);
        if (s != PHX_CART_OK) return s;
        s = get_s16(&r, &strip->roi_y_mm100);
        if (s != PHX_CART_OK) return s;
        s = get_s16(&r, &strip->roi_w_mm100);
        if (s != PHX_CART_OK) return s;
        s = get_s16(&r, &strip->roi_h_mm100);
        if (s != PHX_CART_OK) return s;
        s = get_u16(&r, &strip->threshold);
        if (s != PHX_CART_OK) return s;
        for (uint8_t ci = 0; ci < strip->control_marker_count; ++ci) {
            s = decode_marker(&r, &strip->controls[ci]);
            if (s != PHX_CART_OK) return s;
        }
        s = get_u8(&r, &strip->assay_count);
        if (s != PHX_CART_OK) return s;
        if (strip->assay_count > PHX_CART_MAX_ASSAYS) return PHX_CART_ERR_RANGE;
        for (uint8_t ai = 0; ai < strip->assay_count; ++ai) {
            phx_cart_assay_t *assay = &strip->assays[ai];
            s = get_fixed_string(&r, assay->code, sizeof(assay->code),
                                 PHX_CART_ASSAY_CODE_LEN);
            if (s != PHX_CART_OK) return s;
            s = get_u8(&r, &assay->exposure);
            if (s != PHX_CART_OK) return s;
            s = get_u8(&r, &assay->expiration);
            if (s != PHX_CART_OK) return s;
            s = get_u8(&r, &assay->algorithm);
            if (s != PHX_CART_OK) return s;
            for (uint8_t k = 0; k < 5u; ++k) {
                s = get_f32(&r, &assay->coefficients[k]);
                if (s != PHX_CART_OK) return s;
            }
            s = get_u8(&r, &assay->test_marker_count);
            if (s != PHX_CART_OK) return s;
            if (assay->test_marker_count > PHX_CART_MAX_TEST_MARKERS) {
                return PHX_CART_ERR_RANGE;
            }
            for (uint8_t ti = 0; ti < assay->test_marker_count; ++ti) {
                s = decode_marker(&r, &assay->test_markers[ti]);
                if (s != PHX_CART_OK) return s;
            }
            s = get_f32(&r, &assay->low_boundary);
            if (s != PHX_CART_OK) return s;
            s = get_u8(&r, &assay->measure_unit);
            if (s != PHX_CART_OK) return s;
            s = get_u8(&r, &assay->range_count);
            if (s != PHX_CART_OK) return s;
            if (assay->range_count > PHX_CART_MAX_RANGES) return PHX_CART_ERR_RANGE;
            for (uint8_t ri = 0; ri < assay->range_count; ++ri) {
                s = get_f32(&r, &assay->ranges[ri].high_boundary);
                if (s != PHX_CART_OK) return s;
                uint8_t packed_result = 0;
                s = get_u8(&r, &packed_result);
                if (s != PHX_CART_OK) return s;
                unpack_result_byte(packed_result, &assay->ranges[ri]);
            }
        }
    }

    if (r.pos != r.len) return PHX_CART_ERR_LENGTH;
    s = validate_counts(&m);
    if (s != PHX_CART_OK) return s;
    *out = m;
    return PHX_CART_OK;
}

static void unix_to_utc_year_month(int64_t unix_seconds, int *year, int *month) {
    int64_t z = unix_seconds / 86400;
    z += 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    uint32_t doe = (uint32_t)(z - era * 146097);                         /* [0, 146096] */
    uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; /* [0, 399] */
    int y = (int)yoe + (int)era * 400;
    uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    uint32_t mp = (5 * doy + 2) / 153;
    int m = (int)mp + (mp < 10 ? 3 : -9);
    y += (m <= 2);
    if (year) *year = y;
    if (month) *month = m;
}

bool phx_cart_metadata_is_expired(const phx_cart_metadata_t *meta,
                                  int64_t unix_seconds) {
    if (!meta || unix_seconds <= 0) return false;
    if (meta->expiration_month < 1u || meta->expiration_month > 12u) return false;

    int year = 0;
    int month = 0;
    unix_to_utc_year_month(unix_seconds, &year, &month);
    int exp_year = 2000 + (int)meta->expiration_year;
    int exp_month = (int)meta->expiration_month;
    return year > exp_year || (year == exp_year && month > exp_month);
}

uint16_t phx_cart_crc16_xmodem(const uint8_t *data, size_t len) {
    if (!data && len > 0u) return 0u;
    uint16_t crc = 0u;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint16_t)data[i] << 8;
        for (uint8_t bit = 0; bit < 8u; ++bit) {
            if ((crc & 0x8000u) != 0u) {
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

const char *phx_cart_status_str(phx_cart_status_t status) {
    switch (status) {
        case PHX_CART_OK:                      return "OK";
        case PHX_CART_ERR_NULL:                return "NULL_INPUT";
        case PHX_CART_ERR_BUFFER_TOO_SMALL:    return "BUFFER_TOO_SMALL";
        case PHX_CART_ERR_UNSUPPORTED_VERSION: return "UNSUPPORTED_VERSION";
        case PHX_CART_ERR_LENGTH:              return "LENGTH";
        case PHX_CART_ERR_CRC:                 return "CRC";
        case PHX_CART_ERR_RANGE:               return "RANGE";
        case PHX_CART_ERR_TRUNCATED:           return "TRUNCATED";
        default:                               return "UNKNOWN";
    }
}
