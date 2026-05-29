/*
 * Polaris One — structured hardware self-test evaluator (clean-room).
 * See phx_selftest.h for the contract and verdict policy.
 */

#include "phx_selftest.h"

#include <stdio.h>
#include <string.h>

/* Expected OV9281 product id (public OV9281 datasheet rev 2.04: registers
 * 0x300A/0x300B read back 0x92/0x81). Kept local so the pure evaluator does
 * not need to pull in the camera driver header (and esp_err.h) on the host. */
#define PHX_SELFTEST_OV9281_ID_HI 0x92
#define PHX_SELFTEST_OV9281_ID_LO 0x81

/* NFC frontend enum values, mirrored from phx_nfc.h to keep this module
 * host-buildable without the driver header. */
#define PHX_SELFTEST_NFC_PN5180     1
#define PHX_SELFTEST_NFC_ST25R3916  2

static phx_selftest_verdict_t worst(phx_selftest_verdict_t a, phx_selftest_verdict_t b) {
    return (a > b) ? a : b;
}

static void set_str(char *dst, int cap, const char *src) {
    if (cap <= 0) return;
    if (!src) { dst[0] = '\0'; return; }
    int i = 0;
    for (; src[i] && i < cap - 1; ++i) dst[i] = src[i];
    dst[i] = '\0';
}

/* Fill one module slot and return its severity. */
static phx_selftest_verdict_t push(phx_selftest_report_t *rep, const char *name,
                                   bool present, bool probed, bool ok,
                                   const char *warning, const char *detail,
                                   phx_selftest_verdict_t sev) {
    if (rep->count >= PHX_SELFTEST_MAX_MODULES) return sev;
    phx_selftest_module_t *m = &rep->modules[rep->count++];
    m->name    = name;
    m->present = present;
    m->probed  = probed;
    m->ok      = ok;
    set_str(m->warning, PHX_SELFTEST_WARNING_LEN, warning ? warning : "");
    set_str(m->detail,  PHX_SELFTEST_DETAIL_LEN,  detail  ? detail  : "");
    return sev;
}

phx_selftest_input_t phx_selftest_input_default(void) {
    phx_selftest_input_t in;
    memset(&in, 0, sizeof(in));      /* fail-closed: every "ok" false */
    in.camera_built   = true;
    in.camera_required = false;      /* reportability gate (phx_qc) blocks results, not SELFTEST */
    in.nfc_built      = true;
    in.nfc_required   = false;
    in.battery_built  = true;
    in.battery_required = false;
    in.led_built      = true;
    in.display_uart_built = true;
    in.display_uart_required = false;
    return in;
}

