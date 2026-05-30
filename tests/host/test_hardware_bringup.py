#!/usr/bin/env python3
"""Tests for host_tools/phoenix_hardware_bringup.py using simulated JSON.

Pure python, no serial / no device. Focus: the Class-A safety rule that
only a real camera frame may be reportable, plus malformed-input handling.
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "host_tools"))

import phoenix_hardware_bringup as bu  # noqa: E402

failures = 0


def check(cond, name):
    global failures
    if not cond:
        print(f"FAIL: {name}")
        failures += 1


# ---- MEASURE JSON fixtures ----
MEAS_CAMERA_OK = (
    '{"device":"reader","event":"MEASURE_DONE",'
    '"acquisition":{"source":"camera","ok":true,"cameraAttempts":1,"mean":120,"stddev":40},'
    '"qc":{"verdict":"PASS","score":0.92,"flags":0,"hint":"ok","blockReportableResult":false},'
    '"reportable":true,'
    '"interpretation":{"status":"normal","severity":"ok","label":"optimal","referenceRange":"4 - 6.5 %"},'
    '"resultRecordId":7,"calibrated":true,"uptime_ms":1000}'
)
MEAS_SYNTHETIC_OK = (   # correct device behaviour: synthetic -> non-reportable + qc FAIL
    '{"device":"reader","event":"MEASURE_DONE",'
    '"acquisition":{"source":"synthetic","ok":true,"cameraAttempts":3,"mean":110,"stddev":35},'
    '"qc":{"verdict":"FAIL","score":0.4,"flags":1024,"hint":"rerun_test","blockReportableResult":true},'
    '"reportable":false,'
    '"interpretation":{"status":"invalid","severity":"alert","label":"invalid","referenceRange":"4 - 6.5 %"},'
    '"resultRecordId":8,"calibrated":true,"uptime_ms":1100}'
)
MEAS_NONE_OK = (
    '{"device":"reader","event":"MEASURE_DONE",'
    '"acquisition":{"source":"none","ok":false,"cameraAttempts":3,"mean":0,"stddev":0},'
    '"qc":{"verdict":"FAIL","flags":1,"blockReportableResult":true},'
    '"reportable":false,'
    '"interpretation":{"status":"invalid","severity":"alert","label":"invalid","referenceRange":""},'
    '"resultRecordId":0,"uptime_ms":1200}'
)
MEAS_SAFETY_VIOLATION = (  # synthetic frame BUT reportable=true -> must FAIL hard
    '{"device":"reader","event":"MEASURE_DONE",'
    '"acquisition":{"source":"synthetic","ok":true,"cameraAttempts":1},'
    '"qc":{"verdict":"PASS","blockReportableResult":false},'
    '"reportable":true,'
    '"interpretation":{"status":"normal","severity":"ok","label":"optimal","referenceRange":"4 - 6.5 %"},'
    '"resultRecordId":9,"uptime_ms":1300}'
)
MEAS_CAMERA_QC_FAIL = (   # real camera but QC failed for another reason -> non-reportable
    '{"device":"reader","event":"MEASURE_DONE",'
    '"acquisition":{"source":"camera","ok":true,"cameraAttempts":1},'
    '"qc":{"verdict":"FAIL","flags":2,"blockReportableResult":true},'
    '"reportable":false,'
    '"interpretation":{"status":"invalid","severity":"alert","label":"invalid","referenceRange":""},'
    '"resultRecordId":10,"uptime_ms":1400}'
)


# ---- SELFTEST JSON fixtures (structured phx_selftest form) ----
SELFTEST_STRUCT_WARN = (   # camera ok, nfc not fitted -> overall WARN
    '{"selftest":{"modules":{'
    '"camera":{"present":true,"probed":true,"ok":true,"warning":"","detail":"OV9281 id 0x92/0x81"},'
    '"nfc":{"present":false,"probed":true,"ok":true,"warning":"not_fitted","detail":"no real NFC frontend"},'
    '"nvs":{"present":true,"probed":true,"ok":true,"warning":"","detail":"readable"},'
    '"measurement":{"present":true,"probed":true,"ok":true,"warning":"","detail":"ok"}},'
    '"verdict":"WARN"},"profile":{"model":"Polaris One"}}'
)
SELFTEST_STRUCT_CAMFAIL = (   # wrong camera chip -> FAIL
    '{"selftest":{"modules":{'
    '"camera":{"present":true,"probed":true,"ok":false,"warning":"wrong_chip_id","detail":"unexpected id"},'
    '"measurement":{"present":true,"probed":true,"ok":true,"warning":"","detail":"ok"}},'
    '"verdict":"FAIL"},"profile":{"model":"Polaris One"}}'
)
SELFTEST_STRUCT_ALLPASS = (
    '{"selftest":{"modules":{'
    '"camera":{"present":true,"probed":true,"ok":true,"warning":"","detail":"OV9281 id 0x92/0x81"},'
    '"nvs":{"present":true,"probed":true,"ok":true,"warning":"","detail":"readable"}},'
    '"verdict":"PASS"},"profile":{"model":"Polaris One"}}'
)


def test_selftest_structured_warn():
    r = bu.validate_selftest(SELFTEST_STRUCT_WARN)
    check(r.status == bu.WARN, "structured selftest: nfc not_fitted -> WARN")
    check("nfc=WARN" in r.message, "structured selftest message lists nfc=WARN")


def test_selftest_structured_camera_fail():
    r = bu.validate_selftest(SELFTEST_STRUCT_CAMFAIL)
    check(r.status == bu.FAIL, "structured selftest: wrong_chip_id -> FAIL")


def test_selftest_strict_camera():
    # all-pass camera: strict ok
    r = bu.validate_selftest(SELFTEST_STRUCT_ALLPASS, strict_camera=True)
    check(r.status == bu.PASS, "strict-camera + clean camera -> PASS")
    # camera not fitted (warning present) under strict -> FAIL
    r = bu.validate_selftest(SELFTEST_STRUCT_WARN, strict_camera=True)
    # camera here is a clean PASS, so strict passes; force a not-fitted camera:
    not_fitted = SELFTEST_STRUCT_WARN.replace(
        '"camera":{"present":true,"probed":true,"ok":true,"warning":"","detail":"OV9281 id 0x92/0x81"}',
        '"camera":{"present":false,"probed":false,"ok":false,"warning":"not_fitted","detail":"OV9281 not detected"}')
    r = bu.validate_selftest(not_fitted, strict_camera=True)
    check(r.status == bu.FAIL, "strict-camera + camera not fitted -> FAIL")


def test_selftest_legacy_still_supported():
    r = bu.validate_selftest('{"camera":{"chip":"OV9281","probed":true}}')
    check(r.status == bu.PASS, "legacy selftest camera probed -> PASS")
    r = bu.validate_selftest('{"camera":{"probed":false}}')
    check(r.status == bu.WARN, "legacy selftest camera not probed -> WARN")
    r = bu.validate_selftest('{"camera":{"probed":false}}', strict_camera=True)
    check(r.status == bu.FAIL, "legacy + strict-camera + not probed -> FAIL")


def test_camera_reportable_passes():
    r = bu.validate_measure(MEAS_CAMERA_OK)
    check(r.status == bu.PASS, "camera reportable -> PASS")


def test_synthetic_default_fail_allow_warn():
    r = bu.validate_measure(MEAS_SYNTHETIC_OK)
    check(r.status == bu.FAIL, "synthetic default -> FAIL (not a real measurement)")
    r = bu.validate_measure(MEAS_SYNTHETIC_OK, allow_synthetic=True)
    check(r.status == bu.WARN, "synthetic + --allow-synthetic -> WARN")
    r = bu.validate_measure(MEAS_SYNTHETIC_OK, strict_camera=True)
    check(r.status == bu.FAIL, "synthetic + --strict-camera -> FAIL")


def test_none_source_fail():
    r = bu.validate_measure(MEAS_NONE_OK, allow_synthetic=True)
    # none is not a usable bring-up frame; correctly non-reportable + qc FAIL.
    check(r.status in (bu.WARN, bu.FAIL), "source none handled (not PASS)")
    check(r.status != bu.PASS, "source none never PASS")


def test_safety_violation_hard_fail():
    for flags in ({}, {"allow_synthetic": True}, {"strict_camera": True}):
        r = bu.validate_measure(MEAS_SAFETY_VIOLATION, **flags)
        check(r.status == bu.FAIL and "SAFETY" in r.message,
              f"synthetic+reportable=true -> hard FAIL ({flags})")


def test_camera_qc_fail_is_warn_not_safety():
    r = bu.validate_measure(MEAS_CAMERA_QC_FAIL)
    check(r.status == bu.WARN, "camera + non-reportable -> WARN (not a safety violation)")


def test_malformed_measure_fail():
    check(bu.validate_measure("not json {{{").status == bu.FAIL, "malformed -> FAIL")
    check(bu.validate_measure("{}").status == bu.FAIL, "empty obj missing acquisition -> FAIL")


def test_full_sequence_camera():
    responses = {
        "HELLO": '{"device":"reader","fw":"0.3.0"}',
        "STATUS": '{"device":"reader","uptime_ms":1000,"calibrated":true}',
        "SELFTEST": '{"camera":{"chip":"OV9281","probed":true},"nfc":{"probed":false}}',
        "PING_DISPLAY": PONG,
        "LED_TEST": LED_ACK,
        "BATTERY": '{"battery":{"charging":true}}',
        "NFC_READ": NFC_NO_TAG,
        "CAPTURE": '{"event":"CAPTURE_DONE","source":"camera"}',
        '{"reqId":"bringup-bc","method":"phx_barcode_decode","params":{"purpose":"cartridge"}}':
            BARCODE_NOT_AVAIL,
        '{"reqId":"bringup-th","method":"phx_thermal_status","params":{}}': THERMAL_SAFE_OFF,
        "MEASURE": MEAS_CAMERA_OK,
        '{"reqId":"bringup-1","method":"phx_results_list","params":{"page":0,"pageSize":10}}':
            '{"count":3,"items":[{"recordId":7},{"recordId":6},{"recordId":5}]}',
    }
    t = bu.ScriptedTransport(responses)
    results = bu.run_bringup(t)
    by = {r.name: r.status for r in results}
    check(by.get("MEASURE") == bu.PASS, "full run: MEASURE PASS on camera")
    check(by.get("results-list") == bu.PASS, "full run: results-list PASS")
    check(bu.overall_status(results) in (bu.PASS, bu.WARN), "full camera run overall ok")


def test_full_sequence_synthetic_blocks_overall():
    responses = {
        "HELLO": '{"device":"reader"}',
        "STATUS": '{"uptime_ms":1}',
        "SELFTEST": '{"camera":{"probed":false}}',
        "PING_DISPLAY": PONG,
        "LED_TEST": LED_ACK,
        "BATTERY": '{"battery":{}}',
        "NFC_READ": NFC_NO_TAG,
        "CAPTURE": '{"event":"CAPTURE_DONE"}',
        '{"reqId":"bringup-bc","method":"phx_barcode_decode","params":{"purpose":"cartridge"}}':
            BARCODE_NOT_AVAIL,
        '{"reqId":"bringup-th","method":"phx_thermal_status","params":{}}': THERMAL_SAFE_OFF,
        "MEASURE": MEAS_SYNTHETIC_OK,
        '{"reqId":"bringup-1","method":"phx_results_list","params":{"page":0,"pageSize":10}}':
            '{"count":0,"items":[]}',
    }
    t = bu.ScriptedTransport(responses)
    results = bu.run_bringup(t)            # default: synthetic -> FAIL
    check(bu.overall_status(results) == bu.FAIL, "synthetic run overall FAIL by default")
    results = bu.run_bringup(t, allow_synthetic=True)
    check(bu.overall_status(results) in (bu.WARN,), "synthetic run with --allow-synthetic -> WARN")


# ---- C-160 new-module fixtures ----
THERMAL_SAFE_OFF = ('{"enabled":false,"available":false,"state":"disabled","fault":"none",'
                    '"dutyPct":0,"ready":false,"heaterAllowed":false}')
THERMAL_FAULT = ('{"enabled":true,"available":true,"state":"fault","fault":"chamber_sensor",'
                 '"dutyPct":0,"ready":false,"heaterAllowed":false}')
THERMAL_UNSAFE = ('{"enabled":true,"available":false,"state":"disabled","fault":"none",'
                  '"dutyPct":50,"ready":false,"heaterAllowed":false}')
NFC_NO_TAG = '{"device":"reader","event":"NFC_READ","present":false,"metadata_codec":{"ready":true}}'
NFC_FAULT = '{"device":"reader","event":"NFC_READ","present":false,"ok":false,"error":"unreachable"}'
NFC_TAG = '{"device":"reader","event":"NFC_READ","present":true,"uid":"04A1B2C3"}'
BARCODE_NOT_AVAIL = '{"status":"not_available","accepted":false,"selected":null,"rejected":[],"patientData":false}'
BARCODE_OK = '{"status":"ok","accepted":true,"selected":{},"rejected":[],"patientData":false}'
PONG = '{"device":"reader","event":"DISPLAY_RX","detail":"pong"}'
NO_PONG = '{"device":"reader","event":"DISPLAY_RX","detail":"no_pong"}'
PONG_WARNING_ONLY = '{"device":"reader","event":"DISPLAY_RX","warning":"no_pong"}'
DIRECT_DISPLAY_PONG = '{"op":"pong","value":"display"}'
LED_ACK = '{"device":"reader","event":"LED_TEST","detail":"ok"}'
SELFTEST_DISPLAY_DOWN = (
    '{"selftest":{"modules":{'
    '"camera":{"present":true,"probed":true,"ok":true,"warning":"","detail":"OV9281"},'
    '"displayUart":{"present":true,"probed":true,"ok":false,"warning":"no_pong","detail":"no pong"}},'
    '"verdict":"WARN"},"profile":{"model":"Polaris One"}}'
)
SELFTEST_DISPLAY_OK = (
    '{"selftest":{"modules":{'
    '"camera":{"present":true,"probed":true,"ok":true,"warning":"","detail":"OV9281"},'
    '"displayUart":{"present":true,"probed":true,"ok":true,"warning":"","detail":"pong ok"}},'
    '"verdict":"PASS"},"profile":{"model":"Polaris One"}}'
)


def test_nfc_no_tag_is_warn_not_crash():
    check(bu.validate_nfc(NFC_NO_TAG).status == bu.WARN, "NFC empty slot -> WARN (not crash)")
    check(bu.validate_nfc(NFC_FAULT).status == bu.FAIL, "NFC unreachable frontend -> FAIL")
    check(bu.validate_nfc(NFC_TAG).status == bu.PASS, "NFC tag present -> PASS")
    check(bu.validate_nfc("garbage {{{").status == bu.FAIL, "NFC malformed -> FAIL (no crash)")


def test_thermal_safe_off():
    check(bu.validate_thermal(THERMAL_SAFE_OFF).status == bu.WARN,
          "heater unavailable + off -> WARN (safe-off)")
    check(bu.validate_thermal(THERMAL_FAULT).status == bu.FAIL, "thermal fault -> FAIL")
    r = bu.validate_thermal(THERMAL_UNSAFE)
    check(r.status == bu.FAIL and "SAFETY" in r.message,
          "unavailable but duty>0 -> SAFETY FAIL")


def test_barcode_decode_not_available():
    check(bu.validate_barcode_decode(BARCODE_NOT_AVAIL).status == bu.WARN,
          "barcode not_available -> WARN (bring-up ok)")
    check(bu.validate_barcode_decode(BARCODE_OK).status == bu.PASS, "barcode accepted -> PASS")


def test_strict_display():
    check(bu.validate_selftest(SELFTEST_DISPLAY_DOWN).status == bu.WARN,
          "display link down -> WARN (non-strict)")
    check(bu.validate_selftest(SELFTEST_DISPLAY_DOWN, strict_display=True).status == bu.FAIL,
          "display link down + strict-display -> FAIL")
    check(bu.validate_selftest(SELFTEST_DISPLAY_OK, strict_display=True).status == bu.PASS,
          "display link ok + strict-display -> PASS")
    check(bu.validate_display_uart(PONG).status == bu.PASS, "PING_DISPLAY pong -> PASS")
    check(bu.validate_display_uart(DIRECT_DISPLAY_PONG).status == bu.PASS,
          "PING_DISPLAY direct display op=pong -> PASS")
    check(bu.validate_display_uart(NO_PONG).status == bu.WARN,
          "PING_DISPLAY no_pong detail is not pong -> WARN")
    check(bu.validate_display_uart(PONG_WARNING_ONLY).status == bu.WARN,
          "PING_DISPLAY warning mentioning no_pong is not pong -> WARN")
    check(bu.validate_display_uart("").status == bu.WARN, "PING_DISPLAY no pong -> WARN")
    check(bu.validate_display_uart("", strict_display=True).status == bu.FAIL,
          "PING_DISPLAY no pong + strict-display -> FAIL")


def main():
    test_selftest_structured_warn()
    test_selftest_structured_camera_fail()
    test_selftest_strict_camera()
    test_selftest_legacy_still_supported()
    test_camera_reportable_passes()
    test_synthetic_default_fail_allow_warn()
    test_none_source_fail()
    test_safety_violation_hard_fail()
    test_camera_qc_fail_is_warn_not_safety()
    test_malformed_measure_fail()
    test_full_sequence_camera()
    test_full_sequence_synthetic_blocks_overall()
    test_nfc_no_tag_is_warn_not_crash()
    test_thermal_safe_off()
    test_barcode_decode_not_available()
    test_strict_display()
    if failures:
        print(f"{failures} hardware-bringup test(s) failed")
        return 1
    print("hardware-bringup tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
