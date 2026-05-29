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
}

PHX_ALIASES = {
    "phx_device_hello": "HELLO",
    "phx_device_help": "HELP",
    "phx_device_status": "STATUS",
    "phx_system_selftest": "SELFTEST",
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
}

COMMANDS = {**LOW_LEVEL_COMMANDS, **PHX_ALIASES}

COMMAND_METHODS = {
    "hello": "phx_device_hello",
    "status": "phx_device_status",
    "selftest": "phx_system_selftest",
    "battery": "phx_battery_read",
    "calibrate": "phx_calibration_run",
    "capture": "phx_image_capture",
    "measure": "phx_measurement_run",
    "nfc-read": "phx_cartridge_nfc_read",
    "led-test": "phx_led_indication",
    "phx_device_hello": "phx_device_hello",
    "phx_device_status": "phx_device_status",
    "phx_system_selftest": "phx_system_selftest",
    "phx_battery_read": "phx_battery_read",
    "phx_calibration_run": "phx_calibration_run",
    "phx_image_capture": "phx_image_capture",
    "phx_measurement_run": "phx_measurement_run",
    "phx_cartridge_nfc_read": "phx_cartridge_nfc_read",
    "phx_led_indication": "phx_led_indication",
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


def send_command(
    port: str,
    command: str,
    baud: int,
    wait: float,
    envelope: bool,
    method: str | None,
    params_json: str | None,
    req_id: str | None,
) -> int:
    serial = import_serial()
    if envelope or command == "envelope":
        wire_method = method or COMMAND_METHODS.get(command)
        if not wire_method:
            raise SystemExit(f"Command {command!r} does not have an envelope mapping yet")
        request_id = req_id or f"cli-{int(time.time() * 1000)}"
        wire_command = json.dumps(
            {"reqId": request_id, "method": wire_method, "params": parse_params(params_json)},
            separators=(",", ":"),
        )
    else:
        wire_command = COMMANDS[command]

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
    parser.add_argument("command", choices=["ports", "envelope", *COMMANDS.keys()])
    parser.add_argument("--port", help="Serial port, for example /dev/cu.usbserial-0001")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--wait", type=float, default=2.0)
    parser.add_argument("--envelope", action="store_true", help="Send a phx_* JSON envelope request")
    parser.add_argument("--method", help="Envelope method, for example phx_settings_read")
    parser.add_argument("--params-json", help="Envelope params object as JSON")
    parser.add_argument("--req-id", help="Envelope request id; generated if omitted")
    args = parser.parse_args(argv)

    if args.command == "ports":
        list_ports()
        return 0

    if not args.port:
        parser.error("--port is required unless command is 'ports'")

    return send_command(
        args.port,
        args.command,
        args.baud,
        args.wait,
        args.envelope,
        args.method,
        args.params_json,
        args.req_id,
    )


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
