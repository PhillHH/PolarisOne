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
        "BATTERY": '{"battery":{"charging":true}}',
        "NFC_READ": '{"NFC":"no tag"}',
        "CAPTURE": '{"event":"CAPTURE_DONE","source":"camera"}',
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
        "BATTERY": '{"battery":{}}',
        "NFC_READ": '{"NFC":"x"}',
        "CAPTURE": '{"event":"CAPTURE_DONE"}',
        "MEASURE": MEAS_SYNTHETIC_OK,
        '{"reqId":"bringup-1","method":"phx_results_list","params":{"page":0,"pageSize":10}}':
            '{"count":0,"items":[]}',
    }
    t = bu.ScriptedTransport(responses)
    results = bu.run_bringup(t)            # default: synthetic -> FAIL
    check(bu.overall_status(results) == bu.FAIL, "synthetic run overall FAIL by default")
    results = bu.run_bringup(t, allow_synthetic=True)
    check(bu.overall_status(results) in (bu.WARN,), "synthetic run with --allow-synthetic -> WARN")


def main():
    test_camera_reportable_passes()
    test_synthetic_default_fail_allow_warn()
    test_none_source_fail()
    test_safety_violation_hard_fail()
    test_camera_qc_fail_is_warn_not_safety()
    test_malformed_measure_fail()
    test_full_sequence_camera()
    test_full_sequence_synthetic_blocks_overall()
    if failures:
        print(f"{failures} hardware-bringup test(s) failed")
        return 1
    print("hardware-bringup tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
