#include <stdio.h>
#include <string.h>

#include "phx_selftest.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

static const phx_selftest_module_t *mod(const phx_selftest_report_t *r, const char *n) {
    return phx_selftest_find(r, n);
}

/* An all-healthy input that evaluates to PASS. Each test mutates one block. */
static phx_selftest_input_t good_input(void) {
    phx_selftest_input_t in = phx_selftest_input_default();
    in.camera_probe_ran = true;  in.camera_probe_err = 0;
    in.camera_id_hi = 0x92;      in.camera_id_lo = 0x81;
    in.nfc_frontend = 2;         /* ST25R3916 */
    in.nfc_probe_ran = true;     in.nfc_probe_err = 0; in.nfc_tag_present = false;
    in.battery_probe_ran = true; in.battery_probe_err = 0; in.battery_part_rev = 0x20;
    in.led_engine_ready = true;  in.led_backend_real = true; in.led_pixel_count = 12;
    in.nvs_probe_ran = true;     in.nvs_supported = true;
    in.nvs_settings_ok = in.nvs_calibration_ok = in.nvs_results_ok = true;
    in.nvs_metadata_cache_ok = in.nvs_audit_ok = true;
    in.display_uart_built = true; in.display_uart_ping_ran = true;
    in.display_uart_pong_ok = true; in.display_uart_timeout_ms = 250;
    in.measurement_ok = true;
    in.cartridge_codec_ran = true; in.cartridge_codec_ok = true;
    in.thermal_present = true; in.thermal_enabled = true; in.thermal_sensors_ok = true;
    return in;
}

static void test_good_passes(void) {
    phx_selftest_input_t in = good_input();
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    expect_true(r.verdict == PHX_SELFTEST_PASS, "good -> PASS");
    expect_true(r.count == 9, "good has 9 modules");
    expect_true(mod(&r, "camera") && mod(&r, "camera")->ok, "camera ok");
    expect_true(mod(&r, "nfc") && mod(&r, "nfc")->ok, "nfc ok");
    expect_true(mod(&r, "nvs") && mod(&r, "nvs")->ok, "nvs ok");
    expect_true(mod(&r, "measurement") && mod(&r, "measurement")->ok, "measurement ok");
    expect_true(mod(&r, "displayUart") && mod(&r, "displayUart")->ok, "displayUart ok");
    expect_true(mod(&r, "thermalChamber") && mod(&r, "thermalChamber")->ok, "thermal chamber ok");
}

static void test_thermal_chamber_block(void) {
    /* not fitted -> SKIP-style PASS, never FAIL (non-heated reader is healthy) */
    phx_selftest_input_t in = good_input();
    in.thermal_present = false;
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    const phx_selftest_module_t *t = mod(&r, "thermalChamber");
    expect_true(t && !t->present && strcmp(t->warning, "not_fitted") == 0, "thermal not_fitted");
    expect_true(r.verdict == PHX_SELFTEST_PASS, "not-fitted thermal does not fail the reader");

    /* enabled but a sensor is invalid -> FAIL (fail-closed) */
    in = good_input();
    in.thermal_present = true; in.thermal_enabled = true; in.thermal_sensors_ok = false;
    r = phx_selftest_evaluate(&in);
    t = mod(&r, "thermalChamber");
    expect_true(t && !t->ok && strcmp(t->warning, "sensor_invalid") == 0, "thermal sensor_invalid");
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "enabled heater + bad NTC -> FAIL");

    /* present but disabled -> PASS */
    in = good_input();
    in.thermal_present = true; in.thermal_enabled = false; in.thermal_sensors_ok = false;
    r = phx_selftest_evaluate(&in);
    t = mod(&r, "thermalChamber");
    expect_true(t && t->ok, "present + disabled -> ok (no heat, no fault)");
}

static void test_default_is_fail_closed(void) {
    phx_selftest_input_t in = phx_selftest_input_default();
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    /* measurement_ok false -> FAIL; camera not probed -> WARN (not required). */
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "default fail-closed (measurement)");
    expect_true(mod(&r, "measurement") && !mod(&r, "measurement")->ok, "default measurement not ok");
    expect_true(mod(&r, "camera") && !mod(&r, "camera")->ok, "default camera not ok");
}

static void test_camera(void) {
    phx_selftest_input_t in = good_input();
    in.camera_id_hi = 0x56; in.camera_id_lo = 0x47;     /* wrong sensor */
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "wrong chip -> FAIL");
    const phx_selftest_module_t *c = mod(&r, "camera");
    expect_true(c && !c->ok && strcmp(c->warning, "wrong_chip_id") == 0, "wrong chip warning");
    expect_true(c && c->present, "wrong chip still present");

    in = good_input();
    in.camera_probe_ran = false;                        /* not fitted */
    r = phx_selftest_evaluate(&in);
    c = mod(&r, "camera");
    expect_true(c && !c->present && strcmp(c->warning, "not_fitted") == 0, "camera not_fitted");
    expect_true(r.verdict == PHX_SELFTEST_WARN, "camera not fitted (optional) -> WARN");

    in.camera_required = true;                          /* now it must be there */
    r = phx_selftest_evaluate(&in);
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "camera required + not fitted -> FAIL");
}

