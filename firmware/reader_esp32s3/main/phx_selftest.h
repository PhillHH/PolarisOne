#pragma once

/*
 * Polaris One — structured hardware self-test evaluator (clean-room).
 *
 * SELFTEST aggregates a probe of each hardware block (camera, NFC frontend,
 * charger, LED engine, NVS namespaces, the Reader↔Display UART link, the
 * measurement pipeline and the cartridge codec) into a per-module result and
 * one overall verdict. It is the firmware foundation for two-board bring-up:
 * the host tool `phoenix_hardware_bringup.py` parses this output and reports
 * PASS / WARN / FAIL per block.
 *
 * Design mirrors phx_qc: a PURE evaluator over a flat primitive input struct,
 * so it is fully host-testable. reader_main.c does the actual hardware probes
 * (SCCB chip-id read, NFC inventory, charger I2C, NVS open, …), flattens the
 * results into phx_selftest_input_t and calls phx_selftest_evaluate(). No
 * hardware access happens in this module.
 *
 * Per-module result shape (matches the documented JSON):
 *     { "present": bool, "probed": bool, "ok": bool,
 *       "warning": "<token>", "detail": "<human text>" }
 *
 *   present — hardware is fitted / the namespace exists
 *   probed  — a probe was actually attempted this cycle
 *   ok      — the probe succeeded and the block is healthy
 *   warning — short machine token ("" when none): "not_fitted", "dummy_backend",
 *             "wrong_chip_id", "ns_unreadable", "not_pinged", …
 *   detail  — one-line human-readable description
 *
 * Verdict policy is bring-up-friendly: only a genuinely broken block FAILs
 * (wrong camera chip, unreadable NVS, broken measurement pipeline, codec
 * failure, or a fitted-but-unreachable NFC frontend). Optional hardware that
 * is simply not fitted WARNs. The MEASURE reportability safety rule
 * ("only a real camera frame is reportable") is enforced separately in
 * phx_qc / the bring-up tool and is NOT relaxed by a SELFTEST PASS.
 *
 * REGULATORY SCOPE (IVDR Class A): this is a technical board diagnostic, not a
 * diagnosis. No AI, no patient data.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PHX_SELFTEST_WARNING_LEN  24
#define PHX_SELFTEST_DETAIL_LEN   80
#define PHX_SELFTEST_MAX_MODULES  10

typedef enum {
    PHX_SELFTEST_PASS = 0,
    PHX_SELFTEST_WARN,
    PHX_SELFTEST_FAIL,
} phx_selftest_verdict_t;

typedef struct {
    const char *name;                              /* stable key, e.g. "camera" */
    bool        present;
    bool        probed;
    bool        ok;
    char        warning[PHX_SELFTEST_WARNING_LEN];
    char        detail[PHX_SELFTEST_DETAIL_LEN];
} phx_selftest_module_t;

/* Flat probe inputs. reader_main.c fills these from the live drivers/stores.
 * Defaults (phx_selftest_input_default) are fail-closed: every "ok" is false
 * so an unpopulated input does not pass. */
typedef struct {
    /* camera (OV9281 over SCCB) */
    bool    camera_built;        /* driver compiled in */
    bool    camera_probe_ran;    /* phx_camera_probe_id() attempted */
    int     camera_probe_err;    /* esp_err_t as int; 0 == ESP_OK */
    uint8_t camera_id_hi;        /* sensor id high byte (expect 0x92) */
    uint8_t camera_id_lo;        /* sensor id low  byte (expect 0x81) */
    bool    camera_required;     /* escalate "not fitted" from WARN to FAIL */

    /* nfc frontend */
    bool    nfc_built;
    int     nfc_frontend;        /* phx_nfc_frontend_t: 0 unknown,1 PN5180,2 ST25R3916,3 mock */
    bool    nfc_probe_ran;
    int     nfc_probe_err;       /* 0 == ESP_OK */
    bool    nfc_tag_present;
    bool    nfc_required;        /* escalate "not fitted" from WARN to FAIL */

    /* battery / charger */
    bool    battery_built;
    bool    battery_probe_ran;
    int     battery_probe_err;   /* 0 == ESP_OK */
    uint8_t battery_part_rev;
    bool    battery_required;    /* escalate "not fitted" from WARN to FAIL */

    /* LED engine */
    bool    led_built;
    bool    led_engine_ready;    /* engine object created */
    bool    led_backend_real;    /* real WS2812/SK6812 backend (not the dummy) */
    int     led_pixel_count;

    /* NVS namespaces (settings/calibration/results/metadata/audit) */
    bool    nvs_probe_ran;
    bool    nvs_supported;       /* false on a build that cannot probe (host stub) */
    bool    nvs_settings_ok;
    bool    nvs_calibration_ok;
    bool    nvs_results_ok;
    bool    nvs_metadata_cache_ok;
    bool    nvs_audit_ok;

    /* Reader↔Display UART link */
    bool    display_uart_built;
    bool    display_uart_ping_ran;
    bool    display_uart_pong_ok;
    int     display_uart_timeout_ms;
    bool    display_uart_required;

    /* measurement pipeline self-check (pure math, always available) */
    bool    measurement_ok;

    /* cartridge codec round-trip self-test */
    bool    cartridge_codec_ran;
    bool    cartridge_codec_ok;

    /* heated cartridge chamber (optional; C-145). Absent board feature -> SKIP,
     * never FAIL. Enabled with invalid NTC(s) -> FAIL (fail-closed). */
    bool    thermal_present;     /* board thermal feature compiled/available */
    bool    thermal_enabled;     /* heating currently enabled at runtime */
    bool    thermal_sensors_ok;  /* both chamber + safety NTCs valid */
} phx_selftest_input_t;

typedef struct {
    phx_selftest_module_t  modules[PHX_SELFTEST_MAX_MODULES];
    uint8_t                count;
    phx_selftest_verdict_t verdict;
} phx_selftest_report_t;

/* Fail-closed defaults: built/required flags set per policy, every probe
 * result false. The camera is the only block whose absence is, by itself,
 * left as WARN (camera_required defaults false — the reportability gate in
 * phx_qc is what blocks results without a real camera frame). */
phx_selftest_input_t  phx_selftest_input_default(void);

/* Pure, deterministic evaluation. NULL input -> a single FAIL module. */
phx_selftest_report_t phx_selftest_evaluate(const phx_selftest_input_t *in);

/* Serialise the report as a JSON object:
 *   {"modules":{"camera":{...},...},"verdict":"PASS"}
 * Returns the number of bytes written (excluding the NUL), or -1 on a bad
 * argument. Output is always NUL-terminated and never overflows `cap`. */
int phx_selftest_report_to_json(const phx_selftest_report_t *rep, char *buf, int cap);

const char *phx_selftest_verdict_str(phx_selftest_verdict_t v);

/* Look up a module by name; NULL if not present. */
const phx_selftest_module_t *phx_selftest_find(const phx_selftest_report_t *rep,
                                               const char *name);

#ifdef __cplusplus
}
#endif
