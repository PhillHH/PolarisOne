#include <stdio.h>
#include <string.h>

#include "phx_ota.h"

static int failures;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

/* ---------- Mock backend that records calls ---------- */

typedef struct {
    int   begin_calls;
    int   write_calls;
    int   end_calls;
    int   verify_calls;
    int   power_calls;
    int   self_reboot_calls;
    int   send_display_calls;
    int   display_reboot_calls;
    bool  fail_signature;
    bool  fail_sha;
    uint8_t battery_pct;
    bool   charging;
} mock_state_t;

static mock_state_t s_mock;

static phx_ota_err_t mock_begin(phx_ota_component_t c, uint32_t s, void *u) {
    (void)c; (void)s; (void)u;
    s_mock.begin_calls++;
    return PHX_OTA_OK;
}
static phx_ota_err_t mock_write(phx_ota_component_t c, uint32_t off,
                                const uint8_t *d, uint32_t l, void *u) {
    (void)c; (void)off; (void)d; (void)l; (void)u;
    s_mock.write_calls++;
    return PHX_OTA_OK;
}
static phx_ota_err_t mock_end(phx_ota_component_t c, const uint8_t s[32], void *u) {
    (void)c; (void)s; (void)u;
    s_mock.end_calls++;
    return s_mock.fail_sha ? PHX_OTA_ERR_SHA256_MISMATCH : PHX_OTA_OK;
}
static phx_ota_err_t mock_verify(const phx_ota_manifest_t *m,
                                 const uint8_t *sig, uint32_t sl, void *u) {
    (void)m; (void)sig; (void)sl; (void)u;
    s_mock.verify_calls++;
    return s_mock.fail_signature ? PHX_OTA_ERR_SIGNATURE_INVALID : PHX_OTA_OK;
}
static phx_ota_err_t mock_power(uint8_t *pct, bool *ch, void *u) {
    (void)u;
    s_mock.power_calls++;
    if (pct) *pct = s_mock.battery_pct;
    if (ch) *ch = s_mock.charging;
    return PHX_OTA_OK;
}
static phx_ota_err_t mock_send_display(const uint8_t *d, uint32_t l, void *u) {
    (void)d; (void)l; (void)u;
    s_mock.send_display_calls++;
    return PHX_OTA_OK;
}
static phx_ota_err_t mock_display_reboot(void *u) {
    (void)u;
    s_mock.display_reboot_calls++;
    return PHX_OTA_OK;
}
static phx_ota_err_t mock_self_reboot(void *u) {
    (void)u;
    s_mock.self_reboot_calls++;
    return PHX_OTA_OK;
}

static phx_ota_backend_t make_backend(void) {
    phx_ota_backend_t b = {0};
    b.begin_component             = mock_begin;
    b.write_chunk                 = mock_write;
    b.end_component               = mock_end;
    b.verify_manifest_signature   = mock_verify;
    b.read_power_state            = mock_power;
    b.send_display_image          = mock_send_display;
    b.request_display_reboot      = mock_display_reboot;
    b.self_reboot                 = mock_self_reboot;
    return b;
}

static phx_ota_manifest_t make_manifest(const char *version) {
    phx_ota_manifest_t m = {0};
    m.format_version = 1;
    strncpy(m.product, "phoenix-reader-001", sizeof(m.product) - 1);
    m.hardware_mask = 0xFFFFFFFFu;
    strncpy(m.version, version, sizeof(m.version) - 1);
    m.images[PHX_OTA_COMP_READER].component = PHX_OTA_COMP_READER;
    m.images[PHX_OTA_COMP_READER].image_size = 4096;
    m.images[PHX_OTA_COMP_READER].present = true;
    return m;
}

/* ---------- Tests ---------- */

static void reset_mock(void) {
    memset(&s_mock, 0, sizeof(s_mock));
    s_mock.battery_pct = 80;
    s_mock.charging = true;
}

static void test_happy_path(void) {
    reset_mock();
    phx_ota_backend_t b = make_backend();
    phx_ota_t *o = phx_ota_create(&b, "0.3.0", "phoenix-reader-001", 0);
    expect_true(o != NULL, "create");
    expect_true(phx_ota_state(o) == PHX_OTA_IDLE, "starts idle");

    expect_true(phx_ota_check_started(o) == PHX_OTA_OK, "check started");
    expect_true(phx_ota_state(o) == PHX_OTA_CHECKING, "now checking");

    phx_ota_manifest_t m = make_manifest("0.3.1");
    expect_true(phx_ota_mark_available(o, &m) == PHX_OTA_OK, "marked available");
    expect_true(phx_ota_state(o) == PHX_OTA_AVAILABLE, "now available");

    expect_true(phx_ota_begin_upload(o, "req-1", &m) == PHX_OTA_OK, "begin upload");
    expect_true(s_mock.begin_calls == 1, "begin_component called");

    uint8_t chunk[1024];
    memset(chunk, 0xAA, sizeof(chunk));
    for (int i = 0; i < 4; ++i) {
        expect_true(phx_ota_feed_chunk(o, PHX_OTA_COMP_READER,
                                       (uint32_t)i * 1024,
                                       chunk, 1024) == PHX_OTA_OK,
                    "feed chunk");
    }
    expect_true(s_mock.write_calls == 4, "write_chunk called 4 times");

    uint8_t sig[64] = {0};
    expect_true(phx_ota_finish_upload(o, sig, sizeof(sig)) == PHX_OTA_OK,
                "finish upload");
    expect_true(s_mock.verify_calls == 2, "manifest verify called at begin and finish");
    expect_true(s_mock.end_calls == 1, "end_component called");
    expect_true(phx_ota_state(o) == PHX_OTA_READY_TO_APPLY, "ready to apply");

    expect_true(phx_ota_apply(o, PHX_OTA_APPLY_NOW) == PHX_OTA_OK, "apply now");
    expect_true(phx_ota_state(o) == PHX_OTA_REBOOT_WAIT, "reboot wait");

    expect_true(phx_ota_confirm_reboot_success(o, "0.3.1") == PHX_OTA_OK,
                "confirm reboot");
    expect_true(phx_ota_state(o) == PHX_OTA_SUCCESS, "success");

    phx_ota_destroy(o);
}

