#include <stdio.h>
#include <string.h>

#include "phx_calibration_store.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

/* ---------- phx_calibration_store_pack / unpack round trip ---------- */

static void test_calibration_pack_roundtrip(void) {
    phx_calibration_t cal_in = {
        .valid = true,
        .x_bias = 653.0f,
        .y_bias = 388.0f,
        .scale_factor = 0.036398466f,
        .color_matrix = {
             1.10f, -0.05f,  0.01f,
            -0.04f,  1.08f, -0.02f,
             0.03f, -0.01f,  1.05f,
        },
    };
    uint8_t buf[PHX_CAL_STORE_BLOB_BYTES];
    size_t written = 0;
    esp_err_t e = phx_calibration_store_pack(&cal_in, buf, sizeof(buf), &written);
    expect_true(e == ESP_OK, "calibration pack OK");
    expect_true(written == PHX_CAL_STORE_BLOB_BYTES,
                "calibration pack length matches blob size");

    phx_calibration_t cal_out;
    memset(&cal_out, 0, sizeof(cal_out));
    e = phx_calibration_store_unpack(buf, written, &cal_out);
    expect_true(e == ESP_OK, "calibration unpack OK");

    expect_true(cal_out.valid == cal_in.valid, "valid flag round-trip");
    expect_true(cal_out.x_bias == cal_in.x_bias, "x_bias round-trip");
    expect_true(cal_out.y_bias == cal_in.y_bias, "y_bias round-trip");
    expect_true(cal_out.scale_factor == cal_in.scale_factor,
                "scale_factor round-trip");
    for (int i = 0; i < 9; ++i) {
        expect_true(cal_out.color_matrix[i] == cal_in.color_matrix[i],
                    "color_matrix element round-trip");
    }
}

/* ---------- CRC32 corruption detection ---------- */

static void test_calibration_crc_rejects_tamper(void) {
    phx_calibration_t cal_in = { .valid = true, .x_bias = 1.0f,
                                  .y_bias = 2.0f, .scale_factor = 0.5f };
    uint8_t buf[PHX_CAL_STORE_BLOB_BYTES];
    size_t written = 0;
    phx_calibration_store_pack(&cal_in, buf, sizeof(buf), &written);

    /* Flip one bit in the middle of the blob. */
    buf[12] ^= 0x01;

    phx_calibration_t cal_out;
    esp_err_t e = phx_calibration_store_unpack(buf, written, &cal_out);
    expect_true(e == ESP_ERR_INVALID_CRC,
                "tampered blob rejected by CRC32");
}

static void test_calibration_version_rejection(void) {
    phx_calibration_t cal_in = { .valid = true };
    uint8_t buf[PHX_CAL_STORE_BLOB_BYTES];
    size_t written = 0;
    phx_calibration_store_pack(&cal_in, buf, sizeof(buf), &written);

    /* Corrupt the version word. */
    buf[0] = 0xFF; buf[1] = 0xEE;
    /* Recompute CRC over corrupted region to isolate the version-error
     * path from the CRC-error path. */
    uint32_t crc = phx_crc32(buf, written - 4);
    buf[written - 4] = (uint8_t)(crc & 0xFF);
    buf[written - 3] = (uint8_t)((crc >> 8) & 0xFF);
    buf[written - 2] = (uint8_t)((crc >> 16) & 0xFF);
    buf[written - 1] = (uint8_t)((crc >> 24) & 0xFF);

    phx_calibration_t cal_out;
    esp_err_t e = phx_calibration_store_unpack(buf, written, &cal_out);
    expect_true(e == ESP_ERR_INVALID_VERSION,
                "unsupported version rejected");
}

/* ---------- CRC32 known answer ---------- */

static void test_crc32_known_answer(void) {
    /* Standard CRC32 test vector: "123456789" → 0xCBF43926 (reflected) */
    const uint8_t input[] = "123456789";
    uint32_t crc = phx_crc32(input, 9);
    expect_true(crc == 0xCBF43926u, "CRC32 known vector");
}

int main(void) {
    test_calibration_pack_roundtrip();
    test_calibration_crc_rejects_tamper();
    test_calibration_version_rejection();
    test_crc32_known_answer();

    if (failures) {
        fprintf(stderr, "%d store/sig test(s) failed\n", failures);
        return 1;
    }
    puts("store + sig tests passed");
    return 0;
}
