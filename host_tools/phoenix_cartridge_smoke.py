#!/usr/bin/env python3
"""Cartridge metadata smoke test for Polaris One reader bring-up.

Generates clean-room V4 cartridge metadata, stores it through the host JSON
envelope, then reads it back through the cartridge/NFC read path and validates
the decoded summary. The generated payloads are synthetic bring-up fixtures;
they are not clinical assay definitions.
"""

from __future__ import annotations

import argparse
import base64
import json
import struct
import sys
import time
from dataclasses import dataclass
from typing import Any


PHX_CART_BINARY_VERSION = 4

FAMILY = {
    "cassette": 0,
    "dipstick": 1,
    "dry_chemistry": 2,
    "microfluidic": 3,
}

DETECTION = {
    "colorimetric": 0,
    "fluorescence": 1,
    "time_resolved_fluorescence": 2,
}


@dataclass(frozen=True)
class Marker:
    left: int
    deviation: int
    size: int


@dataclass(frozen=True)
class Range:
    high_boundary: float
    result_code: int
    hide_concentration: bool = False
    is_normal: bool = False


@dataclass(frozen=True)
class Assay:
    code: str
    coefficients: tuple[float, float, float, float, float]
    test_markers: tuple[Marker, ...]
    ranges: tuple[Range, ...]
    exposure: int = 0
    expiration: int = 0
    algorithm: int = 0
    low_boundary: float = 0.0
    measure_unit: int = 1


@dataclass(frozen=True)
class Strip:
    controls: tuple[Marker, ...]
    assays: tuple[Assay, ...]
    roi_x_mm100: int = 0
    roi_y_mm100: int = 0
    roi_w_mm100: int = 6000
    roi_h_mm100: int = 800
    threshold: int = 100


@dataclass(frozen=True)
class CartridgeProfile:
    metadata_id: int
    name: str
    manufacturer_ref: int
    lot: str
    ref_number: str
    expiration_year: int
    expiration_month: int
    family: str
    detection: str
    strips: tuple[Strip, ...]


PROFILES: dict[str, CartridgeProfile] = {
    "lft-color": CartridgeProfile(
        metadata_id=43001,
        name="PHX-LFT-CRP",
        manufacturer_ref=1,
        lot="LOT26A",
        ref_number="CRP001",
        expiration_year=27,
        expiration_month=12,
        family="cassette",
        detection="colorimetric",
        strips=(
            Strip(
                controls=(Marker(190, 16, 24),),
                assays=(
                    Assay(
                        code="CRP",
                        coefficients=(1.0, 0.0, 0.0, 0.0, 0.0),
                        test_markers=(Marker(80, 16, 24),),
                        ranges=(
                            Range(5.0, 1, is_normal=True),
                            Range(20.0, 2),
                            Range(200.0, 3, hide_concentration=True),
                        ),
                    ),
                ),
            ),
        ),
    ),
    "dry-chem": CartridgeProfile(
        metadata_id=43002,
        name="PHX-DRY-GLU",
        manufacturer_ref=1,
        lot="DRY26A",
        ref_number="GLU001",
        expiration_year=27,
        expiration_month=9,
        family="dry_chemistry",
        detection="colorimetric",
        strips=(
            Strip(
                controls=(Marker(170, 14, 22),),
                assays=(
                    Assay(
                        code="GLU",
                        coefficients=(0.7, 1.1, 0.2, 0.0, 0.0),
                        test_markers=(Marker(95, 14, 22),),
                        ranges=(
                            Range(70.0, 1),
                            Range(110.0, 2, is_normal=True),
                            Range(400.0, 3),
                        ),
                        measure_unit=2,
                    ),
                ),
                roi_w_mm100=5200,
                roi_h_mm100=900,
                threshold=120,
            ),
        ),
    ),
    "microfluidic-trf": CartridgeProfile(
        metadata_id=43003,
        name="PHX-MICRO-TRF",
        manufacturer_ref=1,
        lot="MFL26A",
        ref_number="TRF001",
        expiration_year=27,
        expiration_month=10,
        family="microfluidic",
        detection="time_resolved_fluorescence",
        strips=(
            Strip(
                controls=(Marker(210, 18, 20),),
                assays=(
                    Assay(
                        code="IL6",
                        coefficients=(0.9, 0.1, 0.0, 0.0, 0.0),
                        test_markers=(Marker(70, 18, 20),),
                        ranges=(Range(10.0, 1, is_normal=True), Range(500.0, 2)),
                        exposure=2,
                    ),
                    Assay(
                        code="PCT",
                        coefficients=(1.2, 0.2, 0.0, 0.0, 0.0),
                        test_markers=(Marker(120, 18, 20),),
                        ranges=(Range(0.5, 1, is_normal=True), Range(100.0, 2)),
                        exposure=2,
                    ),
                ),
                roi_w_mm100=6800,
                roi_h_mm100=1000,
                threshold=90,
            ),
        ),
    ),
}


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