phx_selftest_report_t phx_selftest_evaluate(const phx_selftest_input_t *in) {
    phx_selftest_report_t rep;
    memset(&rep, 0, sizeof(rep));

    if (!in) {
        push(&rep, "selftest", false, false, false, "null_input",
             "no self-test input", PHX_SELFTEST_FAIL);
        rep.verdict = PHX_SELFTEST_FAIL;
        return rep;
    }

    phx_selftest_verdict_t v = PHX_SELFTEST_PASS;
    char detail[PHX_SELFTEST_DETAIL_LEN];

    /* ---------------- camera ---------------- */
    if (!in->camera_built) {
        v = worst(v, push(&rep, "camera", false, false, false, "not_built",
                          "camera driver not built",
                          in->camera_required ? PHX_SELFTEST_FAIL : PHX_SELFTEST_WARN));
    } else if (in->camera_probe_ran && in->camera_probe_err == 0) {
        if (in->camera_id_hi == PHX_SELFTEST_OV9281_ID_HI &&
            in->camera_id_lo == PHX_SELFTEST_OV9281_ID_LO) {
            snprintf(detail, sizeof(detail), "OV9281 id 0x%02X/0x%02X",
                     in->camera_id_hi, in->camera_id_lo);
            v = worst(v, push(&rep, "camera", true, true, true, "", detail, PHX_SELFTEST_PASS));
        } else {
            snprintf(detail, sizeof(detail), "unexpected id 0x%02X/0x%02X (want 0x92/0x81)",
                     in->camera_id_hi, in->camera_id_lo);
            v = worst(v, push(&rep, "camera", true, true, false, "wrong_chip_id",
                              detail, PHX_SELFTEST_FAIL));
        }
    } else {
        snprintf(detail, sizeof(detail), "OV9281 not detected (err %d)", in->camera_probe_err);
        v = worst(v, push(&rep, "camera", false, in->camera_probe_ran, false, "not_fitted",
                          detail, in->camera_required ? PHX_SELFTEST_FAIL : PHX_SELFTEST_WARN));
    }

    /* ---------------- nfc ---------------- */
    bool nfc_real = (in->nfc_frontend == PHX_SELFTEST_NFC_PN5180 ||
                     in->nfc_frontend == PHX_SELFTEST_NFC_ST25R3916);
    if (nfc_real) {
        if (in->nfc_probe_err == 0) {
            snprintf(detail, sizeof(detail), "frontend reachable, tag %s",
                     in->nfc_tag_present ? "present" : "absent");
            v = worst(v, push(&rep, "nfc", true, in->nfc_probe_ran, true, "", detail, PHX_SELFTEST_PASS));
        } else {
            snprintf(detail, sizeof(detail), "frontend unreachable (err %d)", in->nfc_probe_err);
            v = worst(v, push(&rep, "nfc", true, in->nfc_probe_ran, false, "unreachable",
                              detail, PHX_SELFTEST_FAIL));
        }
    } else {
        v = worst(v, push(&rep, "nfc", false, in->nfc_probe_ran, !in->nfc_required, "not_fitted",
                          "no real NFC frontend (mock/unknown)",
                          in->nfc_required ? PHX_SELFTEST_FAIL : PHX_SELFTEST_WARN));
    }

    /* ---------------- battery / charger ---------------- */
    if (in->battery_probe_ran && in->battery_probe_err == 0) {
        snprintf(detail, sizeof(detail), "BQ24296 rev 0x%02X", in->battery_part_rev);
        v = worst(v, push(&rep, "battery", true, true, true, "", detail, PHX_SELFTEST_PASS));
    } else {
        snprintf(detail, sizeof(detail), "charger not probed (err %d)", in->battery_probe_err);
        v = worst(v, push(&rep, "battery", false, in->battery_probe_ran, false, "not_fitted",
                          detail, in->battery_required ? PHX_SELFTEST_FAIL : PHX_SELFTEST_WARN));
    }

    /* ---------------- LED engine ---------------- */
    if (in->led_engine_ready) {
        if (in->led_backend_real) {
            snprintf(detail, sizeof(detail), "WS2812 backend, %d px", in->led_pixel_count);
            v = worst(v, push(&rep, "led", in->led_built, true, true, "", detail, PHX_SELFTEST_PASS));
        } else {
            snprintf(detail, sizeof(detail), "dummy LED backend (%d px, no data GPIO)",
                     in->led_pixel_count);
            v = worst(v, push(&rep, "led", in->led_built, true, true, "dummy_backend",
                              detail, PHX_SELFTEST_WARN));
        }
    } else {
        v = worst(v, push(&rep, "led", in->led_built, true, false, "no_engine",
                          "LED engine not initialised", PHX_SELFTEST_WARN));
    }

    /* ---------------- NVS namespaces ---------------- */
    if (!in->nvs_probe_ran) {
        v = worst(v, push(&rep, "nvs", false, false, false, "not_probed",
                          "NVS not probed", PHX_SELFTEST_WARN));
    } else if (!in->nvs_supported) {
        v = worst(v, push(&rep, "nvs", true, true, true, "probe_unsupported",
                          "NVS probe not available on this build", PHX_SELFTEST_WARN));
    } else {
        bool all_ok = in->nvs_settings_ok && in->nvs_calibration_ok &&
                      in->nvs_results_ok && in->nvs_metadata_cache_ok &&
                      in->nvs_audit_ok;
        if (all_ok) {
            v = worst(v, push(&rep, "nvs", true, true, true, "",
                              "settings/calibration/results/metadata/audit readable", PHX_SELFTEST_PASS));
        } else {
            snprintf(detail, sizeof(detail), "unreadable:%s%s%s%s%s",
                     in->nvs_settings_ok    ? "" : " settings",
                     in->nvs_calibration_ok ? "" : " calibration",
                     in->nvs_results_ok     ? "" : " results",
                     in->nvs_metadata_cache_ok ? "" : " metadata",
                     in->nvs_audit_ok       ? "" : " audit");
            v = worst(v, push(&rep, "nvs", true, true, false, "ns_unreadable",
                              detail, PHX_SELFTEST_FAIL));
        }
    }

    /* ---------------- Reader↔Display UART ---------------- */
    if (!in->display_uart_built) {
        v = worst(v, push(&rep, "displayUart", false, false, false, "not_built",
                          "display UART not configured",
                          in->display_uart_required ? PHX_SELFTEST_FAIL : PHX_SELFTEST_WARN));
    } else if (!in->display_uart_ping_ran) {
        snprintf(detail, sizeof(detail), "link configured, ping not run (timeout %d ms)",
                 in->display_uart_timeout_ms);
        v = worst(v, push(&rep, "displayUart", true, false, false, "not_pinged",
                          detail, PHX_SELFTEST_WARN));
    } else if (in->display_uart_pong_ok) {
        snprintf(detail, sizeof(detail), "display answered within %d ms",
                 in->display_uart_timeout_ms);
        v = worst(v, push(&rep, "displayUart", true, true, true, "", detail, PHX_SELFTEST_PASS));
    } else {
        snprintf(detail, sizeof(detail), "no pong within %d ms", in->display_uart_timeout_ms);
        v = worst(v, push(&rep, "displayUart", true, true, false, "no_pong",
                          detail, in->display_uart_required ? PHX_SELFTEST_FAIL : PHX_SELFTEST_WARN));
    }

    /* ---------------- measurement pipeline ---------------- */
    if (in->measurement_ok) {
        v = worst(v, push(&rep, "measurement", true, true, true, "",
                          "pipeline self-check ok", PHX_SELFTEST_PASS));
    } else {
        v = worst(v, push(&rep, "measurement", true, true, false, "pipeline_fail",
                          "measurement pipeline self-check failed", PHX_SELFTEST_FAIL));
    }

    /* ---------------- cartridge codec ---------------- */
    if (!in->cartridge_codec_ran) {
        v = worst(v, push(&rep, "cartridgeCodec", true, false, false, "not_run",
                          "codec self-test not run", PHX_SELFTEST_WARN));
    } else if (in->cartridge_codec_ok) {
        v = worst(v, push(&rep, "cartridgeCodec", true, true, true, "",
                          "encode/decode round-trip ok", PHX_SELFTEST_PASS));
    } else {
        v = worst(v, push(&rep, "cartridgeCodec", true, true, false, "codec_fail",
                          "codec round-trip failed", PHX_SELFTEST_FAIL));
    }

    /* ---------------- heated cartridge chamber (optional, C-145) ---------------- */
    if (!in->thermal_present) {
        v = worst(v, push(&rep, "thermalChamber", false, false, true, "not_fitted",
                          "heated chamber not fitted", PHX_SELFTEST_PASS));
    } else if (in->thermal_enabled && !in->thermal_sensors_ok) {
        v = worst(v, push(&rep, "thermalChamber", true, true, false, "sensor_invalid",
                          "heater enabled but a chamber/safety NTC is invalid",
                          PHX_SELFTEST_FAIL));
    } else {
        v = worst(v, push(&rep, "thermalChamber", true, true, true, "",
                          in->thermal_enabled ? "heated chamber sensors ok"
                                              : "heated chamber present, disabled",
                          PHX_SELFTEST_PASS));
    }

    rep.verdict = v;
    return rep;
}

