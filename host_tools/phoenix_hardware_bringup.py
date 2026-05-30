#!/usr/bin/env python3
"""Polaris One — reader hardware bring-up & safety validation tool.

Runs the first-power-on sequence against a reader over USB serial and
checks each step, with special emphasis on the Class-A safety rule:

    ONLY a real camera frame may produce a reportable result.

For every step it prints PASS / WARN / FAIL. The MEASURE step verifies the
acquisition source, the reportable/QC gating and the interpretation +
result-record fields. The validation logic is pure (no serial needed) so
it is unit-tested by tests/host/test_hardware_bringup.py with simulated
JSON; the serial transport is a thin, lazily-imported wrapper.

Usage:
    python3 host_tools/phoenix_hardware_bringup.py --port /dev/cu.usbmodemXXXX
    python3 host_tools/phoenix_hardware_bringup.py --port ... --strict-camera
    python3 host_tools/phoenix_hardware_bringup.py --port ... --allow-synthetic

No device data is stored; this is a host/gateway diagnostic tool.
"""

from __future__ import annotations

import argparse
import json
import sys
from typing import Any, Optional

PASS, WARN, FAIL, SKIP = "PASS", "WARN", "FAIL", "SKIP"
_SEVERITY = {PASS: 0, SKIP: 1, WARN: 2, FAIL: 3}


class StepResult:
    def __init__(self, name: str, status: str, message: str = "",
                 raw: Optional[dict] = None):
        self.name = name
        self.status = status
        self.message = message
        self.raw = raw

    def __repr__(self) -> str:
        return f"{self.status:4}  {self.name}  {self.message}".rstrip()


# ----------------------------------------------------------------------
# Pure per-step validators (unit-tested without a device)
# ----------------------------------------------------------------------
def _obj(line_or_obj: Any) -> Optional[dict]:
    if isinstance(line_or_obj, dict):
        return line_or_obj
    if not line_or_obj:
        return None
    try:
        v = json.loads(line_or_obj)
        return v if isinstance(v, dict) else None
    except (ValueError, TypeError):
        return None


def validate_simple(name: str, raw: Any, key_hint: Optional[str] = None) -> StepResult:
    """Generic 'did we get a parseable JSON reply' check."""
    o = _obj(raw)
    if o is None:
        return StepResult(name, FAIL, "no/!malformed JSON reply")
    if key_hint and key_hint not in o:
        return StepResult(name, WARN, f"reply missing '{key_hint}'", o)
    return StepResult(name, PASS, "", o)


# Per-module `warning` tokens emitted by phx_selftest. Tokens that mean
# "optional hardware simply not fitted / not yet probed" map to WARN; tokens
# that mean "a fitted block is broken" map to FAIL.
_SELFTEST_WARN_TOKENS = {
    "not_fitted", "dummy_backend", "not_pinged", "no_pong",
    "not_run", "not_probed", "probe_unsupported",
}
_SELFTEST_FAIL_TOKENS = {
    "wrong_chip_id", "unreachable", "ns_unreadable",
    "pipeline_fail", "codec_fail", "not_built", "null_input",
}


def _selftest_block_status(m: dict) -> str:
    """Classify one hardware block's {ok, warning} into PASS/WARN/FAIL."""
    ok = m.get("ok")
    warn = m.get("warning") or ""
    if ok is True and not warn:
        return PASS
    if warn in _SELFTEST_FAIL_TOKENS:
        return FAIL
    if warn in _SELFTEST_WARN_TOKENS:
        return WARN
    return WARN  # ok-with-unknown-warning, or not-ok-without-token -> conservative WARN