def crc16_xmodem(data: bytes) -> int:
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def fixed_ascii(value: str, length: int) -> bytes:
    raw = value.encode("ascii", errors="replace")[:length]
    return raw + (b"\x00" * (length - len(raw)))


def pack_marker(marker: Marker) -> bytes:
    return struct.pack("<BBB", marker.left, marker.deviation, marker.size)


def pack_range(range_: Range) -> bytes:
    result = range_.result_code & 0x3F
    if range_.hide_concentration:
        result |= 0x40
    if range_.is_normal:
        result |= 0x80
    return struct.pack("<fB", range_.high_boundary, result)


def encode_profile(profile: CartridgeProfile) -> bytes:
    if not profile.strips:
        raise ValueError("profile must contain at least one strip")
    if len(profile.strips) > 4:
        raise ValueError("profile has too many strips")

    body = bytearray()
    body += struct.pack("<I", profile.metadata_id)
    body += fixed_ascii(profile.name, 20)
    body += struct.pack("<B", profile.manufacturer_ref)
    body += fixed_ascii(profile.lot, 10)
    body += fixed_ascii(profile.ref_number, 10)
    body += struct.pack("<BB", profile.expiration_year, profile.expiration_month)
    detection = ((FAMILY[profile.family] & 0x03) << 3) | (DETECTION[profile.detection] & 0x07)
    body += struct.pack("<BB", detection, len(profile.strips))

    for strip in profile.strips:
        if len(strip.controls) > 8 or len(strip.assays) > 8:
            raise ValueError("strip exceeds count limits")
        body += struct.pack(
            "<BhhhhH",
            len(strip.controls),
            strip.roi_x_mm100,
            strip.roi_y_mm100,
            strip.roi_w_mm100,
            strip.roi_h_mm100,
            strip.threshold,
        )
        for marker in strip.controls:
            body += pack_marker(marker)
        body += struct.pack("<B", len(strip.assays))

        for assay in strip.assays:
            if len(assay.test_markers) > 8 or len(assay.ranges) > 8:
                raise ValueError("assay exceeds count limits")
            body += fixed_ascii(assay.code, 10)
            body += struct.pack("<BBB", assay.exposure, assay.expiration, assay.algorithm)
            for coefficient in assay.coefficients:
                body += struct.pack("<f", coefficient)
            body += struct.pack("<B", len(assay.test_markers))
            for marker in assay.test_markers:
                body += pack_marker(marker)
            body += struct.pack("<fBB", assay.low_boundary, assay.measure_unit, len(assay.ranges))
            for range_ in assay.ranges:
                body += pack_range(range_)

    payload_len = len(body) + 2
    without_crc = struct.pack("<BH", PHX_CART_BINARY_VERSION, payload_len) + bytes(body)
    crc = crc16_xmodem(without_crc)
    return without_crc + struct.pack("<H", crc)


def profile_summary(profile: CartridgeProfile, payload: bytes) -> dict[str, Any]:
    assay_count = sum(len(strip.assays) for strip in profile.strips)
    control_count = sum(len(strip.controls) for strip in profile.strips)
    test_count = sum(len(assay.test_markers) for strip in profile.strips for assay in strip.assays)
    return {
        "metadataId": profile.metadata_id,
        "name": profile.name,
        "family": profile.family,
        "detection": profile.detection,
        "stripCount": len(profile.strips),
        "assayCount": assay_count,
        "controlMarkerCount": control_count,
        "testMarkerCount": test_count,
        "bytes": len(payload),
        "crc16Xmodem": f"0x{crc16_xmodem(payload[:-2]):04X}",
    }


def make_request(req_id: str, method: str, params: dict[str, Any] | None = None) -> str:
    return json.dumps(
        {"reqId": req_id, "method": method, "params": params or {}},
        separators=(",", ":"),
    )


def parse_line(raw: bytes) -> dict[str, Any] | None:
    text = raw.decode("utf-8", errors="replace").strip()
    if not text:
        return None
    try:
        value = json.loads(text)
    except json.JSONDecodeError:
        return None
    return value if isinstance(value, dict) else None


def request_response(ser: Any, req_id: str, method: str,
                     params: dict[str, Any] | None, timeout: float) -> dict[str, Any]:
    wire = make_request(req_id, method, params)
    ser.write((wire + "\n").encode("ascii"))
    ser.flush()

    deadline = time.time() + timeout
    last_lines: list[str] = []
    while time.time() < deadline:
        raw = ser.readline()
        if not raw:
            continue
        text = raw.decode("utf-8", errors="replace").strip()
        if text:
            last_lines.append(text)
        parsed = parse_line(raw)
        if parsed is not None and parsed.get("reqId") == req_id:
            return parsed
    raise TimeoutError(f"timed out waiting for {method}; last lines: {last_lines[-5:]}")


