#include <stdio.h>
#include <string.h>

#include "phx_cartridge_onboarding.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static phx_identity_t identity_from_payload(const char *payload) {
    phx_identity_t id;
    phx_identity_init(&id);
    expect_true(phx_identity_parse(PHX_ID_SYM_DATAMATRIX, payload, &id) == PHX_ID_OK,
                "identity parse");
    return id;
}

static phx_cart_metadata_t metadata(const char *lot,
                                    const char *ref,
                                    uint8_t exp_year,
                                    uint8_t exp_month,
                                    uint32_t metadata_id) {
    phx_cart_metadata_t m;
    phx_cart_metadata_init(&m);
    snprintf(m.name, sizeof(m.name), "CRP");
    snprintf(m.lot, sizeof(m.lot), "%s", lot);
    snprintf(m.ref_number, sizeof(m.ref_number), "%s", ref);
    m.expiration_year = exp_year;
    m.expiration_month = exp_month;
    m.metadata_id = metadata_id;
    return m;
}

static phx_onboard_result_t eval(const phx_meta_cache_t *cache,
                                 const phx_identity_t *id,
                                 const char *test_name,
                                 phx_identity_cartridge_expect_t expected,
                                 uint16_t year,
                                 uint8_t month,
                                 uint8_t day) {
    phx_onboard_input_t in = {
        .cache = cache,
        .identity = id,
        .test_name = test_name,
        .expected = expected,
        .current_year = year,
        .current_month = month,
        .current_day = day,
    };
    return phx_cartridge_onboarding_evaluate(&in);
}

static void test_ready_offline_after_cached_import(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id = identity_from_payload(
        "role=cartridge;type=patient;gtin=04251766300002;lot=LOT26A;ref=CRP001;exp=2026-12-31");
    phx_cart_metadata_t meta = metadata("LOT26A", "CRP001", 26u, 12u, 501u);
    expect_true(phx_meta_cache_import(&cache, &id, &meta, "CRP", true, 100u) == PHX_META_OK,
                "cache import");

    phx_onboard_result_t r = eval(&cache, &id, "CRP", PHX_ID_EXPECT_PATIENT,
                                  2026u, 5u, 29u);
    expect_true(r.resolution == PHX_ONBOARD_READY_OFFLINE, "cached cartridge ready");
    expect_true(r.can_measure && !r.needs_metadata_import, "ready allows measure");
    expect_true(!r.qc_run, "patient cartridge is not qc run");
    expect_true(r.metadata_decision.resolution == PHX_META_RES_CACHE_HIT,
                "metadata hit embedded");
}

static void test_cache_miss_needs_metadata_import(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id =
        identity_from_payload("role=cartridge;type=patient;lot=LOT26B;ref=CRP002");
    phx_onboard_result_t r = eval(&cache, &id, "CRP", PHX_ID_EXPECT_PATIENT,
                                  2026u, 5u, 29u);
    expect_true(r.resolution == PHX_ONBOARD_NEED_METADATA_IMPORT,
                "uncached LOT/REF needs import");
    expect_true(!r.can_measure && r.needs_metadata_import, "miss blocks until import");
}

static void test_expired_identity_blocks_before_cache(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id =
        identity_from_payload("role=cartridge;type=patient;lot=OLD;ref=CRP001;exp=2025-05-29");
    phx_cart_metadata_t meta = metadata("OLD", "CRP001", 26u, 12u, 502u);
    expect_true(phx_meta_cache_import(&cache, &id, &meta, "CRP", true, 1u) == PHX_META_OK,
                "cache import old identity");

    phx_onboard_result_t r = eval(&cache, &id, "CRP", PHX_ID_EXPECT_PATIENT,
                                  2025u, 5u, 30u);
    expect_true(r.resolution == PHX_ONBOARD_BLOCK_EXPIRED_CARTRIDGE,
                "expired cartridge blocks before metadata");
    expect_true(!r.can_measure && !r.needs_metadata_import, "expired is not an import request");
}