def validate_selftest(raw: Any, strict_camera: bool = False,
                      strict_display: bool = False) -> StepResult:
    o = _obj(raw)
    if o is None:
        return StepResult("SELFTEST", FAIL, "no/malformed JSON reply")

    # New structured form: {"selftest":{"modules":{...},"verdict":"..."}} — the
    # SELFTEST fields may also sit at the top level.
    st = o.get("selftest") if isinstance(o.get("selftest"), dict) else o
    modules = st.get("modules") if isinstance(st.get("modules"), dict) else None

    if modules:
        worst = PASS
        parts = []
        for name, m in modules.items():
            if not isinstance(m, dict):
                continue
            bs = _selftest_block_status(m)
            w = m.get("warning") or ""
            parts.append(f"{name}={bs}" + (f"({w})" if w else ""))
            if _SEVERITY[bs] > _SEVERITY[worst]:
                worst = bs
        # --strict-camera: the camera block must be a clean PASS (real OV9281).
        cam = modules.get("camera")
        cam_pass = (isinstance(cam, dict) and cam.get("ok") is True
                    and not (cam.get("warning") or ""))
        if strict_camera and not cam_pass:
            return StepResult("SELFTEST", FAIL,
                              "strict-camera: camera not PASS; " + " ".join(parts), o)
        # --strict-display: the Reader<->Display UART block must be a clean PASS.
        du = modules.get("displayUart")
        du_pass = (isinstance(du, dict) and du.get("ok") is True
                   and not (du.get("warning") or ""))
        if strict_display and not du_pass:
            return StepResult("SELFTEST", FAIL,
                              "strict-display: displayUart not PASS; " + " ".join(parts), o)
        fv = str(st.get("verdict", "")).upper()
        msg = " ".join(parts) + (f"  [fw verdict {fv}]" if fv in _SEVERITY else "")
        return StepResult("SELFTEST", worst, msg, o)

    # ---- legacy fallback (pre-structured firmware) ----
    cam = o.get("camera", {}) if isinstance(o.get("camera"), dict) else {}
    if cam.get("probed") is True:
        if strict_camera and cam.get("ok") is False:
            return StepResult("SELFTEST", FAIL, "strict-camera: camera probe not ok", o)
        return StepResult("SELFTEST", PASS, f"camera {cam.get('chip','?')} probed", o)
    if strict_camera:
        return StepResult("SELFTEST", FAIL, "strict-camera: camera not probed", o)
    # camera not probed is expected until the OV9281 is fitted -> WARN
    return StepResult("SELFTEST", WARN, "camera not probed (sensor not fitted?)", o)


def validate_measure(raw: Any, strict_camera: bool = False,
                     allow_synthetic: bool = False) -> StepResult:
    """The core safety check: only a real camera frame may be reportable."""
    o = _obj(raw)
    if o is None:
        return StepResult("MEASURE", FAIL, "no/malformed MEASURE JSON")

    acq = o.get("acquisition")
    if not isinstance(acq, dict) or "source" not in acq:
        return StepResult("MEASURE", FAIL, "missing acquisition.source", o)
    source = acq.get("source")
    if source not in ("camera", "synthetic", "none"):
        return StepResult("MEASURE", FAIL, f"invalid acquisition.source '{source}'", o)

    qc = o.get("qc") if isinstance(o.get("qc"), dict) else {}
    qc_verdict = str(qc.get("verdict", "")).upper()
    reportable = o.get("reportable")
    interp = o.get("interpretation")
    rec_id = o.get("resultRecordId")

    # structural completeness
    missing = []
    if not isinstance(interp, dict) or "status" not in interp:
        missing.append("interpretation")
    if rec_id is None:
        missing.append("resultRecordId")
    if reportable is None:
        missing.append("reportable")
    if missing:
        return StepResult("MEASURE", FAIL, "missing fields: " + ",".join(missing), o)

    # ---- the Class-A safety rule ----
    if source != "camera":
        # A non-camera frame must NEVER be reportable and QC must FAIL.
        if reportable is True:
            return StepResult("MEASURE", FAIL,
                              f"SAFETY VIOLATION: source={source} but reportable=true", o)
        if qc_verdict != "FAIL":
            return StepResult("MEASURE", FAIL,
                              f"SAFETY VIOLATION: source={source} but qc.verdict={qc_verdict} (expected FAIL)", o)
        # device behaved correctly (non-reportable, QC FAIL):
        if strict_camera:
            return StepResult("MEASURE", FAIL,
                              f"no real camera frame (source={source}, --strict-camera)", o)
        if allow_synthetic:
            return StepResult("MEASURE", WARN,
                              f"bring-up: source={source}, correctly non-reportable", o)
        return StepResult("MEASURE", FAIL,
                          f"source={source}: not a real measurement (use --allow-synthetic for bring-up)", o)

    # source == camera
    if reportable is not True:
        # a real frame that the device chose not to report (e.g. QC WARN/FAIL
        # for another reason) — not a safety issue, but flag it.
        return StepResult("MEASURE", WARN,
                          f"camera frame but reportable=false (qc={qc_verdict})", o)
    status = WARN if qc_verdict == "WARN" else PASS
    return StepResult("MEASURE", status,
                      f"camera frame reportable, qc={qc_verdict}, "
                      f"interpretation={interp.get('status')}", o)


def validate_results_list(raw: Any) -> StepResult:
    o = _obj(raw)
    if o is None:
        return StepResult("results-list", FAIL, "no/malformed JSON reply")
    # accept either {count, items:[...]} or {results:[...]}
    items = o.get("items", o.get("results"))
    count = o.get("count")
    if items is None and count is None:
        return StepResult("results-list", WARN, "reply has no items/count", o)
    n = len(items) if isinstance(items, list) else (count or 0)
    return StepResult("results-list", PASS, f"{n} record(s)", o)