/* Minimal JSON string escaper: handles the characters that can appear in a
 * detail/warning string. Returns bytes written (excluding NUL). */
static int json_escape(const char *s, char *out, int cap) {
    int o = 0;
    for (int i = 0; s && s[i] && o < cap - 1; ++i) {
        char c = s[i];
        if (c == '"' || c == '\\') {
            if (o + 2 >= cap) break;
            out[o++] = '\\';
            out[o++] = c;
        } else if ((unsigned char)c < 0x20) {
            /* drop control characters */
        } else {
            out[o++] = c;
        }
    }
    out[o] = '\0';
    return o;
}

int phx_selftest_report_to_json(const phx_selftest_report_t *rep, char *buf, int cap) {
    if (!rep || !buf || cap <= 0) return -1;
    int o = 0;
    int n = snprintf(buf + o, cap - o, "{\"modules\":{");
    if (n < 0 || n >= cap - o) { buf[cap - 1] = '\0'; return -1; }
    o += n;

    for (int i = 0; i < rep->count; ++i) {
        const phx_selftest_module_t *m = &rep->modules[i];
        char w[PHX_SELFTEST_WARNING_LEN * 2];
        char d[PHX_SELFTEST_DETAIL_LEN * 2];
        json_escape(m->warning, w, (int)sizeof(w));
        json_escape(m->detail, d, (int)sizeof(d));
        n = snprintf(buf + o, cap - o,
                     "%s\"%s\":{\"present\":%s,\"probed\":%s,\"ok\":%s,"
                     "\"warning\":\"%s\",\"detail\":\"%s\"}",
                     (i == 0) ? "" : ",",
                     m->name ? m->name : "?",
                     m->present ? "true" : "false",
                     m->probed  ? "true" : "false",
                     m->ok      ? "true" : "false",
                     w, d);
        if (n < 0 || n >= cap - o) { buf[cap - 1] = '\0'; return -1; }
        o += n;
    }

    n = snprintf(buf + o, cap - o, "},\"verdict\":\"%s\"}",
                 phx_selftest_verdict_str(rep->verdict));
    if (n < 0 || n >= cap - o) { buf[cap - 1] = '\0'; return -1; }
    o += n;
    return o;
}

const char *phx_selftest_verdict_str(phx_selftest_verdict_t v) {
    switch (v) {
        case PHX_SELFTEST_PASS: return "PASS";
        case PHX_SELFTEST_WARN: return "WARN";
        case PHX_SELFTEST_FAIL: return "FAIL";
        default:                return "UNKNOWN";
    }
}

const phx_selftest_module_t *phx_selftest_find(const phx_selftest_report_t *rep,
                                               const char *name) {
    if (!rep || !name) return NULL;
    for (int i = 0; i < rep->count; ++i) {
        if (rep->modules[i].name && strcmp(rep->modules[i].name, name) == 0) {
            return &rep->modules[i];
        }
    }
    return NULL;
}
