#include <stdio.h>
#include <string.h>

#include "phx_identity.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static void test_gs1_parenthesized_patient_cartridge(void) {
    phx_identity_t id;
    const char *payload = "(01)04251766300002(17)260529(10)LOT26A(21)SN-123";
    expect_true(phx_identity_parse(PHX_ID_SYM_DATAMATRIX, payload, &id) == PHX_ID_OK,
                "parse parenthesized GS1");
    expect_true(id.gs1, "GS1 flag");
    expect_true(id.role == PHX_ID_ROLE_CARTRIDGE, "role cartridge");
    expect_true(id.cartridge_type == PHX_ID_CART_PATIENT, "patient cartridge default");
    expect_true(strcmp(id.gtin, "04251766300002") == 0, "gtin parsed");
    expect_true(strcmp(id.lot, "LOT26A") == 0, "lot parsed");
    expect_true(strcmp(id.serial, "SN-123") == 0, "serial parsed");
    expect_true(id.has_expiry && id.expiry_year == 2026u &&
                id.expiry_month == 5u && id.expiry_day == 29u,
                "expiry parsed");

    phx_identity_cartridge_check_t c =
        phx_identity_check_cartridge(&id, PHX_ID_EXPECT_PATIENT, 2026u, 5u, 29u);
    expect_true(c.acceptance == PHX_ID_ACCEPT_OK, "patient accepted on expiry day");
    c = phx_identity_check_cartridge(&id, PHX_ID_EXPECT_PATIENT, 2026u, 5u, 30u);
    expect_true(c.acceptance == PHX_ID_ACCEPT_EXPIRED, "patient expired after expiry day");
}

static void test_gs1_compact_colorimetric_qc(void) {
    phx_identity_t id;
    const char payload[] =
        "]d201042517663000021725050510QC-C-01" "\x1D" "21DX-MT-QC-C-02";
    expect_true(phx_identity_parse(PHX_ID_SYM_DATAMATRIX, payload, &id) == PHX_ID_OK,
                "parse compact GS1");
    expect_true(id.role == PHX_ID_ROLE_CARTRIDGE, "compact role cartridge");
    expect_true(id.cartridge_type == PHX_ID_CART_QC_COLORIMETRIC, "QC-C classified");
    expect_true(strcmp(id.lot, "QC-C-01") == 0, "compact lot/ref-like token parsed");
    expect_true(strcmp(id.serial, "DX-MT-QC-C-02") == 0, "compact serial parsed");

    phx_identity_cartridge_check_t c =
        phx_identity_check_cartridge(&id, PHX_ID_EXPECT_QC_COLORIMETRIC, 2025u, 5u, 5u);
    expect_true(c.acceptance == PHX_ID_ACCEPT_OK && c.qc_run, "color QC accepted");
    c = phx_identity_check_cartridge(&id, PHX_ID_EXPECT_QC_FLUORESCENT, 2025u, 5u, 5u);
    expect_true(c.acceptance == PHX_ID_ACCEPT_WRONG_TYPE, "wrong QC type rejected");
}

static void test_key_value_fluorescent_qc_and_json(void) {
    phx_identity_t id;
    const char *payload =
        "role=cartridge;ref=QC-F-01;lot=DX-MT-QC-F-02;exp=2025-05-05;serial=F-02";
    expect_true(phx_identity_parse(PHX_ID_SYM_CODE128, payload, &id) == PHX_ID_OK,
                "parse key value Code128");
    expect_true(id.cartridge_type == PHX_ID_CART_QC_FLUORESCENT, "QC-F classified");
    expect_true(strcmp(id.ref, "QC-F-01") == 0, "ref parsed");

    phx_identity_cartridge_check_t c =
        phx_identity_check_cartridge(&id, PHX_ID_EXPECT_QC_ANY, 2025u, 5u, 4u);
    expect_true(c.acceptance == PHX_ID_ACCEPT_OK, "QC any accepted before expiry");

    char json[384];
    size_t written = 0;
    expect_true(phx_identity_to_json(&id, json, sizeof(json), &written) == PHX_ID_OK,
                "identity JSON ok");
    expect_true(written > 0u && strstr(json, "\"role\":\"cartridge\"") != NULL,
                "identity JSON role");
    expect_true(strstr(json, "patientId") == NULL && strstr(json, "patientName") == NULL,
                "identity JSON has no patient data fields");

    char check_json[160];
    expect_true(phx_identity_cartridge_check_to_json(&c, check_json, sizeof(check_json), NULL)
                == PHX_ID_OK, "check JSON ok");
    expect_true(strstr(check_json, "\"qcRun\":true") != NULL, "check JSON qcRun");
}

