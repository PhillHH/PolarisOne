#include <stdio.h>
#include <string.h>

#include "phoenix_envelope.h"
#include "phoenix_error_compat.h"
#include "phoenix_protocol.h"
#include "phx_cartridge_metadata.h"

static int failures;
enum { PHX_CART_TEST_DETECTION_BYTE_OFFSET = 50 };

static void expect_true(int condition, const char *name) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static void test_envelope(void) {
    const char *json = "{\"reqId\":\"r1\",\"method\":\"phx_device_status\",\"params\":{\"x\":1}}";
    phx_request_t req;
    phx_env_status_t st = phx_envelope_parse_request(json, strlen(json), &req);
    expect_true(st == PHX_ENV_OK, "envelope parse status");
    expect_true(strcmp(req.req_id, "r1") == 0, "envelope req id");
    expect_true(strcmp(req.method, "phx_device_status") == 0, "envelope method");
    expect_true(req.has_params && req.params_len == strlen("{\"x\":1}"), "envelope params");

    char out[512];
    int n = phx_envelope_emit_error(out, sizeof(out),
                                    "r\"2", "BAD\\CODE", "bad\nmessage",
                                    "dev\"1", "reader");
    expect_true(n > 0, "envelope emit error return");
    expect_true(strstr(out, "\"reqId\":\"r\\\"2\"") != NULL, "envelope escape req id");
    expect_true(strstr(out, "BAD\\\\CODE") != NULL, "envelope escape code");
    expect_true(strstr(out, "bad\\nmessage") != NULL, "envelope escape message");

    n = phx_envelope_emit_error(out, sizeof(out),
                                "r3", "771", "unsupported metadata",
                                "dev1", "reader");
    expect_true(n > 0, "envelope emit compat error return");
    expect_true(strstr(out, "\"code\":\"CARTRIDGE_UNSUPPORTED\"") != NULL,
                "legacy numeric maps to stable error");
    expect_true(strstr(out, "\"legacyCode\":771") != NULL,
                "legacy numeric emitted as compatibility metadata");
    expect_true(strstr(out, "\"legacyAlias\":\"unsupportedLftInfoVersion\"") != NULL,
                "legacy alias emitted as compatibility metadata");
}

static void test_error_compat(void) {
    const phx_error_compat_t *m = phx_error_compat_lookup("13059");
    expect_true(m && strcmp(m->phoenix_code, PHX_ERR_TIMEOUT) == 0,
                "legacy NFC timeout maps to TIMEOUT");
    expect_true(m && m->legacy_code == 13059, "legacy NFC timeout code retained");

    m = phx_error_compat_lookup("cartridgeCannotReadData");
    expect_true(m && strcmp(m->phoenix_code, PHX_ERR_IO_ERROR) == 0,
                "legacy cartridge read alias maps to IO_ERROR");

    m = phx_error_compat_lookup("cartridgeExpired");
    expect_true(m && strcmp(m->phoenix_code, PHX_ERR_CARTRIDGE_EXPIRED) == 0,
                "legacy cartridge expired alias maps to stable cartridge error");

    expect_true(strcmp(phx_error_stable_code("noControlLineFound"),
                       PHX_ERR_CONTROL_FAILED) == 0,
                "legacy no-control alias maps to CONTROL_FAILED");
    expect_true(strcmp(phx_error_stable_code("SOME_NEW_ERROR"),
                       "SOME_NEW_ERROR") == 0,
                "unknown errors pass through unchanged");
}

