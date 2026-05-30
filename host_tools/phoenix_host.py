#!/usr/bin/env python3
"""Small serial bring-up client for the clean-room dual ESP32-S3 reader."""

import argparse
import json
import sys
import time


LOW_LEVEL_COMMANDS = {
    "hello": "HELLO",
    "help": "HELP",
    "status": "STATUS",
    "selftest": "SELFTEST",
    "health": "HEALTH",
    "battery": "BATTERY",
    "calibrate": "CALIBRATE",
    "capture": "CAPTURE",
    "measure": "MEASURE",
    "nfc-read": "NFC_READ",
    "led-test": "LED_TEST",
    "ping-display": "PING_DISPLAY",
    "display-idle": "DISPLAY_IDLE",
    "display-busy": "DISPLAY_BUSY",
    "display-ui-status": "DISPLAY_UI_STATUS",
    "display-ui-settings": "DISPLAY_UI_SETTINGS",
    "display-ui-calibrate": "DISPLAY_UI_CALIBRATE",
    "display-ui-measure": "DISPLAY_UI_MEASURE",
    "display-ui-results": "DISPLAY_UI_RESULTS",
    "display-ui-timer-status": "DISPLAY_UI_TIMER_STATUS",
    "display-ui-timer-start": "DISPLAY_UI_TIMER_START",
    "display-ui-timer-stop": "DISPLAY_UI_TIMER_STOP",
}

PHX_ALIASES = {
    "phx_device_hello": "HELLO",
    "phx_device_help": "HELP",
    "phx_device_status": "STATUS",
    "phx_system_selftest": "SELFTEST",
    "phx_system_health_read": "HEALTH",
    "phx_battery_read": "BATTERY",
    "phx_calibration_run": "CALIBRATE",
    "phx_image_capture": "CAPTURE",
    "phx_measurement_run": "MEASURE",
    "phx_cartridge_nfc_read": "NFC_READ",
    "phx_led_indication": "LED_TEST",
    "phx_led_test": "LED_TEST",
    "phx_display_ping": "PING_DISPLAY",
    "phx_display_idle": "DISPLAY_IDLE",
    "phx_display_busy": "DISPLAY_BUSY",
    "phx_display_ui_status": "DISPLAY_UI_STATUS",
    "phx_display_ui_settings": "DISPLAY_UI_SETTINGS",
    "phx_display_ui_calibrate": "DISPLAY_UI_CALIBRATE",
    "phx_display_ui_measure": "DISPLAY_UI_MEASURE",
    "phx_display_ui_results": "DISPLAY_UI_RESULTS",
    "phx_display_ui_timer_status": "DISPLAY_UI_TIMER_STATUS",
    "phx_display_ui_timer_start": "DISPLAY_UI_TIMER_START",
    "phx_display_ui_timer_stop": "DISPLAY_UI_TIMER_STOP",
}

COMMANDS = {**LOW_LEVEL_COMMANDS, **PHX_ALIASES}

ENVELOPE_COMMANDS = {
    "run-context-read": "phx_run_context_read",
    "run-context-set": "phx_run_context_set",
    "run-context-clear": "phx_run_context_clear",
    "timer-configure": "phx_incubation_timer_configure",
    "timer-start": "phx_incubation_timer_start",
    "timer-stop": "phx_incubation_timer_stop",
    "timer-status": "phx_incubation_timer_status",
    "system-health": "phx_system_health_read",
    "results-list": "phx_results_list",
    "results-get": "phx_results_get",
    "results-delete": "phx_results_delete",
    "results-clear": "phx_results_clear",
    "barcode-scan-parse": "phx_barcode_scan_parse",
    "barcode-decode": "phx_barcode_decode",
    "cartridge-preflight": "phx_cartridge_preflight",
    "metadata-cache-status": "phx_metadata_cache_status",
    "metadata-cache-lookup": "phx_metadata_cache_lookup",
    "metadata-cache-import": "phx_metadata_cache_import",
    "metadata-cache-clear": "phx_metadata_cache_clear",
    "thermal-status": "phx_thermal_status",
    "thermal-enable": "phx_thermal_enable",
    "thermal-disable": "phx_thermal_disable",
    "thermal-clear-fault": "phx_thermal_clear_fault",
    "phx_run_context_read": "phx_run_context_read",
    "phx_run_context_set": "phx_run_context_set",
    "phx_run_context_clear": "phx_run_context_clear",
    "phx_incubation_timer_configure": "phx_incubation_timer_configure",
    "phx_incubation_timer_start": "phx_incubation_timer_start",
    "phx_incubation_timer_stop": "phx_incubation_timer_stop",
    "phx_incubation_timer_status": "phx_incubation_timer_status",
    "phx_system_health_read": "phx_system_health_read",
    "phx_results_list": "phx_results_list",
    "phx_results_get": "phx_results_get",
    "phx_results_delete": "phx_results_delete",
    "phx_results_clear": "phx_results_clear",
    "phx_barcode_scan_parse": "phx_barcode_scan_parse",
    "phx_barcode_decode": "phx_barcode_decode",
    "phx_cartridge_preflight": "phx_cartridge_preflight",
    "phx_metadata_cache_status": "phx_metadata_cache_status",
    "phx_metadata_cache_lookup": "phx_metadata_cache_lookup",
    "phx_metadata_cache_import": "phx_metadata_cache_import",
    "phx_metadata_cache_clear": "phx_metadata_cache_clear",
    "phx_thermal_status": "phx_thermal_status",
    "phx_thermal_enable": "phx_thermal_enable",
    "phx_thermal_disable": "phx_thermal_disable",
    "phx_thermal_clear_fault": "phx_thermal_clear_fault",
}