static void test_nfc(void) {
    phx_selftest_input_t in = good_input();
    in.nfc_frontend = 3;                /* mock */
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    const phx_selftest_module_t *n = mod(&r, "nfc");
    expect_true(n && !n->present && strcmp(n->warning, "not_fitted") == 0, "nfc mock not_fitted");
    expect_true(r.verdict == PHX_SELFTEST_WARN, "nfc not fitted (optional) -> WARN");
    expect_true(n->ok, "nfc clean not-fitted still 'ok' when not required");

    in.nfc_required = true;
    r = phx_selftest_evaluate(&in);
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "nfc required + not fitted -> FAIL");

    in = good_input();
    in.nfc_probe_err = -1;              /* real frontend but unreachable */
    r = phx_selftest_evaluate(&in);
    n = mod(&r, "nfc");
    expect_true(n && !n->ok && strcmp(n->warning, "unreachable") == 0, "nfc unreachable");
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "fitted-but-unreachable nfc -> FAIL");
}

static void test_led(void) {
    phx_selftest_input_t in = good_input();
    in.led_backend_real = false;        /* dummy backend */
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    const phx_selftest_module_t *l = mod(&r, "led");
    expect_true(l && l->ok && strcmp(l->warning, "dummy_backend") == 0, "led dummy backend");
    expect_true(r.verdict == PHX_SELFTEST_WARN, "led dummy -> WARN");

    in.led_engine_ready = false;
    r = phx_selftest_evaluate(&in);
    l = mod(&r, "led");
    expect_true(l && !l->ok && strcmp(l->warning, "no_engine") == 0, "led no engine");
}

static void test_nvs(void) {
    phx_selftest_input_t in = good_input();
    in.nvs_results_ok = false;          /* one namespace unreadable */
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    const phx_selftest_module_t *nv = mod(&r, "nvs");
    expect_true(nv && !nv->ok && strcmp(nv->warning, "ns_unreadable") == 0, "nvs ns_unreadable");
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "nvs unreadable -> FAIL");
    expect_true(strstr(nv->detail, "results") != NULL, "nvs detail names failing ns");

    in = good_input();
    in.nvs_supported = false;           /* host-style build cannot probe */
    r = phx_selftest_evaluate(&in);
    nv = mod(&r, "nvs");
    expect_true(nv && nv->ok && strcmp(nv->warning, "probe_unsupported") == 0, "nvs probe_unsupported");
    expect_true(r.verdict == PHX_SELFTEST_WARN, "nvs unsupported -> WARN (not FAIL)");

    in = good_input();
    in.nvs_probe_ran = false;
    r = phx_selftest_evaluate(&in);
    nv = mod(&r, "nvs");
    expect_true(nv && strcmp(nv->warning, "not_probed") == 0, "nvs not_probed");
}

static void test_display_uart(void) {
    phx_selftest_input_t in = good_input();
    in.display_uart_ping_ran = false;
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    const phx_selftest_module_t *d = mod(&r, "displayUart");
    expect_true(d && !d->ok && strcmp(d->warning, "not_pinged") == 0, "displayUart not_pinged");
    expect_true(r.verdict == PHX_SELFTEST_WARN, "displayUart not pinged -> WARN");

    in = good_input();
    in.display_uart_pong_ok = false;    /* pinged, no answer */
    r = phx_selftest_evaluate(&in);
    d = mod(&r, "displayUart");
    expect_true(d && !d->ok && strcmp(d->warning, "no_pong") == 0, "displayUart no_pong");
    expect_true(r.verdict == PHX_SELFTEST_WARN, "no pong (optional) -> WARN");

    in.display_uart_required = true;
    r = phx_selftest_evaluate(&in);
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "no pong + required -> FAIL");
}

static void test_measurement_and_codec(void) {
    phx_selftest_input_t in = good_input();
    in.measurement_ok = false;
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "measurement fail -> FAIL");

    in = good_input();
    in.cartridge_codec_ok = false;
    r = phx_selftest_evaluate(&in);
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "codec fail -> FAIL");

    in = good_input();
    in.cartridge_codec_ran = false;
    r = phx_selftest_evaluate(&in);
    const phx_selftest_module_t *cc = mod(&r, "cartridgeCodec");
    expect_true(cc && strcmp(cc->warning, "not_run") == 0, "codec not_run -> WARN token");
    expect_true(r.verdict == PHX_SELFTEST_WARN, "codec not run -> WARN");
}

static void test_null_is_fail(void) {
    phx_selftest_report_t r = phx_selftest_evaluate(NULL);
    expect_true(r.verdict == PHX_SELFTEST_FAIL, "NULL -> FAIL");
}

static void test_json(void) {
    phx_selftest_input_t in = good_input();
    phx_selftest_report_t r = phx_selftest_evaluate(&in);
    char buf[2048];
    int n = phx_selftest_report_to_json(&r, buf, (int)sizeof(buf));
    expect_true(n > 0, "json wrote bytes");
    expect_true(strstr(buf, "\"modules\":{") != NULL, "json has modules");
    expect_true(strstr(buf, "\"camera\":{") != NULL, "json has camera");
    expect_true(strstr(buf, "\"verdict\":\"PASS\"") != NULL, "json has verdict PASS");
    expect_true(strstr(buf, "\"present\":true") != NULL, "json has present");

    /* Truncation safety: too-small buffer returns -1 and never overflows. */
    char small[16];
    n = phx_selftest_report_to_json(&r, small, (int)sizeof(small));
    expect_true(n == -1, "small buffer -> -1");
    expect_true(small[sizeof(small) - 1] == '\0', "small buffer NUL-terminated");

    expect_true(phx_selftest_report_to_json(&r, NULL, 10) == -1, "NULL buf -> -1");
}

int main(void) {
    test_good_passes();
    test_default_is_fail_closed();
    test_thermal_chamber_block();
    test_camera();
    test_nfc();
    test_led();
    test_nvs();
    test_display_uart();
    test_measurement_and_codec();
    test_null_is_fail();
    test_json();
    if (failures) {
        fprintf(stderr, "%d selftest test(s) failed\n", failures);
        return 1;
    }
    puts("selftest tests passed");
    return 0;
}