def require_ok(response: dict[str, Any], label: str) -> dict[str, Any]:
    if response.get("ok") is not True:
        raise RuntimeError(f"{label} failed: {json.dumps(response, sort_keys=True)}")
    result = response.get("result")
    if not isinstance(result, dict):
        raise RuntimeError(f"{label} returned no result object")
    return result


def validate_store(result: dict[str, Any], summary: dict[str, Any]) -> None:
    if result.get("stored") is not True or result.get("decodeStatus") != "OK":
        raise RuntimeError(f"store result invalid: {json.dumps(result, sort_keys=True)}")
    if result.get("bytesStored") != summary["bytes"]:
        raise RuntimeError(f"bytesStored mismatch: {result.get('bytesStored')} != {summary['bytes']}")
    metadata = result.get("metadata")
    if not isinstance(metadata, dict) or metadata.get("name") != summary["name"]:
        raise RuntimeError(f"stored metadata summary mismatch: {metadata}")


def validate_read(result: dict[str, Any], summary: dict[str, Any]) -> None:
    if result.get("metadataPresent") is not True or result.get("decodeStatus") != "OK":
        raise RuntimeError(f"read result invalid: {json.dumps(result, sort_keys=True)}")
    if result.get("decodedBytes") != summary["bytes"]:
        raise RuntimeError(f"decodedBytes mismatch: {result.get('decodedBytes')} != {summary['bytes']}")
    metadata = result.get("metadata")
    if not isinstance(metadata, dict):
        raise RuntimeError("read metadata summary missing")
    expected = {
        "metadataId": summary["metadataId"],
        "name": summary["name"],
        "stripCount": summary["stripCount"],
        "assayCount": summary["assayCount"],
    }
    for key, expected_value in expected.items():
        if metadata.get(key) != expected_value:
            raise RuntimeError(f"read metadata {key} mismatch: {metadata.get(key)} != {expected_value}")


def dry_run(profile_name: str, payload: bytes, summary: dict[str, Any]) -> int:
    b64 = base64.b64encode(payload).decode("ascii")
    store = make_request(
        "cart-store-1",
        "phx_cartridge_store_binary",
        {"binaryMetadataBase64": b64},
    )
    read = make_request("cart-read-1", "phx_cartridge_nfc_read", {})
    print(json.dumps({"profile": profile_name, "summary": summary}, indent=2, sort_keys=True))
    print("store_request:")
    print(store)
    print("read_request:")
    print(read)
    return 0


def run_smoke(args: argparse.Namespace, profile_name: str,
              payload: bytes, summary: dict[str, Any]) -> int:
    serial = import_serial()
    b64 = base64.b64encode(payload).decode("ascii")

    with serial.Serial(args.port, baudrate=args.baud, timeout=args.read_timeout) as ser:
        time.sleep(args.settle)
        ser.reset_input_buffer()

        if not args.skip_clear:
            clear = request_response(
                ser,
                "cart-clear-1",
                "phx_cartridge_clear_storage",
                {},
                args.timeout,
            )
            clear_result = require_ok(clear, "clear")
            print(f"[PASS] clear: {clear_result}")

        store = request_response(
            ser,
            "cart-store-1",
            "phx_cartridge_store_binary",
            {"binaryMetadataBase64": b64},
            args.timeout,
        )
        store_result = require_ok(store, "store")
        validate_store(store_result, summary)
        print(f"[PASS] store {profile_name}: {summary['bytes']} bytes {summary['crc16Xmodem']}")

        read = request_response(
            ser,
            "cart-read-1",
            "phx_cartridge_nfc_read",
            {},
            args.timeout,
        )
        read_result = require_ok(read, "read")
        validate_read(read_result, summary)
        print(f"[PASS] readback {profile_name}: metadata decoded and matched")

    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", choices=sorted(PROFILES), default="lft-color")
    parser.add_argument("--port", help="Reader serial port, for example /dev/cu.usbserial-0001")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--timeout", type=float, default=3.0)
    parser.add_argument("--read-timeout", type=float, default=0.2)
    parser.add_argument("--settle", type=float, default=0.3)
    parser.add_argument("--skip-clear", action="store_true", help="Do not clear mock cartridge storage first")
    parser.add_argument("--dry-run", action="store_true", help="Print generated payload and requests")
    parser.add_argument("--list-ports", action="store_true", help="List serial ports and exit")
    args = parser.parse_args(argv)

    if args.list_ports:
        return list_ports()

    profile = PROFILES[args.profile]
    payload = encode_profile(profile)
    summary = profile_summary(profile, payload)

    if args.dry_run:
        return dry_run(args.profile, payload, summary)

    if not args.port:
        parser.error("--port is required unless --dry-run or --list-ports is used")

    return run_smoke(args, args.profile, payload, summary)


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
