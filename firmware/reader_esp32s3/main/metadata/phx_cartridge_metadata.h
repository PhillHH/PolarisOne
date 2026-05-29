#pragma once

/*
 * Phoenix cartridge metadata codec — clean-room implementation.
 *
 * Packs and unpacks the compact NFC/storage payload described in
 * docs/CARTRIDGE_METADATA_SPEC.md. This module is transport-neutral:
 * NFC, USB fallback storage, and factory tools can all use the same
 * validated binary representation.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_CART_BINARY_VERSION 4u

#define PHX_CART_NAME_LEN       20u
#define PHX_CART_LOT_LEN        10u
#define PHX_CART_REF_LEN        10u
#define PHX_CART_ASSAY_CODE_LEN 10u

#define PHX_CART_MAX_STRIPS            4u
#define PHX_CART_MAX_CONTROL_MARKERS   8u
#define PHX_CART_MAX_ASSAYS            8u
#define PHX_CART_MAX_TEST_MARKERS      8u
#define PHX_CART_MAX_RANGES            8u

#define PHX_CART_CAMERA_BRIGHTNESS_CART_CASSETTE     0x00u
#define PHX_CART_CAMERA_BRIGHTNESS_CART_DIPSTICK     0x08u
#define PHX_CART_CAMERA_BRIGHTNESS_CART_DRY_CHEM     0x10u
#define PHX_CART_CAMERA_BRIGHTNESS_CART_MICROFLUIDIC 0x18u
#define PHX_CART_CAMERA_BRIGHTNESS_CART_MASK         0x18u

#define PHX_CART_CAMERA_BRIGHTNESS_DET_TRF          0x01u
#define PHX_CART_CAMERA_BRIGHTNESS_DET_FLUORESCENCE 0x02u
#define PHX_CART_CAMERA_BRIGHTNESS_DET_COLORIMETRIC 0x04u
#define PHX_CART_CAMERA_BRIGHTNESS_DET_MASK         0x07u

/*
 * DX Studio/Care V4 algorithm byte:
 * bit7 = signal selector, bits2..3 = RGB channel, bits0..1 = observed
 * algorithm kind for cutoff/5PL. Bits4..6 are reserved and must stay zero.
 */
#define PHX_CART_ALGO_KIND_MASK    0x03u
#define PHX_CART_ALGO_KIND_CUTOFF  0x01u
#define PHX_CART_ALGO_KIND_5PL     0x02u

#define PHX_CART_ALGO_CHANNEL_ALL   0x00u
#define PHX_CART_ALGO_CHANNEL_RED   0x04u
#define PHX_CART_ALGO_CHANNEL_GREEN 0x08u
#define PHX_CART_ALGO_CHANNEL_BLUE  0x0Cu
#define PHX_CART_ALGO_CHANNEL_MASK  0x0Cu

#define PHX_CART_ALGO_SIGNAL_RATIO  0x00u
#define PHX_CART_ALGO_SIGNAL_RAW_TL 0x80u
#define PHX_CART_ALGO_SIGNAL_MASK   0x80u
#define PHX_CART_ALGO_RESERVED_MASK 0x70u

typedef enum {
    PHX_CART_OK = 0,
    PHX_CART_ERR_NULL,
    PHX_CART_ERR_BUFFER_TOO_SMALL,
    PHX_CART_ERR_UNSUPPORTED_VERSION,
    PHX_CART_ERR_LENGTH,
    PHX_CART_ERR_CRC,
    PHX_CART_ERR_RANGE,
    PHX_CART_ERR_TRUNCATED,
} phx_cart_status_t;

typedef enum {
    PHX_CART_FAMILY_CASSETTE = 0,
    PHX_CART_FAMILY_DIPSTICK = 1,
    PHX_CART_FAMILY_DRY_CHEMISTRY = 2,
    PHX_CART_FAMILY_MICROFLUIDIC = 3,
} phx_cart_family_t;

typedef enum {
    PHX_DETECTION_COLORIMETRIC = 0,
    PHX_DETECTION_FLUORESCENCE = 1,
    PHX_DETECTION_TIME_RESOLVED_FLUORESCENCE = 2,
} phx_detection_family_t;

typedef struct {
    uint8_t left;
    uint8_t deviation;
    uint8_t size;
} phx_cart_marker_t;

typedef struct {
    float   high_boundary;
    uint8_t result_code;        /* packed into low 6 bits */
    bool    hide_concentration; /* packed into bit 6 */
    bool    is_normal;          /* packed into bit 7 */
} phx_cart_range_t;

typedef struct {
    char code[PHX_CART_ASSAY_CODE_LEN + 1u];
    uint8_t exposure;
    uint8_t expiration;
    uint8_t algorithm;
    float coefficients[5];
    uint8_t test_marker_count;
    phx_cart_marker_t test_markers[PHX_CART_MAX_TEST_MARKERS];
    float low_boundary;
    uint8_t measure_unit;
    uint8_t range_count;
    phx_cart_range_t ranges[PHX_CART_MAX_RANGES];
} phx_cart_assay_t;

typedef struct {
    uint8_t control_marker_count;
    phx_cart_marker_t controls[PHX_CART_MAX_CONTROL_MARKERS];
    int16_t roi_x_mm100;
    int16_t roi_y_mm100;
    int16_t roi_w_mm100;
    int16_t roi_h_mm100;
    uint16_t threshold;
    uint8_t assay_count;
    phx_cart_assay_t assays[PHX_CART_MAX_ASSAYS];
} phx_cart_strip_t;

typedef struct {
    uint32_t metadata_id;
    char name[PHX_CART_NAME_LEN + 1u];
    uint8_t manufacturer_ref;
    char lot[PHX_CART_LOT_LEN + 1u];
    char ref_number[PHX_CART_REF_LEN + 1u];
    uint8_t expiration_year;
    uint8_t expiration_month;
    phx_cart_family_t cartridge_family;
    phx_detection_family_t detection_family;
    uint8_t strip_count;
    phx_cart_strip_t strips[PHX_CART_MAX_STRIPS];
} phx_cart_metadata_t;

void phx_cart_metadata_init(phx_cart_metadata_t *meta);

uint8_t phx_cart_algorithm_pack(uint8_t kind, uint8_t channel, bool raw_signal);

bool phx_cart_algorithm_valid(uint8_t algorithm);

phx_cart_status_t phx_cart_metadata_validate(const phx_cart_metadata_t *meta);

phx_cart_status_t phx_cart_metadata_encoded_size(const phx_cart_metadata_t *meta,
                                                 size_t *size_out);

phx_cart_status_t phx_cart_metadata_encode(const phx_cart_metadata_t *meta,
                                           uint8_t *buf,
                                           size_t cap,
                                           size_t *written_out);

phx_cart_status_t phx_cart_metadata_decode(const uint8_t *buf,
                                           size_t len,
                                           phx_cart_metadata_t *out);

phx_cart_status_t phx_cart_metadata_total_length_from_header(const uint8_t *buf,
                                                             size_t len,
                                                             size_t *total_len_out);

/* Return true when the cartridge expiry month is before the supplied UTC
 * epoch. Expiry is valid through the last day of its month. A missing/invalid
 * clock (unix_seconds <= 0) returns false so the caller can decide whether
 * unknown time is a separate QC policy. */
bool phx_cart_metadata_is_expired(const phx_cart_metadata_t *meta,
                                  int64_t unix_seconds);

uint16_t phx_cart_crc16_xmodem(const uint8_t *data, size_t len);

const char *phx_cart_status_str(phx_cart_status_t status);

#ifdef __cplusplus
}
#endif