def validate_display_uart(raw: Any, strict_display: bool = False) -> StepResult:
    """PING_DISPLAY: a `pong` proves the Reader<->Display UART link. No pong is a
    WARN by default and a FAIL under --strict-display (display not flashed/wired)."""
    o = _obj(raw)
    if o is not None:
        detail = str(o.get("detail", "")).strip().lower()
        event = str(o.get("event", "")).strip()
        op = str(o.get("op", "")).strip().lower()
        if (detail == "pong" and (not event or event == "DISPLAY_RX")) or op == "pong":
            return StepResult("PING_DISPLAY", PASS, "display pong received", o)
    elif isinstance(raw, str) and raw.strip().lower() == "pong":
        return StepResult("PING_DISPLAY", PASS, "display pong received", o)
    if strict_display:
        return StepResult("PING_DISPLAY", FAIL,
                          "strict-display: no pong (display board not flashed/connected?)", o)
    return StepResult("PING_DISPLAY", WARN,
                      "no display pong (flash + wire the display board, then re-run)", o)


def validate_nfc(raw: Any) -> StepResult:
    """NFC_READ: an empty slot is WARN (normal), a broken/unreachable frontend is
    FAIL. Never crashes on a missing tag."""
    o = _obj(raw)
    if o is None:
        return StepResult("NFC_READ", FAIL, "no/malformed NFC JSON reply")
    err = str(o.get("error", "") or o.get("nfcError", "")).lower()
    if o.get("ok") is False or "unreachable" in err or "fault" in err or "io_error" in err:
        return StepResult("NFC_READ", FAIL, f"NFC frontend fault: {err or 'not ok'}", o)
    if o.get("present") is True or o.get("uid") or o.get("tag"):
        return StepResult("NFC_READ", PASS, "tag present + metadata decoded", o)
    # no tag in the slot — expected at bring-up without a cartridge inserted
    return StepResult("NFC_READ", WARN, "no tag in slot (insert a cartridge to read metadata)", o)


def validate_thermal(raw: Any) -> StepResult:
    """THERMAL_STATUS: the heater is safe-off by default. A board with no heater
    backend/feature reports available=false and must be OFF (WARN, not a fault).
    An ENABLED heater with a fault/invalid sensor is a FAIL (fail-closed)."""
    o = _obj(raw)
    if o is None:
        return StepResult("THERMAL_STATUS", FAIL, "no/malformed thermal JSON reply")
    available = o.get("available")
    enabled = o.get("enabled")
    state = str(o.get("state", "")).lower()
    fault = str(o.get("fault", "")).lower()
    duty = o.get("dutyPct")
    duty_on = isinstance(duty, (int, float)) and duty > 0
    if available is False:
        # no heater backend/feature: must be provably OFF
        if enabled is True or duty_on:
            return StepResult("THERMAL_STATUS", FAIL,
                              "SAFETY: heater unavailable but enabled/duty>0", o)
        return StepResult("THERMAL_STATUS", WARN,
                          "heater not fitted / no backend — safe-off (NOT_SUPPORTED on enable)", o)
    if state == "fault" or (fault and fault not in ("none", "")):
        return StepResult("THERMAL_STATUS", FAIL, f"thermal FAULT: {fault or state} (duty must be 0)", o)
    if enabled is True:
        return StepResult("THERMAL_STATUS", PASS, f"heater available + enabled, state={state}", o)
    return StepResult("THERMAL_STATUS", WARN, f"heater available, disabled (safe-off), state={state}", o)


def validate_barcode_decode(raw: Any) -> StepResult:
    """BARCODE_DECODE dry-run: without a pixel-decoder backend the result is
    `not_available` — expected at bring-up (WARN), never a crash."""
    o = _obj(raw)
    if o is None:
        return StepResult("BARCODE_DECODE", FAIL, "no/malformed barcode-decode JSON reply")
    status = str(o.get("status", "")).lower()
    if status == "not_available":
        return StepResult("BARCODE_DECODE", WARN,
                          "no decoder backend (bring-up ok; needs host candidate or real decoder)", o)
    if o.get("accepted") is True or status == "ok":
        return StepResult("BARCODE_DECODE", PASS, "candidate accepted", o)
    if status in ("none_accepted", "no_candidates"):
        return StepResult("BARCODE_DECODE", WARN, f"no accepted candidate ({status})", o)
    return StepResult("BARCODE_DECODE", WARN, f"barcode-decode status={status or '?'}", o)


# ----------------------------------------------------------------------
# Transports
# ----------------------------------------------------------------------
class ScriptedTransport:
    """Test transport: maps a sent command to a canned response line."""
    def __init__(self, responses: dict[str, str]):
        self.responses = responses
        self.sent: list[str] = []

    def send_line(self, line: str) -> None:
        self.sent.append(line)

    def read_response(self, until: Optional[str] = None,
                      timeout: float = 1.0) -> str:
        last = self.sent[-1] if self.sent else ""
        return self.responses.get(last, "")


