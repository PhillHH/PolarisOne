/*
 * Polaris One — Factory / Periodic / Service QC workflow (clean-room, C-138).
 * See phx_factory_qc.h for the contract and regulatory scope.
 */

#include "phx_factory_qc.h"

#include <stdio.h>
#include <string.h>

static const char *const STEP_NAME[PHX_FQC_STEP_COUNT] = {
    "Bottom PCB barcode",
    "Top PCB barcode",
    "Camera PCB barcode",
    "Reader FW version",
    "Display FW version",
    "Calibration write",
    "White reference",
    "Colorimetric QC",
    "Fluorescent QC",
    "LED ring",
    "USB-C flip",
    "Upper button",
    "Reset button",
    "Display/touch",
    "Sticker/UDI barcode",
};

/* operator hint shown only when a step is FAIL/WARN */
static const char *const STEP_HINT[PHX_FQC_STEP_COUNT] = {
    "scan bottom PCB barcode",
    "scan top PCB barcode",
    "scan camera PCB barcode",
    "capture reader FW version",
    "capture display FW version",
    "write/verify calibration",
    "insert white reference adapter",
    "run colorimetric QC cartridge",
    "run fluorescent QC cartridge",
    "check LED ring is white",
    "flip USB-C and reconnect",
    "press upper button",
    "press reset button",
    "check display/touch",
    "scan sticker/UDI barcode",
};

static void cpy(char *dst, int cap, const char *src) {
    if (cap <= 0) return;
    if (!src) { dst[0] = '\0'; return; }
    int i = 0;
    for (; src[i] && i < cap - 1; ++i) dst[i] = src[i];
    dst[i] = '\0';
}

const char *phx_fqc_step_name(phx_fqc_step_id_t id) {
    if (id < 0 || id >= PHX_FQC_STEP_COUNT) return "?";
    return STEP_NAME[id];
}

bool phx_factory_qc_step_required(phx_fqc_session_t session,
                                  phx_fqc_step_id_t step,
                                  bool fluorescent_required) {
    if (step == PHX_FQC_STEP_FLUORESCENT_QC) return fluorescent_required;
    switch (session) {
        case PHX_FQC_SESSION_FACTORY_FINAL:
            return true;  /* every other step is required at end-of-line */
        case PHX_FQC_SESSION_PERIODIC:
            /* periodic field check only runs the QC cartridges */
            return step == PHX_FQC_STEP_COLORIMETRIC_QC;
        case PHX_FQC_SESSION_SERVICE:
            /* board is already built + labelled: skip PCB/sticker barcodes */
            switch (step) {
                case PHX_FQC_STEP_BOTTOM_PCB_BARCODE:
                case PHX_FQC_STEP_TOP_PCB_BARCODE:
                case PHX_FQC_STEP_CAMERA_PCB_BARCODE:
                case PHX_FQC_STEP_STICKER_UDI:
                    return false;
                default:
                    return true;
            }
        default:
            return false;
    }
}

phx_fqc_input_t phx_factory_qc_input_default(phx_fqc_session_t session) {
    phx_fqc_input_t in;
    memset(&in, 0, sizeof(in));   /* fail-closed: every step not attempted */
    in.session = session;
    in.fluorescent_required = false;
    return in;
}

void phx_factory_qc_set(phx_fqc_input_t *in, phx_fqc_step_id_t step,
                        bool attempted, bool ok, uint16_t error_code) {
    if (!in || step < 0 || step >= PHX_FQC_STEP_COUNT) return;
    in->step[step].attempted = attempted;
    in->step[step].ok = ok;
    in->step[step].error_code = error_code;
}

void phx_factory_qc_set_barcode(phx_fqc_input_t *in, phx_fqc_step_id_t step,
                                const char *code) {
    if (!in || step < 0 || step >= PHX_FQC_STEP_COUNT) return;
    bool ok = (code != NULL) && (strlen(code) >= 4);
    in->step[step].attempted = (code != NULL) && (code[0] != '\0');
    in->step[step].ok = ok;
    in->step[step].error_code = 0;
}

