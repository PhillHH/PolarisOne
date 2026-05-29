#include <stdio.h>
#include <string.h>

#include "phx_ota.h"

static int failures;

static void expect_true(int condition, const char *name) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

typedef struct {
    int verify_calls;
    int begin_calls;
    bool require_signature;
} fake_backend_t;

static phx_ota_err_t fake_verify(const phx_ota_manifest_t *m,
                                 const uint8_t *signature,
                                 uint32_t signature_len,
                                 void *user) {
    fake_backend_t *f = (fake_backend_t *)user;
    f->verify_calls++;
    if (!m) return PHX_OTA_ERR_NULL;
    if (!f->require_signature) return PHX_OTA_OK;
    if (signature && signature_len == 4 && signature[0] == 0x42) {
        return PHX_OTA_OK;
    }
    return PHX_OTA_ERR_SIGNATURE_INVALID;
}

static phx_ota_err_t fake_begin(phx_ota_component_t c,
                                uint32_t image_size,
                                void *user) {
    fake_backend_t *f = (fake_backend_t *)user;
    f->begin_calls++;
    return (c == PHX_OTA_COMP_READER && image_size == 8)
        ? PHX_OTA_OK
        : PHX_OTA_ERR_INVALID_STATE;
}

static void make_manifest(phx_ota_manifest_t *m) {
    memset(m, 0, sizeof(*m));
    m->format_version = 1;
    strncpy(m->product, "phoenix-reader-001", sizeof(m->product) - 1);
    strncpy(m->version, "0.3.1", sizeof(m->version) - 1);
    m->images[PHX_OTA_COMP_READER].component = PHX_OTA_COMP_READER;
    m->images[PHX_OTA_COMP_READER].image_size = 8;
    m->images[PHX_OTA_COMP_READER].present = true;
}

static phx_ota_t *ready_ota(fake_backend_t *fake,
                            const phx_ota_manifest_t *manifest) {
    phx_ota_backend_t backend = {0};
    backend.begin_component = fake_begin;
    backend.verify_manifest_signature = fake_verify;
    backend.user = fake;

    phx_ota_t *ota = phx_ota_create(&backend, "0.3.0", "phoenix-reader-001", 0);
    expect_true(ota != NULL, "ota create");
    expect_true(phx_ota_check_started(ota) == PHX_OTA_OK, "ota check started");
    expect_true(phx_ota_mark_available(ota, manifest) == PHX_OTA_OK,
                "ota mark available");
    return ota;
}

static void test_signature_required_before_begin(void) {
    phx_ota_manifest_t manifest;
    make_manifest(&manifest);
    fake_backend_t fake = { .require_signature = true };
    phx_ota_t *ota = ready_ota(&fake, &manifest);

    phx_ota_err_t e = phx_ota_begin_upload(ota, "r1", &manifest);
    expect_true(e == PHX_OTA_ERR_SIGNATURE_INVALID,
                "signature-required begin rejects unsigned manifest");
    expect_true(fake.begin_calls == 0, "begin not called before signature");
    expect_true(phx_ota_state(ota) == PHX_OTA_ERRORED,
                "unsigned manifest moves to error");
    phx_ota_destroy(ota);
}

static void test_preverified_manifest_allows_begin_and_finish(void) {
    phx_ota_manifest_t manifest;
    make_manifest(&manifest);
    fake_backend_t fake = { .require_signature = true };
    phx_ota_t *ota = ready_ota(&fake, &manifest);
    const uint8_t sig[4] = { 0x42, 0x00, 0x00, 0x00 };

    expect_true(phx_ota_verify_manifest_signature(ota, &manifest,
                                                  sig, sizeof(sig)) == PHX_OTA_OK,
                "preverify manifest signature");
    expect_true(phx_ota_begin_upload(ota, "r2", &manifest) == PHX_OTA_OK,
                "preverified begin upload");
    expect_true(fake.begin_calls == 1, "begin called after preverify");
    expect_true(phx_ota_finish_upload(ota, NULL, 0) == PHX_OTA_OK,
                "preverified finish can omit duplicate signature");
    expect_true(phx_ota_state(ota) == PHX_OTA_READY_TO_APPLY,
                "preverified upload ready to apply");
    expect_true(fake.verify_calls == 1, "preverified signature not rechecked");
    phx_ota_destroy(ota);
}

static void test_dev_unsigned_backend_still_works(void) {
    phx_ota_manifest_t manifest;
    make_manifest(&manifest);
    fake_backend_t fake = { .require_signature = false };
    phx_ota_t *ota = ready_ota(&fake, &manifest);

    expect_true(phx_ota_begin_upload(ota, "r3", &manifest) == PHX_OTA_OK,
                "dev unsigned begin upload");
    expect_true(fake.begin_calls == 1, "dev unsigned begin called");
    expect_true(phx_ota_finish_upload(ota, NULL, 0) == PHX_OTA_OK,
                "dev unsigned finish upload");
    expect_true(phx_ota_state(ota) == PHX_OTA_READY_TO_APPLY,
                "dev unsigned ready to apply");
    expect_true(fake.verify_calls == 2, "dev unsigned verify hooks called");
    phx_ota_destroy(ota);
}

int main(void) {
    test_signature_required_before_begin();
    test_preverified_manifest_allows_begin_and_finish();
    test_dev_unsigned_backend_still_works();

    if (failures) {
        fprintf(stderr, "%d OTA state test(s) failed\n", failures);
        return 1;
    }
    puts("OTA state tests passed");
    return 0;
}