static void test_wrong_type_blocks_qc_vs_patient(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t qc =
        identity_from_payload("role=cartridge;type=qc-colorimetric;lot=QC-C-1;ref=QCC001");
    phx_cart_metadata_t meta = metadata("QC-C-1", "QCC001", 26u, 12u, 503u);
    expect_true(phx_meta_cache_import(&cache, &qc, &meta, "QC-C", true, 1u) == PHX_META_OK,
                "qc cache import");

    phx_onboard_result_t r = eval(&cache, &qc, "QC-C", PHX_ID_EXPECT_PATIENT,
                                  2026u, 5u, 29u);
    expect_true(r.resolution == PHX_ONBOARD_BLOCK_WRONG_TYPE,
                "qc cartridge blocked in patient flow");

    r = eval(&cache, &qc, "QC-C", PHX_ID_EXPECT_QC_COLORIMETRIC,
             2026u, 5u, 29u);
    expect_true(r.resolution == PHX_ONBOARD_READY_OFFLINE && r.qc_run,
                "qc cartridge accepted in qc flow");
}

static void test_unsupported_metadata_blocks(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id =
        identity_from_payload("role=cartridge;type=patient;lot=LOT-X;ref=UNSUPP");
    phx_cart_metadata_t meta = metadata("LOT-X", "UNSUPP", 26u, 12u, 504u);
    expect_true(phx_meta_cache_import(&cache, &id, &meta, "Unknown", false, 1u)
                == PHX_META_OK, "unsupported import");

    phx_onboard_result_t r = eval(&cache, &id, "Unknown", PHX_ID_EXPECT_PATIENT,
                                  2026u, 5u, 29u);
    expect_true(r.resolution == PHX_ONBOARD_BLOCK_METADATA_UNSUPPORTED,
                "unsupported metadata blocks");
    expect_true(!r.needs_metadata_import, "unsupported is not cloud retry");
}

static void test_expired_metadata_blocks(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id =
        identity_from_payload("role=cartridge;type=patient;lot=LOT-META;ref=CRP003");
    phx_cart_metadata_t meta = metadata("LOT-META", "CRP003", 25u, 5u, 505u);
    expect_true(phx_meta_cache_import(&cache, &id, &meta, "CRP", true, 1u) == PHX_META_OK,
                "expired metadata import");

    phx_onboard_result_t r = eval(&cache, &id, "CRP", PHX_ID_EXPECT_PATIENT,
                                  2025u, 6u, 1u);
    expect_true(r.resolution == PHX_ONBOARD_BLOCK_METADATA_EXPIRED,
                "expired metadata blocks");
}

static void test_bad_identity_blocks(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t sticker = identity_from_payload("STICKER:PO-UDI-123");

    phx_onboard_result_t r = eval(&cache, &sticker, "CRP", PHX_ID_EXPECT_PATIENT,
                                  2026u, 5u, 29u);
    expect_true(r.resolution == PHX_ONBOARD_BLOCK_BAD_IDENTITY,
                "non-cartridge barcode blocks");

    r = eval(&cache, NULL, "CRP", PHX_ID_EXPECT_PATIENT, 2026u, 5u, 29u);
    expect_true(r.resolution == PHX_ONBOARD_BLOCK_BAD_IDENTITY,
                "null identity blocks");
}

static void test_json_has_no_patient_data(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id =
        identity_from_payload("role=cartridge;type=patient;lot=LOT26B;ref=CRP002");
    phx_onboard_result_t r = eval(&cache, &id, "CRP", PHX_ID_EXPECT_PATIENT,
                                  2026u, 5u, 29u);

    char json[1024];
    int n = phx_cartridge_onboarding_to_json(&r, json, sizeof(json));
    expect_true(n > 0, "onboarding json wrote bytes");
    expect_true(strstr(json, "\"resolution\":\"need_metadata_import\"") != NULL,
                "json has resolution");
    expect_true(strstr(json, "\"patientData\":false") != NULL,
                "json declares no patient data");
    expect_true(strstr(json, "patientNumber") == NULL &&
                strstr(json, "birth") == NULL &&
                strstr(json, "resultValue") == NULL,
                "json carries no patient data");
}

int main(void) {
    test_ready_offline_after_cached_import();
    test_cache_miss_needs_metadata_import();
    test_expired_identity_blocks_before_cache();
    test_wrong_type_blocks_qc_vs_patient();
    test_unsupported_metadata_blocks();
    test_expired_metadata_blocks();
    test_bad_identity_blocks();
    test_json_has_no_patient_data();
    if (failures) {
        fprintf(stderr, "%d cartridge_onboarding test(s) failed\n", failures);
        return 1;
    }
    puts("cartridge_onboarding tests passed");
    return 0;
}