static phx_identity_role_t expected_identity_role(phx_fqc_step_id_t step) {
    switch (step) {
        case PHX_FQC_STEP_BOTTOM_PCB_BARCODE: return PHX_ID_ROLE_PCB_BOTTOM;
        case PHX_FQC_STEP_TOP_PCB_BARCODE:    return PHX_ID_ROLE_PCB_TOP;
        case PHX_FQC_STEP_CAMERA_PCB_BARCODE: return PHX_ID_ROLE_PCB_CAMERA;
        case PHX_FQC_STEP_STICKER_UDI:        return PHX_ID_ROLE_READER_STICKER;
        default:                              return PHX_ID_ROLE_UNKNOWN;
    }
}

void phx_factory_qc_set_identity(phx_fqc_input_t *in, phx_fqc_step_id_t step,
                                 const phx_identity_t *identity) {
    if (!in || step < 0 || step >= PHX_FQC_STEP_COUNT) return;
    phx_identity_role_t expected = expected_identity_role(step);
    if (expected == PHX_ID_ROLE_UNKNOWN) {
        phx_factory_qc_set(in, step, identity != NULL, false, 1003u);
        return;
    }
    if (!identity) {
        phx_factory_qc_set(in, step, false, false, 1000u);
        return;
    }
    bool has_value = identity->serial[0] || identity->gtin[0] || identity->raw[0];
    bool ok = has_value && identity->role == expected;
    phx_factory_qc_set(in, step, has_value, ok, ok ? 0u : 1001u);
}

void phx_factory_qc_set_qc_value(phx_fqc_input_t *in, phx_fqc_step_id_t step,
                                 float value, float low, float high) {
    if (!in || step < 0 || step >= PHX_FQC_STEP_COUNT) return;
    bool ok = (low < high) && (value >= low) && (value <= high);
    in->step[step].attempted = true;
    in->step[step].ok = ok;
    in->step[step].error_code = 0;
}

phx_fqc_report_t phx_factory_qc_evaluate(const phx_fqc_input_t *in) {
    phx_fqc_report_t r;
    memset(&r, 0, sizeof(r));
    r.reportable = false;

    if (!in) {
        r.session = PHX_FQC_SESSION_FACTORY_FINAL;
        r.verdict = PHX_FQC_FAIL;
        r.fail_count = 1;
        r.failed_required_count = 1;
        return r;
    }

    r.session = in->session;
    cpy(r.serial, sizeof(r.serial), in->serial);
    cpy(r.operator_id, sizeof(r.operator_id), in->operator_id);
    cpy(r.station_id, sizeof(r.station_id), in->station_id);
    cpy(r.fw_reader, sizeof(r.fw_reader), in->fw_reader);
    cpy(r.fw_display, sizeof(r.fw_display), in->fw_display);
    cpy(r.calibration_version, sizeof(r.calibration_version), in->calibration_version);
    r.step_count = PHX_FQC_STEP_COUNT;

    for (int i = 0; i < PHX_FQC_STEP_COUNT; ++i) {
        phx_fqc_step_t *s = &r.steps[i];
        const phx_fqc_step_input_t *si = &in->step[i];
        bool required = phx_factory_qc_step_required(in->session, (phx_fqc_step_id_t)i,
                                                     in->fluorescent_required);
        s->id = (phx_fqc_step_id_t)i;
        s->name = STEP_NAME[i];
        s->required = required;
        s->error_code = si->error_code;
        s->at_counter = in->counter;
        s->hint[0] = '\0';

        phx_fqc_status_t st;
        if (!si->attempted) {
            st = required ? PHX_FQC_FAIL : PHX_FQC_SKIP;
        } else if (si->ok) {
            st = PHX_FQC_PASS;
        } else {
            st = required ? PHX_FQC_FAIL : PHX_FQC_WARN;
        }
        s->status = st;
        if (st == PHX_FQC_FAIL || st == PHX_FQC_WARN) {
            cpy(s->hint, sizeof(s->hint), STEP_HINT[i]);
        }

        switch (st) {
            case PHX_FQC_PASS: r.pass_count++; break;
            case PHX_FQC_WARN: r.warn_count++; break;
            case PHX_FQC_FAIL: r.fail_count++; if (required) r.failed_required_count++; break;
            case PHX_FQC_SKIP: r.skip_count++; break;
            default: break;
        }
    }

    r.verdict = (r.failed_required_count > 0) ? PHX_FQC_FAIL
              : (r.warn_count > 0)            ? PHX_FQC_WARN
                                              : PHX_FQC_PASS;
    return r;
}