COMMAND_METHODS = {
    "hello": "phx_device_hello",
    "status": "phx_device_status",
    "selftest": "phx_system_selftest",
    "health": "phx_system_health_read",
    "battery": "phx_battery_read",
    "calibrate": "phx_calibration_run",
    "capture": "phx_image_capture",
    "measure": "phx_measurement_run",
    "nfc-read": "phx_cartridge_nfc_read",
    "led-test": "phx_led_indication",
    "phx_device_hello": "phx_device_hello",
    "phx_device_status": "phx_device_status",
    "phx_system_selftest": "phx_system_selftest",
    "phx_system_health_read": "phx_system_health_read",
    "phx_battery_read": "phx_battery_read",
    "phx_calibration_run": "phx_calibration_run",
    "phx_image_capture": "phx_image_capture",
    "phx_measurement_run": "phx_measurement_run",
    "phx_cartridge_nfc_read": "phx_cartridge_nfc_read",
    "phx_led_indication": "phx_led_indication",
    **ENVELOPE_COMMANDS,
}


def import_serial():
    try:
        import serial
        import serial.tools.list_ports
    except ImportError as exc:
        raise SystemExit("Install pyserial first: python3 -m pip install pyserial") from exc
    return serial


def list_ports() -> None:
    serial = import_serial()
    for port in serial.tools.list_ports.comports():
        print(f"{port.device}\t{port.description}")


def parse_params(params_json: str | None) -> object:
    if not params_json:
        return {}
    try:
        return json.loads(params_json)
    except json.JSONDecodeError as exc:
        raise SystemExit(f"--params-json is not valid JSON: {exc}") from exc


def build_params(args: argparse.Namespace) -> object:
    params = parse_params(args.params_json)
    if not isinstance(params, dict):
        raise SystemExit("--params-json must decode to a JSON object")

    if args.command in {"run-context-set", "phx_run_context_set"}:
        if not args.patient_number and "patientNumber" not in params:
            raise SystemExit("--patient-number is required for run-context-set")
        if args.patient_number:
            params["patientNumber"] = args.patient_number
        if args.sex:
            params["sex"] = args.sex.upper()
        if args.age is not None:
            if args.age < 0 or args.age > 150:
                raise SystemExit("--age must be between 0 and 150")
            params["age"] = args.age

    if args.command in {"timer-configure", "phx_incubation_timer_configure"}:
        if args.incubation_seconds is not None:
            if args.incubation_seconds <= 0:
                raise SystemExit("--incubation-seconds must be positive")
            params["incubationSeconds"] = args.incubation_seconds
        if args.timer_enabled is not None:
            params["enabled"] = args.timer_enabled

    if args.command in {"timer-start", "phx_incubation_timer_start"}:
        if args.incubation_seconds is not None:
            if args.incubation_seconds <= 0:
                raise SystemExit("--incubation-seconds must be positive")
            params["incubationSeconds"] = args.incubation_seconds

    if args.command in {"results-list", "phx_results_list"}:
        if args.page is not None:
            if args.page < 0:
                raise SystemExit("--page must be >= 0")
            params["page"] = args.page
        if args.page_size is not None:
            if args.page_size <= 0:
                raise SystemExit("--page-size must be positive")
            params["pageSize"] = args.page_size

    if args.command in {"results-get", "phx_results_get", "results-delete", "phx_results_delete"}:
        if args.record_id is None and "recordId" not in params:
            raise SystemExit("--record-id is required for this results command")
        if args.record_id is not None:
            if args.record_id <= 0:
                raise SystemExit("--record-id must be positive")
            params["recordId"] = args.record_id

    if args.command in {"thermal-enable", "phx_thermal_enable"}:
        if args.target_c is not None:
            if args.target_c <= 0:
                raise SystemExit("--target-c must be positive")
            params["targetC"] = args.target_c

    return params