static void test_factory_prefixes(void) {
    phx_identity_t id;
    expect_true(phx_identity_parse(PHX_ID_SYM_CODE128, "PCB-BOTTOM:BOT-00042", &id)
                == PHX_ID_OK, "parse bottom PCB");
    expect_true(id.role == PHX_ID_ROLE_PCB_BOTTOM &&
                strcmp(id.serial, "BOT-00042") == 0, "bottom PCB identity");

    expect_true(phx_identity_parse(PHX_ID_SYM_CODE128, "CAMERA-PCB:CAM-007", &id)
                == PHX_ID_OK, "parse camera PCB");
    expect_true(id.role == PHX_ID_ROLE_PCB_CAMERA &&
                strcmp(id.serial, "CAM-007") == 0, "camera PCB identity");

    expect_true(phx_identity_parse(PHX_ID_SYM_CODE128, "STICKER:PO-UDI-123", &id)
                == PHX_ID_OK, "parse sticker");
    expect_true(id.role == PHX_ID_ROLE_READER_STICKER &&
                strcmp(id.serial, "PO-UDI-123") == 0, "sticker identity");
}

static void test_nfc_metadata_bridge(void) {
    phx_cart_metadata_t meta;
    phx_cart_metadata_init(&meta);
    meta.metadata_id = 77u;
    snprintf(meta.lot, sizeof(meta.lot), "LOT-QC");
    snprintf(meta.ref_number, sizeof(meta.ref_number), "QC-C-01");
    meta.expiration_year = 25u;
    meta.expiration_month = 5u;

    phx_identity_t id;
    expect_true(phx_identity_from_metadata(&meta, &id) == PHX_ID_OK,
                "identity from metadata");
    expect_true(id.symbology == PHX_ID_SYM_NFC_METADATA, "metadata symbology");
    expect_true(id.role == PHX_ID_ROLE_CARTRIDGE, "metadata role");
    expect_true(id.cartridge_type == PHX_ID_CART_QC_COLORIMETRIC,
                "metadata QC-C classification");
    expect_true(id.has_expiry && id.expiry_day == 0u, "metadata month-only expiry");

    phx_identity_cartridge_check_t c =
        phx_identity_check_cartridge(&id, PHX_ID_EXPECT_QC_COLORIMETRIC, 2025u, 5u, 31u);
    expect_true(c.acceptance == PHX_ID_ACCEPT_OK, "month-only valid through month");
    c = phx_identity_check_cartridge(&id, PHX_ID_EXPECT_QC_COLORIMETRIC, 2025u, 6u, 1u);
    expect_true(c.acceptance == PHX_ID_ACCEPT_EXPIRED, "month-only expired next month");
}

int main(void) {
    test_gs1_parenthesized_patient_cartridge();
    test_gs1_compact_colorimetric_qc();
    test_key_value_fluorescent_qc_and_json();
    test_factory_prefixes();
    test_nfc_metadata_bridge();
    if (failures) {
        fprintf(stderr, "%d identity test(s) failed\n", failures);
        return 1;
    }
    puts("identity tests passed");
    return 0;
}
