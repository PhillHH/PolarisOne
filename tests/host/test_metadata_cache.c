#include <stdio.h>
#include <string.h>

#include "phx_metadata_cache.h"
#include "phx_metadata_cache_store.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static uint32_t test_crc32(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static void rewrite_blob_crc(uint8_t *buf, size_t len) {
    uint32_t crc = test_crc32(buf, len - 4u);
    buf[len - 4u] = (uint8_t)(crc & 0xFFu);
    buf[len - 3u] = (uint8_t)((crc >> 8) & 0xFFu);
    buf[len - 2u] = (uint8_t)((crc >> 16) & 0xFFu);
    buf[len - 1u] = (uint8_t)((crc >> 24) & 0xFFu);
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

static void test_pack_unpack_roundtrip(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id1 =
        identity_from_payload("role=cartridge;gtin=04251766300002;lot=LOT26A;ref=CRP001");
    phx_identity_t id2 =
        identity_from_payload("role=cartridge;lot=LOT-X;ref=UNSUPP");
    phx_cart_metadata_t m1 = metadata("LOT26A", "CRP001", 27u, 6u, 301u);
    phx_cart_metadata_t m2 = metadata("LOT-X", "UNSUPP", 27u, 7u, 302u);
    expect_true(phx_meta_cache_import(&cache, &id1, &m1, "CRP", true, 11u) == PHX_META_OK,
                "roundtrip import supported");
    expect_true(phx_meta_cache_import(&cache, &id2, &m2, "Unknown Test", false, 12u)
                == PHX_META_OK, "roundtrip import unsupported");

    uint8_t blob[PHX_META_STORE_BLOB_BYTES];
    size_t written = 0u;
    expect_true(phx_meta_cache_pack(&cache, blob, sizeof(blob), &written) == PHX_META_OK,
                "cache pack ok");
    expect_true(written == PHX_META_STORE_BLOB_BYTES, "cache pack fixed size");

    phx_meta_cache_t restored;
    expect_true(phx_meta_cache_unpack(blob, written, &restored) == PHX_META_OK,
                "cache unpack ok");
    phx_meta_decision_t d =
        phx_meta_cache_lookup(&restored, &id1, "CRP", 2027u, 5u, 1u);
    expect_true(d.resolution == PHX_META_RES_CACHE_HIT, "restored supported hit");
    d = phx_meta_cache_lookup(&restored, &id2, "Unknown Test", 2027u, 5u, 1u);
    expect_true(d.resolution == PHX_META_RES_UNSUPPORTED_TEST,
                "restored unsupported marker");
    expect_true(restored.records[0].metadata_id == 301u &&
                restored.records[0].imported_at_counter == 11u,
                "record metadata fields roundtrip");
}

static void test_pack_unpack_guards(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    uint8_t blob[PHX_META_STORE_BLOB_BYTES];
    size_t written = 0u;
    expect_true(phx_meta_cache_pack(&cache, blob, 8u, &written)
                == PHX_META_ERR_BUFFER_TOO_SMALL, "small pack buffer rejected");
    expect_true(phx_meta_cache_pack(&cache, blob, sizeof(blob), &written) == PHX_META_OK,
                "empty cache pack ok");
    expect_true(phx_meta_cache_unpack(blob, written - 1u, &cache) == PHX_META_ERR_LENGTH,
                "short blob rejected");

    blob[20] ^= 0x55u;
    expect_true(phx_meta_cache_unpack(blob, written, &cache) == PHX_META_ERR_CRC,
                "tampered blob rejected");

    expect_true(phx_meta_cache_pack(&cache, blob, sizeof(blob), &written) == PHX_META_OK,
                "repack for version guard");
    blob[4] = 0x7Fu;
    rewrite_blob_crc(blob, written);
    expect_true(phx_meta_cache_unpack(blob, written, &cache) == PHX_META_ERR_VERSION,
                "wrong version rejected");
}

static void test_unpack_invalid_used_record_rejected(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    phx_identity_t id = identity_from_payload("role=cartridge;lot=LOT26A;ref=CRP001");
    phx_cart_metadata_t m = metadata("LOT26A", "CRP001", 26u, 6u, 401u);
    expect_true(phx_meta_cache_import(&cache, &id, &m, "CRP", true, 1u) == PHX_META_OK,
                "invalid record setup");

    uint8_t blob[PHX_META_STORE_BLOB_BYTES];
    size_t written = 0u;
    expect_true(phx_meta_cache_pack(&cache, blob, sizeof(blob), &written) == PHX_META_OK,
                "pack before invalid record tamper");
    size_t first_record_exp_month = 12u + 1u + 1u + 2u + 4u + 1u;
    blob[first_record_exp_month] = 13u;
    rewrite_blob_crc(blob, written);
    expect_true(phx_meta_cache_unpack(blob, written, &cache)
                == PHX_META_ERR_METADATA_INVALID, "invalid exp month rejected");
}

static void test_store_host_backend_is_fail_closed(void) {
    phx_meta_cache_t cache;
    phx_meta_cache_init(&cache);
    expect_true(phx_metadata_cache_store_present() == false,
                "host metadata store reports absent");
    expect_true(phx_metadata_cache_store_save(&cache) == ESP_ERR_NOT_SUPPORTED,
                "host metadata store save unsupported");
    expect_true(phx_metadata_cache_store_load(&cache) == ESP_ERR_NOT_SUPPORTED,
                "host metadata store load unsupported");
    expect_true(phx_metadata_cache_store_erase() == ESP_ERR_NOT_SUPPORTED,
                "host metadata store erase unsupported");
}

int main(void) {
    test_cache_miss_then_import_hit();
    test_import_mismatch_rejected();
    test_unsupported_test_blocks();
    test_expired_metadata_blocks();
    test_invalid_identity_blocks();
    test_update_existing_record();
    test_decision_json_has_no_patient_data();
    test_pack_unpack_roundtrip();
    test_pack_unpack_guards();
    test_unpack_invalid_used_record_rejected();
    test_store_host_backend_is_fail_closed();
    if (failures) {
        fprintf(stderr, "%d metadata_cache test(s) failed\n", failures);
        return 1;
    }
    puts("metadata_cache tests passed");
    return 0;
}