static void test_downgrade_refused(void) {
    reset_mock();
    phx_ota_backend_t b = make_backend();
    phx_ota_t *o = phx_ota_create(&b, "0.3.0", "phoenix-reader-001", 0);

    phx_ota_check_started(o);
    phx_ota_manifest_t m = make_manifest("0.2.9"); /* older */
    expect_true(phx_ota_mark_available(o, &m) == PHX_OTA_ERR_DOWNGRADE_REFUSED,
                "downgrade refused");
    expect_true(phx_ota_state(o) == PHX_OTA_ERRORED, "errored after downgrade");

    phx_ota_destroy(o);
}

static void test_wrong_product(void) {
    reset_mock();
    phx_ota_backend_t b = make_backend();
    phx_ota_t *o = phx_ota_create(&b, "0.3.0", "phoenix-reader-001", 0);

    phx_ota_check_started(o);
    phx_ota_manifest_t m = make_manifest("0.4.0");
    strncpy(m.product, "other-product", sizeof(m.product) - 1);
    expect_true(phx_ota_mark_available(o, &m) == PHX_OTA_ERR_WRONG_PRODUCT,
                "wrong product");

    phx_ota_destroy(o);
}

static void test_low_battery_blocks(void) {
    reset_mock();
    s_mock.battery_pct = 10;
    s_mock.charging = false;
    phx_ota_backend_t b = make_backend();
    phx_ota_t *o = phx_ota_create(&b, "0.3.0", "phoenix-reader-001", 0);

    phx_ota_check_started(o);
    phx_ota_manifest_t m = make_manifest("0.3.1");
    phx_ota_mark_available(o, &m);

    expect_true(phx_ota_begin_upload(o, "req-2", &m) == PHX_OTA_ERR_BATTERY_LOW,
                "blocks on low battery");

    phx_ota_destroy(o);
}

static void test_reboot_timeout(void) {
    reset_mock();
    phx_ota_backend_t b = make_backend();
    phx_ota_t *o = phx_ota_create(&b, "0.3.0", "phoenix-reader-001", 0);

    phx_ota_check_started(o);
    phx_ota_manifest_t m = make_manifest("0.3.1");
    phx_ota_mark_available(o, &m);
    phx_ota_begin_upload(o, "req-3", &m);
    uint8_t c[1024] = {0};
    for (int i = 0; i < 4; ++i) {
        phx_ota_feed_chunk(o, PHX_OTA_COMP_READER, (uint32_t)i * 1024, c, 1024);
    }
    uint8_t sig[64] = {0};
    phx_ota_finish_upload(o, sig, sizeof(sig));
    phx_ota_apply(o, PHX_OTA_APPLY_NOW);

    expect_true(phx_ota_state(o) == PHX_OTA_REBOOT_WAIT, "reboot wait");
    /* Advance time well past PHX_OTA_REBOOT_TIMEOUT_MS. */
    phx_ota_tick(o, 0);
    phx_ota_tick(o, 200000);
    expect_true(phx_ota_state(o) == PHX_OTA_ERRORED, "errored after reboot timeout");
    expect_true(phx_ota_last_error(o) == PHX_OTA_ERR_TIMEOUT, "timeout error");

    phx_ota_destroy(o);
}

static void test_sha_mismatch(void) {
    reset_mock();
    s_mock.fail_sha = true;
    phx_ota_backend_t b = make_backend();
    phx_ota_t *o = phx_ota_create(&b, "0.3.0", "phoenix-reader-001", 0);

    phx_ota_check_started(o);
    phx_ota_manifest_t m = make_manifest("0.3.1");
    phx_ota_mark_available(o, &m);
    phx_ota_begin_upload(o, "req-4", &m);
    uint8_t c[1024] = {0};
    for (int i = 0; i < 4; ++i) {
        phx_ota_feed_chunk(o, PHX_OTA_COMP_READER, (uint32_t)i * 1024, c, 1024);
    }
    uint8_t sig[64] = {0};
    phx_ota_err_t e = phx_ota_finish_upload(o, sig, sizeof(sig));
    expect_true(e == PHX_OTA_ERR_SHA256_MISMATCH, "rejects bad SHA");
    expect_true(phx_ota_state(o) == PHX_OTA_ERRORED, "errored");

    phx_ota_destroy(o);
}

int main(void) {
    test_happy_path();
    test_downgrade_refused();
    test_wrong_product();
    test_low_battery_blocks();
    test_reboot_timeout();
    test_sha_mismatch();
    if (failures) {
        fprintf(stderr, "%d OTA test(s) failed\n", failures);
        return 1;
    }
    puts("OTA tests passed");
    return 0;
}