def send_command(
    port: str | None,
    command: str,
    baud: int,
    wait: float,
    envelope: bool,
    method: str | None,
    params: object,
    req_id: str | None,
    dry_run: bool,
) -> int:
    if envelope or command == "envelope" or command in ENVELOPE_COMMANDS:
        wire_method = method or COMMAND_METHODS.get(command)
        if not wire_method:
            raise SystemExit(f"Command {command!r} does not have an envelope mapping yet")
        request_id = req_id or f"cli-{int(time.time() * 1000)}"
        wire_command = json.dumps(
            {"reqId": request_id, "method": wire_method, "params": params},
            separators=(",", ":"),
        )
    else:
        wire_command = COMMANDS[command]

    if dry_run:
        print(wire_command)
        return 0

    serial = import_serial()
    with serial.Serial(port, baudrate=baud, timeout=0.25) as ser:
        time.sleep(0.15)
        ser.reset_input_buffer()
        ser.write((wire_command + "\n").encode("ascii"))
        ser.flush()

        deadline = time.time() + wait
        while time.time() < deadline:
            line = ser.readline()
            if not line:
                continue
            text = line.decode("utf-8", errors="replace").strip()
            if not text:
                continue
            try:
                print(json.dumps(json.loads(text), indent=2, sort_keys=True))
            except json.JSONDecodeError:
                print(text)
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["ports", "envelope", *COMMANDS.keys(), *ENVELOPE_COMMANDS.keys()])
    parser.add_argument("--port", help="Serial port, for example /dev/cu.usbserial-0001")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--wait", type=float, default=2.0)
    parser.add_argument("--envelope", action="store_true", help="Send a phx_* JSON envelope request")
    parser.add_argument("--method", help="Envelope method, for example phx_settings_read")
    parser.add_argument("--params-json", help="Envelope params object as JSON")
    parser.add_argument("--req-id", help="Envelope request id; generated if omitted")
    parser.add_argument("--dry-run", action="store_true", help="Print the wire command without opening serial")
    parser.add_argument("--patient-number", help="Pseudonymous run id for run-context-set")
    parser.add_argument("--sex", choices=["U", "M", "F", "O", "u", "m", "f", "o"], help="Run context sex code")
    parser.add_argument("--age", type=int, help="Run context age in years")
    parser.add_argument("--incubation-seconds", type=int, help="Timer duration for timer-configure/start")
    parser.add_argument("--record-id", type=int, help="Result-history record id for get/delete")
    parser.add_argument("--page", type=int, help="Result-history page for results-list")
    parser.add_argument("--page-size", type=int, help="Result-history page size for results-list")
    parser.add_argument("--target-c", type=float,
                        help="Optional heated-channel target temperature (C) for thermal-enable")
    timer_group = parser.add_mutually_exclusive_group()
    timer_group.add_argument("--timer-enabled", dest="timer_enabled", action="store_true",
                             help="Enable the incubation timer for timer-configure")
    timer_group.add_argument("--timer-disabled", dest="timer_enabled", action="store_false",
                             help="Disable the incubation timer for timer-configure")
    parser.set_defaults(timer_enabled=None)
    args = parser.parse_args(argv)

    if args.command == "ports":
        list_ports()
        return 0

    if not args.port and not args.dry_run:
        parser.error("--port is required unless command is 'ports'")

    params = build_params(args)
    return send_command(
        args.port,
        args.command,
        args.baud,
        args.wait,
        args.envelope,
        args.method,
        params,
        args.req_id,
        args.dry_run,
    )


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