/* minimal JSON escaper for the metadata strings (no control chars) */
static int jesc(const char *s, char *out, int cap) {
    int o = 0;
    for (int i = 0; s && s[i] && o < cap - 1; ++i) {
        char c = s[i];
        if (c == '"' || c == '\\') {
            if (o + 2 >= cap) break;
            out[o++] = '\\'; out[o++] = c;
        } else if ((unsigned char)c >= 0x20) {
            out[o++] = c;
        }
    }
    out[o] = '\0';
    return o;
}

int phx_factory_qc_report_to_json(const phx_fqc_report_t *r, char *buf, int cap) {
    if (!r || !buf || cap <= 0) return -1;
    char serial[PHX_FQC_SERIAL_LEN * 2], op[PHX_FQC_ID_LEN * 2], st[PHX_FQC_ID_LEN * 2];
    char fwr[PHX_FQC_VERSION_LEN * 2], fwd[PHX_FQC_VERSION_LEN * 2], cv[PHX_FQC_CALVER_LEN * 2];
    jesc(r->serial, serial, (int)sizeof(serial));
    jesc(r->operator_id, op, (int)sizeof(op));
    jesc(r->station_id, st, (int)sizeof(st));
    jesc(r->fw_reader, fwr, (int)sizeof(fwr));
    jesc(r->fw_display, fwd, (int)sizeof(fwd));
    jesc(r->calibration_version, cv, (int)sizeof(cv));

    int o = 0, n;
    n = snprintf(buf + o, cap - o,
                 "{\"session\":\"%s\",\"serial\":\"%s\",\"operator\":\"%s\","
                 "\"station\":\"%s\",\"fwReader\":\"%s\",\"fwDisplay\":\"%s\","
                 "\"calibrationVersion\":\"%s\",\"verdict\":\"%s\",\"reportable\":false,"
                 "\"counts\":{\"pass\":%u,\"warn\":%u,\"fail\":%u,\"skip\":%u,"
                 "\"failedRequired\":%u},\"steps\":[",
                 phx_fqc_session_str(r->session), serial, op, st, fwr, fwd, cv,
                 phx_fqc_status_str(r->verdict),
                 r->pass_count, r->warn_count, r->fail_count, r->skip_count,
                 r->failed_required_count);
    if (n < 0 || n >= cap - o) { buf[cap - 1] = '\0'; return -1; }
    o += n;

    for (int i = 0; i < r->step_count; ++i) {
        const phx_fqc_step_t *s = &r->steps[i];
        char hint[PHX_FQC_HINT_LEN * 2];
        jesc(s->hint, hint, (int)sizeof(hint));
        n = snprintf(buf + o, cap - o,
                     "%s{\"id\":%d,\"name\":\"%s\",\"required\":%s,\"status\":\"%s\","
                     "\"errorCode\":%u,\"hint\":\"%s\"}",
                     (i == 0) ? "" : ",",
                     (int)s->id, s->name ? s->name : "?",
                     s->required ? "true" : "false",
                     phx_fqc_status_str(s->status),
                     s->error_code, hint);
        if (n < 0 || n >= cap - o) { buf[cap - 1] = '\0'; return -1; }
        o += n;
    }

    n = snprintf(buf + o, cap - o, "]}");
    if (n < 0 || n >= cap - o) { buf[cap - 1] = '\0'; return -1; }
    o += n;
    return o;
}

const char *phx_fqc_status_str(phx_fqc_status_t s) {
    switch (s) {
        case PHX_FQC_PENDING: return "PENDING";
        case PHX_FQC_PASS:    return "PASS";
        case PHX_FQC_WARN:    return "WARN";
        case PHX_FQC_FAIL:    return "FAIL";
        case PHX_FQC_SKIP:    return "SKIP";
        default:              return "UNKNOWN";
    }
}

const char *phx_fqc_session_str(phx_fqc_session_t s) {
    switch (s) {
        case PHX_FQC_SESSION_FACTORY_FINAL: return "factory_final";
        case PHX_FQC_SESSION_PERIODIC:      return "periodic";
        case PHX_FQC_SESSION_SERVICE:       return "service";
        default:                            return "unknown";
    }
}