class SerialTransport:  # pragma: no cover - needs hardware
    def __init__(self, port: str, baud: int = 115200, read_timeout: float = 2.0):
        import serial  # lazy: only needed for a real run
        self.ser = serial.Serial(port, baud, timeout=read_timeout)

    def send_line(self, line: str) -> None:
        self.ser.write((line + "\n").encode())
        self.ser.flush()

    def read_response(self, until: Optional[str] = None,
                      timeout: float = 3.0) -> str:
        import time
        deadline = time.time() + timeout
        candidate = ""
        while time.time() < deadline:
            raw = self.ser.readline()
            if not raw:
                continue
            line = raw.decode(errors="replace").strip()
            if not line:
                continue
            if until is None:
                if line.startswith("{"):
                    return line
            elif until in line:
                return line
            candidate = line
        return candidate


# ----------------------------------------------------------------------
# Sequence
# ----------------------------------------------------------------------
# (step name, command line to send, "until" marker for the reply, validator)
def _steps(strict_camera: bool, allow_synthetic: bool, strict_display: bool):
    return [
        ("HELLO",        "HELLO",     "device",
         lambda r: validate_simple("HELLO", r, "device")),
        ("STATUS",       "STATUS",    "uptime",
         lambda r: validate_simple("STATUS", r)),
        ("SELFTEST",     "SELFTEST",  "verdict",
         lambda r: validate_selftest(r, strict_camera, strict_display)),
        ("PING_DISPLAY", "PING_DISPLAY", "pong",
         lambda r: validate_display_uart(r, strict_display)),
        ("LED_TEST",     "LED_TEST",  "LED_TEST",
         lambda r: validate_simple("LED_TEST", r)),
        ("BATTERY",      "BATTERY",   "battery",
         lambda r: validate_simple("BATTERY", r)),
        ("NFC_READ",     "NFC_READ",  "NFC", validate_nfc),
        ("CAPTURE",      "CAPTURE",   "CAPTURE",
         lambda r: validate_simple("CAPTURE", r)),
        ("BARCODE_DECODE",
         '{"reqId":"bringup-bc","method":"phx_barcode_decode","params":{"purpose":"cartridge"}}',
         "patientData", validate_barcode_decode),
        ("THERMAL_STATUS",
         '{"reqId":"bringup-th","method":"phx_thermal_status","params":{}}',
         "heaterAllowed", validate_thermal),
        ("MEASURE",      "MEASURE",   "resultRecordId",
         lambda r: validate_measure(r, strict_camera, allow_synthetic)),
        ("results-list",
         '{"reqId":"bringup-1","method":"phx_results_list","params":{"page":0,"pageSize":10}}',
         "result", validate_results_list),
    ]


def run_bringup(transport, strict_camera: bool = False,
                allow_synthetic: bool = False,
                strict_display: bool = False) -> list[StepResult]:
    results = []
    for name, cmd, until, validator in _steps(strict_camera, allow_synthetic, strict_display):
        transport.send_line(cmd)
        try:
            reply = transport.read_response(until=until)
        except Exception as e:  # transport error -> step FAIL
            results.append(StepResult(name, FAIL, f"transport error: {e}"))
            continue
        results.append(validator(reply))
    return results


def overall_status(results: list[StepResult]) -> str:
    worst = PASS
    for r in results:
        if _SEVERITY[r.status] > _SEVERITY[worst]:
            worst = r.status
    return worst


def main(argv: Optional[list[str]] = None) -> int:
    ap = argparse.ArgumentParser(description="Polaris One reader hardware bring-up validation")
    ap.add_argument("--port", help="serial port, e.g. /dev/cu.usbmodemXXXX")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--strict-camera", action="store_true",
                    help="FAIL the MEASURE step if the frame is not from the real camera")
    ap.add_argument("--strict-display", action="store_true",
                    help="FAIL if the Reader<->Display UART link is not up (no pong / SELFTEST displayUart not PASS)")
    ap.add_argument("--allow-synthetic", action="store_true",
                    help="treat a (correctly non-reportable) synthetic frame as bring-up WARN, not FAIL")
    args = ap.parse_args(argv)

    if not args.port:
        ap.error("--port is required for a live run")
    transport = SerialTransport(args.port, args.baud)
    results = run_bringup(transport, args.strict_camera, args.allow_synthetic,
                          args.strict_display)

    print("Polaris One reader bring-up:")
    for r in results:
        print("  " + repr(r))
    ov = overall_status(results)
    print(f"\nOverall: {ov}")
    return 0 if ov in (PASS, WARN) else 1


if __name__ == "__main__":  # pragma: no cover
    sys.exit(main())
