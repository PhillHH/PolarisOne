#!/usr/bin/env python3
"""USB smoke test for a freshly flashed Polaris One reader board.

The script sends the same ASCII bring-up commands that an operator can send
with phoenix_host.py, but it also validates that the expected JSON events come
back. It is intentionally small and serial-only so it can run before the
display board, camera, NFC frontend, and cartridge hardware are fully final.
"""

from __future__ import annotations

import argparse
import json
import sys
import time
from dataclasses import dataclass
from typing import Any


@dataclass(frozen=True)
class ExpectedEvent:
    event: str
    detail: str | None = None


@dataclass(frozen=True)
class SmokeStep:
    name: str
    command: str
    expects: tuple[ExpectedEvent, ...]
    timeout_s: float = 2.0


BASIC_STEPS: tuple[SmokeStep, ...] = (
    SmokeStep("hello", "HELLO", (ExpectedEvent("BOOT"),)),
    SmokeStep("status", "STATUS", (ExpectedEvent("STATUS"),)),
    SmokeStep("selftest", "SELFTEST", (ExpectedEvent("SELFTEST"),), timeout_s=3.0),
    SmokeStep("display_ui_status", "DISPLAY_UI_STATUS", (ExpectedEvent("STATUS"),)),
    SmokeStep("display_ui_settings", "DISPLAY_UI_SETTINGS", (ExpectedEvent("DISPLAY_UI_SETTINGS"),)),
    SmokeStep(
        "display_ui_measure",
        "DISPLAY_UI_MEASURE",
        (ExpectedEvent("MEASURE_STARTED"), ExpectedEvent("MEASURE_DONE")),
        timeout_s=5.0,
    ),
    SmokeStep("ping_display_uart", "PING_DISPLAY", (ExpectedEvent("DISPLAY_TX", "ping"),)),
)

CALIBRATION_STEP = SmokeStep(
    "display_ui_calibrate",
    "DISPLAY_UI_CALIBRATE",
    (ExpectedEvent("CALIBRATE_STARTED"), ExpectedEvent("CALIBRATE_DONE")),
    timeout_s=6.0,
)


def import_serial() -> Any:
    try:
        import serial
        import serial.tools.list_ports
    except ImportError as exc:
        raise SystemExit("Install pyserial first: python3 -m pip install pyserial") from exc
    return serial


def list_ports() -> int:
    serial = import_serial()
    for port in serial.tools.list_ports.comports():
        print(f"{port.device}\t{port.description}")
    return 0


def parse_json_line(text: str) -> dict[str, Any] | None:
    try:
        value = json.loads(text)
    except json.JSONDecodeError:
        return None
    return value if isinstance(value, dict) else None


def event_seen(line: dict[str, Any], expected: ExpectedEvent) -> bool:
    if line.get("event") != expected.event:
        return False
    if expected.detail is not None and line.get("detail") != expected.detail:
        return False
    return True


def format_expected(events: tuple[ExpectedEvent, ...]) -> str:
    labels = []
    for event in events:
        if event.detail is None:
            labels.append(event.event)
        else:
            labels.append(f"{event.event}:{event.detail}")
    return ", ".join(labels)


def drain_serial(ser: Any, seconds: float) -> None:
    deadline = time.time() + seconds
    while time.time() < deadline:
        if not ser.readline():
            continue


def run_step(ser: Any, step: SmokeStep, verbose: bool) -> bool:
    pending = list(step.expects)
    raw_lines: list[str] = []
    parsed_lines: list[dict[str, Any]] = []

    ser.write((step.command + "\n").encode("ascii"))
    ser.flush()

    deadline = time.time() + step.timeout_s
    while time.time() < deadline and pending:
        raw = ser.readline()
        if not raw:
            continue
        text = raw.decode("utf-8", errors="replace").strip()
        if not text:
            continue
        raw_lines.append(text)
        parsed = parse_json_line(text)
        if parsed is None:
            continue
        parsed_lines.append(parsed)
        pending = [expected for expected in pending if not event_seen(parsed, expected)]

    if pending:
        print(f"[FAIL] {step.name}: sent {step.command}, missing {format_expected(tuple(pending))}")
        if raw_lines:
            print("       received:")
            for line in raw_lines[-8:]:
                print(f"       {line}")
        else:
            print("       no serial lines received")
        return False

    if verbose and parsed_lines:
        events = [str(line.get("event")) for line in parsed_lines if line.get("event")]
        print(f"[PASS] {step.name}: {format_expected(step.expects)} ({', '.join(events)})")
    else:
        print(f"[PASS] {step.name}: {format_expected(step.expects)}")
    return True


def build_steps(include_calibration: bool, skip_measure: bool) -> list[SmokeStep]:
    steps = []
    for step in BASIC_STEPS:
        if skip_measure and step.name == "display_ui_measure":
            continue
        steps.append(step)
    if include_calibration:
        steps.append(CALIBRATION_STEP)
    return steps


def dry_run(steps: list[SmokeStep]) -> int:
    print("USB smoke test plan:")
    for index, step in enumerate(steps, 1):
        print(f"{index:02d}. send {step.command:<22} expect {format_expected(step.expects)}")
    return 0


def run_smoke(args: argparse.Namespace) -> int:
    serial = import_serial()
    steps = build_steps(args.include_calibration, args.skip_measure)

    with serial.Serial(args.port, baudrate=args.baud, timeout=args.read_timeout) as ser:
        time.sleep(args.settle)
        ser.reset_input_buffer()
        drain_serial(ser, 0.1)

        failed = 0
        for step in steps:
            drain_serial(ser, args.drain)
            if not run_step(ser, step, args.verbose):
                failed += 1
                if args.stop_on_fail:
                    break

    if failed:
        print(f"Smoke test failed: {failed} step(s) failed.")
        return 1
    print("Smoke test passed.")
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="Reader serial port, for example /dev/cu.usbserial-0001")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--read-timeout", type=float, default=0.15)
    parser.add_argument("--settle", type=float, default=0.3, help="Delay after opening the port")
    parser.add_argument("--drain", type=float, default=0.05, help="Drain stale serial lines before each step")
    parser.add_argument("--include-calibration", action="store_true", help="Also run the NVS-writing calibration path")
    parser.add_argument("--skip-measure", action="store_true", help="Skip synthetic measurement")
    parser.add_argument("--stop-on-fail", action="store_true")
    parser.add_argument("--verbose", action="store_true")
    parser.add_argument("--dry-run", action="store_true", help="Print the plan without opening a serial port")
    parser.add_argument("--list-ports", action="store_true", help="List serial ports and exit")
    args = parser.parse_args(argv)

    if args.list_ports:
        return list_ports()

    steps = build_steps(args.include_calibration, args.skip_measure)
    if args.dry_run:
        return dry_run(steps)

    if not args.port:
        parser.error("--port is required unless --dry-run or --list-ports is used")

    return run_smoke(args)


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
