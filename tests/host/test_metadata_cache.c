#include <stdio.h>
#include <string.h>

#include "phx_metadata_cache.h"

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
    snprintf(m.name, sizeof(m.name), "D-Dimer");
    snprintf(m.lot, sizeof(m.lot), "%s", lot);
    snprintf(m.ref_number, sizeof(m.ref_number), "%s", ref);
    m.expiration_year = exp_year;
    m.expiration_month = exp_month;
    m.metadata_id = metadata_id;
    return m;
}

static void test_cache_miss_then_import_hit(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id =
        identity_from_payload("role=cartridge;gtin=04251766300002;lot=LOT26A;ref=A1C5050200");

    phx_meta_decision_t d =
        phx_meta_cache_lookup(&cache, &id, "D-Dimer", 2026u, 5u, 1u);
    expect_true(d.resolution == PHX_META_RES_CACHE_MISS_NEED_CLOUD, "new LOT/REF misses");
    expect_true(!d.can_measure && d.needs_cloud, "miss blocks and asks cloud/import");

    phx_cart_metadata_t m = metadata("LOT26A", "A1C5050200", 26u, 12u, 101u);
    expect_true(phx_meta_cache_import(&cache, &id, &m, "D-Dimer", true, 42u)
                == PHX_META_OK, "import supported metadata");

    d = phx_meta_cache_lookup(&cache, &id, "D-Dimer", 2026u, 5u, 1u);
    expect_true(d.resolution == PHX_META_RES_CACHE_HIT, "imported LOT/REF hits");
    expect_true(d.can_measure && !d.needs_cloud, "hit allows offline measurement");
    expect_true(d.slot == 0, "first slot used");
}

static void test_import_mismatch_rejected(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id = identity_from_payload("role=cartridge;lot=LOT26A;ref=REF-A");
    phx_cart_metadata_t m = metadata("LOT26A", "REF-B", 26u, 12u, 102u);
    expect_true(phx_meta_cache_import(&cache, &id, &m, "CRP", true, 1u)
                == PHX_META_ERR_MISMATCH, "REF mismatch rejected");

    phx_meta_decision_t d = phx_meta_cache_lookup(&cache, &id, "CRP", 2026u, 1u, 1u);
    expect_true(d.resolution == PHX_META_RES_CACHE_MISS_NEED_CLOUD,
                "mismatch does not populate cache");
}

static void test_unsupported_test_blocks(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id = identity_from_payload("role=cartridge;lot=LOT-X;ref=UNSUPP");
    phx_cart_metadata_t m = metadata("LOT-X", "UNSUPP", 26u, 6u, 103u);
    expect_true(phx_meta_cache_import(&cache, &id, &m, "Unknown Test", false, 7u)
                == PHX_META_OK, "import unsupported marker");

    phx_meta_decision_t d =
        phx_meta_cache_lookup(&cache, &id, "Unknown Test", 2026u, 1u, 1u);
    expect_true(d.resolution == PHX_META_RES_UNSUPPORTED_TEST, "unsupported blocks");
    expect_true(!d.can_measure && !d.needs_cloud, "unsupported is not a cloud retry");
}

static void test_expired_metadata_blocks(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id = identity_from_payload("role=cartridge;lot=LOT-OLD;ref=REF-OLD");
    phx_cart_metadata_t m = metadata("LOT-OLD", "REF-OLD", 25u, 5u, 104u);
    expect_true(phx_meta_cache_import(&cache, &id, &m, "HbA1c", true, 9u)
                == PHX_META_OK, "import old metadata");

    phx_meta_decision_t d =
        phx_meta_cache_lookup(&cache, &id, "HbA1c", 2025u, 5u, 31u);
    expect_true(d.resolution == PHX_META_RES_CACHE_HIT, "valid through expiry month");
    d = phx_meta_cache_lookup(&cache, &id, "HbA1c", 2025u, 6u, 1u);
    expect_true(d.resolution == PHX_META_RES_EXPIRED_METADATA, "expired next month");
    expect_true(!d.can_measure, "expired blocks measurement");
}

static void test_invalid_identity_blocks(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id = identity_from_payload("role=cartridge;lot=LOT-NO-REF");
    phx_meta_decision_t d =
        phx_meta_cache_lookup(&cache, &id, "CRP", 2026u, 1u, 1u);
    expect_true(d.resolution == PHX_META_RES_INVALID_METADATA, "missing REF invalid");
    expect_true(!d.can_measure && !d.needs_cloud, "invalid identity is not a cloud miss");
}

static void test_update_existing_record(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id = identity_from_payload("role=cartridge;lot=LOT26A;ref=CRP001");
    phx_cart_metadata_t m1 = metadata("LOT26A", "CRP001", 26u, 6u, 201u);
    phx_cart_metadata_t m2 = metadata("LOT26A", "CRP001", 27u, 6u, 202u);
    expect_true(phx_meta_cache_import(&cache, &id, &m1, "CRP", true, 1u) == PHX_META_OK,
                "first import ok");
    expect_true(phx_meta_cache_import(&cache, &id, &m2, "CRP", true, 2u) == PHX_META_OK,
                "second import updates same slot");
    expect_true(cache.records[0].metadata_id == 202u, "metadata id updated");
    expect_true(cache.records[0].imported_at_counter == 2u, "import counter updated");
    phx_meta_decision_t d = phx_meta_cache_lookup(&cache, &id, "CRP", 2027u, 5u, 1u);
    expect_true(d.resolution == PHX_META_RES_CACHE_HIT, "updated expiry used");
}

static void test_decision_json_has_no_patient_data(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id = identity_from_payload("role=cartridge;lot=LOT26A;ref=CRP001");
    phx_meta_decision_t d = phx_meta_cache_lookup(&cache, &id, "CRP", 2026u, 1u, 1u);
    char json[384];
    size_t written = 0u;
    expect_true(phx_meta_decision_to_json(&d, json, sizeof(json), &written) == PHX_META_OK,
                "decision JSON ok");
    expect_true(written > 0u, "decision JSON wrote bytes");
    expect_true(strstr(json, "\"resolution\":\"cache_miss_need_cloud\"") != NULL,
                "JSON has resolution");
    expect_true(strstr(json, "\"lot\":\"LOT26A\"") != NULL, "JSON has lot");
    expect_true(strstr(json, "patient") == NULL && strstr(json, "Patient") == NULL,
                "JSON stores no patient data");
}

int main(void) {
    test_cache_miss_then_import_hit();
    test_import_mismatch_rejected();
    test_unsupported_test_blocks();
    test_expired_metadata_blocks();
    test_invalid_identity_blocks();
    test_update_existing_record();
    test_decision_json_has_no_patient_data();
    if (failures) {
        fprintf(stderr, "%d metadata_cache test(s) failed\n", failures);
        return 1;
    }
    puts("metadata_cache tests passed");
    return 0;
}
