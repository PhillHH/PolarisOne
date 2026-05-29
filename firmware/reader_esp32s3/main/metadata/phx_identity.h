#pragma once

/*
 * Polaris One identity layer (clean-room).
 *
 * This module does not decode pixels from a barcode image. It normalises the
 * decoded payload string from a future Code128/DataMatrix/QR scanner, or the
 * already-decoded NFC cartridge metadata, into one deterministic identity
 * object for factory QC, periodic QC, audit and LIMS export.
 *
 * Regulatory scope: traceability plumbing only. No patient data, no diagnosis,
 * no AI, no clinical interpretation.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "phx_cartridge_metadata.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_ID_RAW_MAX     128u
#define PHX_ID_GTIN_MAX    14u
#define PHX_ID_LOT_MAX     24u
#define PHX_ID_SERIAL_MAX  32u
#define PHX_ID_REF_MAX     24u

typedef enum {
    PHX_ID_OK = 0,
    PHX_ID_ERR_NULL,
    PHX_ID_ERR_EMPTY,
    PHX_ID_ERR_FORMAT,
    PHX_ID_ERR_BUFFER_TOO_SMALL,
} phx_identity_status_t;

typedef enum {
    PHX_ID_SYM_UNKNOWN = 0,
    PHX_ID_SYM_CODE128,
    PHX_ID_SYM_DATAMATRIX,
    PHX_ID_SYM_QR,
    PHX_ID_SYM_NFC_METADATA,
} phx_identity_symbology_t;

typedef enum {
    PHX_ID_ROLE_UNKNOWN = 0,
    PHX_ID_ROLE_READER_STICKER,
    PHX_ID_ROLE_PCB_BOTTOM,
    PHX_ID_ROLE_PCB_TOP,
    PHX_ID_ROLE_PCB_CAMERA,
    PHX_ID_ROLE_CARTRIDGE,
} phx_identity_role_t;

typedef enum {
    PHX_ID_CART_UNKNOWN = 0,
    PHX_ID_CART_PATIENT,
    PHX_ID_CART_QC_COLORIMETRIC,
    PHX_ID_CART_QC_FLUORESCENT,
} phx_identity_cartridge_type_t;

typedef enum {
    PHX_ID_EXPECT_ANY = 0,
    PHX_ID_EXPECT_PATIENT,
    PHX_ID_EXPECT_QC_ANY,
    PHX_ID_EXPECT_QC_COLORIMETRIC,
    PHX_ID_EXPECT_QC_FLUORESCENT,
} phx_identity_cartridge_expect_t;

typedef enum {
    PHX_ID_ACCEPT_OK = 0,
    PHX_ID_ACCEPT_MISSING,
    PHX_ID_ACCEPT_INVALID,
    PHX_ID_ACCEPT_EXPIRED,
    PHX_ID_ACCEPT_WRONG_TYPE,
} phx_identity_acceptance_t;

typedef struct {
    phx_identity_symbology_t       symbology;
    phx_identity_role_t            role;
    phx_identity_cartridge_type_t  cartridge_type;
    bool                           gs1;
    char                           raw[PHX_ID_RAW_MAX + 1u];
    char                           gtin[PHX_ID_GTIN_MAX + 1u];
    char                           lot[PHX_ID_LOT_MAX + 1u];
    char                           serial[PHX_ID_SERIAL_MAX + 1u];
    char                           ref[PHX_ID_REF_MAX + 1u];
    bool                           has_expiry;
    uint16_t                       expiry_year;
    uint8_t                        expiry_month;
    uint8_t                        expiry_day;   /* 0 means month-only expiry */
} phx_identity_t;

typedef struct {
    phx_identity_acceptance_t       acceptance;
    phx_identity_cartridge_expect_t expected;
    phx_identity_cartridge_type_t   actual_type;
    bool                            expired;
    bool                            qc_run;
} phx_identity_cartridge_check_t;

void phx_identity_init(phx_identity_t *id);

phx_identity_status_t phx_identity_parse(phx_identity_symbology_t symbology,
                                         const char *payload,
                                         phx_identity_t *out);

phx_identity_status_t phx_identity_from_metadata(const phx_cart_metadata_t *meta,
                                                 phx_identity_t *out);

bool phx_identity_is_expired_date(const phx_identity_t *id,
                                  uint16_t current_year,
                                  uint8_t current_month,
                                  uint8_t current_day);

phx_identity_cartridge_check_t
phx_identity_check_cartridge(const phx_identity_t *id,
                             phx_identity_cartridge_expect_t expected,
                             uint16_t current_year,
                             uint8_t current_month,
                             uint8_t current_day);

phx_identity_status_t phx_identity_to_json(const phx_identity_t *id,
                                           char *buf,
                                           size_t cap,
                                           size_t *written_out);

phx_identity_status_t
phx_identity_cartridge_check_to_json(const phx_identity_cartridge_check_t *check,
                                     char *buf,
                                     size_t cap,
                                     size_t *written_out);

const char *phx_identity_status_str(phx_identity_status_t s);
const char *phx_identity_symbology_str(phx_identity_symbology_t s);
const char *phx_identity_role_str(phx_identity_role_t r);
const char *phx_identity_cartridge_type_str(phx_identity_cartridge_type_t t);
const char *phx_identity_expect_str(phx_identity_cartridge_expect_t e);
const char *phx_identity_acceptance_str(phx_identity_acceptance_t a);

#ifdef __cplusplus
}
#endif