static void test_cartridge_metadata(void) {
    const uint8_t crc_input[] = "123456789";
    expect_true(phx_cart_crc16_xmodem(crc_input, 9) == 0x31C3,
                "crc16/xmodem known vector");

    phx_cart_metadata_t meta;
    phx_cart_metadata_init(&meta);
    strncpy(meta.name, "PHX", sizeof(meta.name) - 1);
    strncpy(meta.lot, "L1", sizeof(meta.lot) - 1);
    strncpy(meta.ref_number, "R1", sizeof(meta.ref_number) - 1);
    meta.expiration_year = 26;
    meta.expiration_month = 12;
    meta.cartridge_family = PHX_CART_FAMILY_DIPSTICK;
    meta.detection_family = PHX_DETECTION_FLUORESCENCE;
    meta.strip_count = 1;
    meta.strips[0].control_marker_count = 1;
    meta.strips[0].controls[0] = (phx_cart_marker_t){ .left = 181, .deviation = 12, .size = 20 };
    meta.strips[0].roi_w_mm100 = 6000;
    meta.strips[0].roi_h_mm100 = 800;
    meta.strips[0].assay_count = 1;
    phx_cart_assay_t *assay = &meta.strips[0].assays[0];
    strncpy(assay->code, "T", sizeof(assay->code) - 1);
    assay->algorithm = phx_cart_algorithm_pack(PHX_CART_ALGO_KIND_5PL,
                                               PHX_CART_ALGO_CHANNEL_BLUE,
                                               true);
    assay->coefficients[0] = 1.0f;
    assay->test_marker_count = 1;
    assay->test_markers[0] = (phx_cart_marker_t){ .left = 71, .deviation = 12, .size = 21 };
    assay->range_count = 1;
    assay->ranges[0] = (phx_cart_range_t){
        .high_boundary = 1.0f,
        .result_code = 2,
        .hide_concentration = true,
        .is_normal = true
    };

    uint8_t encoded[256];
    size_t written = 0;
    phx_cart_status_t st = phx_cart_metadata_encode(&meta, encoded, sizeof(encoded), &written);
    expect_true(st == PHX_CART_OK, "cartridge encode");
    expect_true(written > 20, "cartridge encoded length");
    expect_true(encoded[PHX_CART_TEST_DETECTION_BYTE_OFFSET] ==
                    (uint8_t)(PHX_CART_CAMERA_BRIGHTNESS_CART_DIPSTICK |
                              PHX_CART_CAMERA_BRIGHTNESS_DET_FLUORESCENCE),
                "cartridge exact cameraBrightness byte");
    expect_true(phx_cart_algorithm_valid(assay->algorithm),
                "cartridge bit-encoded algorithm valid");

    size_t header_len = 0;
    st = phx_cart_metadata_total_length_from_header(encoded, written, &header_len);
    expect_true(st == PHX_CART_OK && header_len == written, "cartridge header length exact");

    uint8_t padded[260];
    memcpy(padded, encoded, written);
    memset(padded + written, 0, sizeof(padded) - written);
    st = phx_cart_metadata_total_length_from_header(padded, written + 4, &header_len);
    expect_true(st == PHX_CART_OK && header_len == written, "cartridge header length trims padding");

    phx_cart_metadata_t decoded;
    st = phx_cart_metadata_decode(encoded, written, &decoded);
    expect_true(st == PHX_CART_OK, "cartridge decode");
    expect_true(strcmp(decoded.name, "PHX") == 0, "cartridge name roundtrip");
    expect_true(decoded.cartridge_family == PHX_CART_FAMILY_DIPSTICK,
                "cartridge family exact decode");
    expect_true(decoded.detection_family == PHX_DETECTION_FLUORESCENCE,
                "cartridge detection exact decode");
    expect_true(decoded.strip_count == 1, "cartridge strip count");
    expect_true(decoded.strips[0].controls[0].left == 182,
                "cartridge marker left force even");
    expect_true(decoded.strips[0].controls[0].deviation == 30,
                "cartridge marker deviation from size");
    expect_true(decoded.strips[0].assays[0].algorithm == (uint8_t)0x8E,
                "cartridge algorithm byte roundtrip");
    expect_true(decoded.strips[0].assays[0].test_markers[0].left == 72,
                "cartridge test marker left force even");
    expect_true(decoded.strips[0].assays[0].test_markers[0].deviation == 32,
                "cartridge test marker deviation rounded even");
    expect_true(decoded.strips[0].assays[0].test_markers[0].size == 22,
                "cartridge test marker size force even");
    expect_true(decoded.strips[0].assays[0].ranges[0].is_normal, "cartridge result flag");
    expect_true(decoded.strips[0].assays[0].ranges[0].hide_concentration,
                "cartridge hide concentration flag");
    expect_true(encoded[written - 3] == (uint8_t)(2u | 0x40u | 0x80u),
                "cartridge result flag bit layout");
    expect_true(!phx_cart_metadata_is_expired(&decoded, 1767225600),
                "cartridge expiry before expiry year");
    expect_true(!phx_cart_metadata_is_expired(&decoded, 1798675200),
                "cartridge expiry valid through month end");
    expect_true(phx_cart_metadata_is_expired(&decoded, 1798761600),
                "cartridge expiry first day after month");
    expect_true(!phx_cart_metadata_is_expired(&decoded, 0),
                "cartridge expiry unknown clock does not decide");

    encoded[written - 1] ^= 0x55;
    st = phx_cart_metadata_decode(encoded, written, &decoded);
    expect_true(st == PHX_CART_ERR_CRC, "cartridge crc failure");

    meta.cartridge_family = PHX_CART_FAMILY_DRY_CHEMISTRY;
    meta.detection_family = PHX_DETECTION_TIME_RESOLVED_FLUORESCENCE;
    st = phx_cart_metadata_encode(&meta, encoded, sizeof(encoded), &written);
    expect_true(st == PHX_CART_OK, "cartridge dry chemistry encode");
    expect_true(encoded[PHX_CART_TEST_DETECTION_BYTE_OFFSET] ==
                    (uint8_t)(PHX_CART_CAMERA_BRIGHTNESS_CART_DRY_CHEM |
                              PHX_CART_CAMERA_BRIGHTNESS_DET_TRF),
                "cartridge dry chemistry exact cameraBrightness byte");
    st = phx_cart_metadata_decode(encoded, written, &decoded);
    expect_true(st == PHX_CART_OK, "cartridge dry chemistry decode");
    expect_true(decoded.strips[0].controls[0].deviation == 0,
                "cartridge dry chemistry marker deviation zero");

    meta.cartridge_family = PHX_CART_FAMILY_DIPSTICK;
    meta.detection_family = PHX_DETECTION_FLUORESCENCE;
    assay->algorithm = 0x72;
    st = phx_cart_metadata_encode(&meta, encoded, sizeof(encoded), &written);
    expect_true(st == PHX_CART_ERR_RANGE, "cartridge invalid algorithm rejected");
}

int main(void) {
    test_envelope();
    test_error_compat();
    test_cartridge_metadata();
    if (failures) {
        fprintf(stderr, "%d host codec test(s) failed\n", failures);
        return 1;
    }
    puts("host codec tests passed");
    return 0;
}
