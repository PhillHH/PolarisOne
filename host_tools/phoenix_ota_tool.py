#!/usr/bin/env python3
"""Build, digest, sign, and verify Phoenix OTA manifests."""

from __future__ import annotations

import argparse
import base64
import hashlib
import json
import re
import struct
import sys
import time
from pathlib import Path
from typing import Any

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec, utils


COMPONENTS = ("reader", "display", "bootloader", "partition_table")
COMPONENT_IDS = {name: i for i, name in enumerate(COMPONENTS)}
FORMAT_VERSION_DEFAULT = 1
PRODUCT_LEN = 32
VERSION_LEN = 16
SHA256_LEN = 32
PUBLIC_KEY_LEN = 64
SIGNATURE_LEN = 64

COMPRESSION = {"none": 0, "zlib": 1}
ROLLBACK = {"none": 0, "on_fail": 1}
UPLOAD_METHOD = "phx_firmware_upload"
UPLOAD_CHUNK_MAX = 512


def _int(value: Any, default: int = 0) -> int:
    if value is None:
        return default
    if isinstance(value, bool):
        return int(value)
    if isinstance(value, int):
        return value
    if isinstance(value, str):
        return int(value, 0)
    raise ValueError(f"cannot convert {value!r} to int")


def _enum(value: Any, table: dict[str, int], default: int = 0) -> int:
    if value is None:
        return default
    if isinstance(value, int):
        return value
    key = str(value).strip().lower().replace("-", "_")
    if key not in table:
        raise ValueError(f"unknown enum value {value!r}")
    return table[key]


def _fixed_ascii(value: Any, length: int, field: str) -> bytes:
    text = "" if value is None else str(value)
    try:
        raw = text.encode("ascii")
    except UnicodeEncodeError as exc:
        raise ValueError(f"{field} must be ASCII") from exc
    if len(raw) > length:
        raise ValueError(f"{field} is too long: {len(raw)} > {length}")
    return raw + b"\x00" * (length - len(raw))


def _hex_to_bytes(value: Any, length: int, field: str) -> bytes:
    if value is None:
        return b"\x00" * length
    if isinstance(value, bytes):
        raw = value
    else:
        text = str(value).strip()
        if text.startswith("0x"):
            text = text[2:]
        text = re.sub(r"[^0-9a-fA-F]", "", text)
        raw = bytes.fromhex(text)
    if len(raw) != length:
        raise ValueError(f"{field} must be {length} bytes, got {len(raw)}")
    return raw


def _component_id(value: Any, default: int) -> int:
    if value is None:
        return default
    if isinstance(value, int):
        return value
    key = str(value).strip().lower().replace("-", "_")
    if key not in COMPONENT_IDS:
        raise ValueError(f"unknown component {value!r}")
    return COMPONENT_IDS[key]


def _manifest_images(manifest: dict[str, Any]) -> dict[str, Any]:
    images = manifest.get("images")
    return images if isinstance(images, dict) else manifest


def _image_meta_bytes(manifest: dict[str, Any], name: str, default_id: int) -> bytes:
    images = _manifest_images(manifest)
    image = images.get(name) or {}
    present = bool(image.get("present", bool(image)))
    component = _component_id(image.get("component"), default_id)
    flash_offset = _int(image.get("flash_offset"), 0)
    image_size = _int(image.get("image_size", image.get("size")), 0)
    sha256 = _hex_to_bytes(image.get("sha256"), SHA256_LEN, f"{name}.sha256")
    secure_version = _int(image.get("secure_version"), 0)
    compression = _enum(image.get("compression"), COMPRESSION, 0)
    rollback = _enum(image.get("rollback_policy"), ROLLBACK, 0)
    return b"".join(
        [
            struct.pack("<I", component),
            struct.pack("<I", flash_offset),
            struct.pack("<I", image_size),
            sha256,
            struct.pack("<I", secure_version),
            struct.pack("<B", compression),
            struct.pack("<B", rollback),
            struct.pack("<B", 1 if present else 0),
        ]
    )


def canonical_manifest_preimage(manifest: dict[str, Any]) -> bytes:
    """Return the byte stream hashed by firmware phx_ota_backend_idf."""

    format_version = _int(manifest.get("format_version", manifest.get("format")), FORMAT_VERSION_DEFAULT)
    hardware_mask = _int(manifest.get("hardware_mask", manifest.get("hardware")), 0)
    created_at = _int(manifest.get("created_at_unix", manifest.get("created_at")), 0)

    parts = [
        b"PHXOTAM1",
        struct.pack("<H", format_version),
        _fixed_ascii(manifest.get("product"), PRODUCT_LEN, "product"),
        struct.pack("<I", hardware_mask),
        _fixed_ascii(manifest.get("version"), VERSION_LEN, "version"),
        _fixed_ascii(manifest.get("min_version"), VERSION_LEN, "min_version"),
        struct.pack("<Q", created_at & 0xFFFFFFFFFFFFFFFF),
    ]
    for default_id, name in enumerate(COMPONENTS):
        parts.append(_image_meta_bytes(manifest, name, default_id))
    return b"".join(parts)


def manifest_digest(manifest: dict[str, Any]) -> bytes:
    return hashlib.sha256(canonical_manifest_preimage(manifest)).digest()


def image_record(path: Path, component: str, offset: int, rollback: str) -> dict[str, Any]:
    data = path.read_bytes()
    return {
        "component": component,
        "flash_offset": offset,
        "image_size": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "secure_version": 0,
        "compression": "none",
        "rollback_policy": rollback,
        "present": True,
    }


def _upload_prefix(component: str) -> str:
    return "partitionTable" if component == "partition_table" else component


def _present_image(manifest: dict[str, Any], component: str) -> dict[str, Any] | None:
    image = _manifest_images(manifest).get(component) or {}
    if not bool(image.get("present", bool(image))):
        return None
    return image


def _optional_signature_hex(manifest: dict[str, Any], signature_path: str | None = None) -> str | None:
    if signature_path:
        return Path(signature_path).read_bytes().hex()
    sig = manifest.get("signature")
    if isinstance(sig, dict):
        sig = sig.get("value")
    if sig is None:
        return None
    return _hex_to_bytes(sig, SIGNATURE_LEN, "signature").hex()


def upload_begin_params(manifest: dict[str, Any], signature_hex: str | None = None) -> dict[str, Any]:
    params: dict[str, Any] = {
        "action": "begin",
        "formatVersion": _int(manifest.get("format_version", manifest.get("format")), FORMAT_VERSION_DEFAULT),
        "product": str(manifest.get("product", "")),
        "version": str(manifest.get("version", "")),
        "minVersion": str(manifest.get("min_version", manifest.get("minVersion", ""))),
        "hardwareMask": _int(manifest.get("hardware_mask", manifest.get("hardware")), 0),
        "createdAt": _int(manifest.get("created_at_unix", manifest.get("created_at")), 0),
    }
    if signature_hex:
        params["signature"] = signature_hex

    for component in COMPONENTS:
        image = _present_image(manifest, component)
        if not image:
            continue
        prefix = _upload_prefix(component)
        params[f"{prefix}Size"] = _int(image.get("image_size", image.get("size")), 0)
        params[f"{prefix}Sha256"] = _hex_to_bytes(
            image.get("sha256"), SHA256_LEN, f"{component}.sha256"
        ).hex()
        params[f"{prefix}FlashOffset"] = _int(image.get("flash_offset"), 0)
        params[f"{prefix}SecureVersion"] = _int(image.get("secure_version"), 0)
        params[f"{prefix}Compression"] = _enum(image.get("compression"), COMPRESSION, 0)
        params[f"{prefix}Rollback"] = _enum(image.get("rollback_policy"), ROLLBACK, 0)
    return params


def upload_envelope(req_id: str, params: dict[str, Any]) -> str:
    return json.dumps(
        {"reqId": req_id, "method": UPLOAD_METHOD, "params": params},
        separators=(",", ":"),
    )


def iter_upload_envelopes(
    manifest: dict[str, Any],
    image_paths: dict[str, Path],
    *,
    chunk_size: int = UPLOAD_CHUNK_MAX,
    req_prefix: str = "ota",
    signature_hex: str | None = None,
):
    if chunk_size <= 0 or chunk_size > UPLOAD_CHUNK_MAX:
        raise ValueError(f"chunk_size must be 1..{UPLOAD_CHUNK_MAX}")
    if not req_prefix:
        raise ValueError("req_prefix must not be empty")

    yield upload_envelope(f"{req_prefix}-begin", upload_begin_params(manifest, signature_hex))

    for component in COMPONENTS:
        image = _present_image(manifest, component)
        if not image:
            continue
        path = image_paths.get(component)
        if path is None:
            raise ValueError(f"{component} image is present in manifest but no path was supplied")
        data = path.read_bytes()
        expected_size = _int(image.get("image_size", image.get("size")), 0)
        expected_sha = _hex_to_bytes(image.get("sha256"), SHA256_LEN, f"{component}.sha256")
        if len(data) != expected_size:
            raise ValueError(f"{component} size mismatch: {len(data)} != {expected_size}")
        actual_sha = hashlib.sha256(data).digest()
        if actual_sha != expected_sha:
            raise ValueError(f"{component} sha256 mismatch")

        for offset in range(0, len(data), chunk_size):
            chunk = data[offset : offset + chunk_size]
            params = {
                "action": "chunk",
                "component": component,
                "offset": offset,
                "data": base64.b64encode(chunk).decode("ascii"),
            }
            yield upload_envelope(f"{req_prefix}-{component}-{offset:08x}", params)

    finish: dict[str, Any] = {"action": "finish"}
    if signature_hex:
        finish["signature"] = signature_hex
    yield upload_envelope(f"{req_prefix}-finish", finish)


def load_manifest(path: Path) -> dict[str, Any]:
    with path.open("r", encoding="utf-8") as f:
        data = json.load(f)
    if not isinstance(data, dict):
        raise ValueError("manifest JSON must be an object")
    return data


def write_json(path: Path, data: dict[str, Any]) -> None:
    text = json.dumps(data, indent=2, sort_keys=True) + "\n"
    path.write_text(text, encoding="utf-8")


def load_private_key(path: Path) -> ec.EllipticCurvePrivateKey:
    key = serialization.load_pem_private_key(path.read_bytes(), password=None)
    if not isinstance(key, ec.EllipticCurvePrivateKey) or not isinstance(key.curve, ec.SECP256R1):
        raise ValueError("private key must be ECDSA P-256 / secp256r1")
    return key


def public_key_raw(public_key: ec.EllipticCurvePublicKey) -> bytes:
    numbers = public_key.public_numbers()
    return numbers.x.to_bytes(32, "big") + numbers.y.to_bytes(32, "big")


def load_public_key_raw(path_or_hex: str) -> bytes:
    candidate = Path(path_or_hex)
    if candidate.exists():
        data = candidate.read_bytes()
        if data.startswith(b"-----BEGIN"):
            key = serialization.load_pem_public_key(data)
            if not isinstance(key, ec.EllipticCurvePublicKey) or not isinstance(key.curve, ec.SECP256R1):
                raise ValueError("public key must be ECDSA P-256 / secp256r1")
            return public_key_raw(key)
        text = data.decode("ascii", errors="ignore").strip()
        if len(data) == PUBLIC_KEY_LEN:
            return data
    else:
        text = path_or_hex
    raw = _hex_to_bytes(text, PUBLIC_KEY_LEN, "public_key")
    return raw


def sign_digest(private_key: ec.EllipticCurvePrivateKey, digest: bytes) -> bytes:
    der = private_key.sign(digest, ec.ECDSA(utils.Prehashed(hashes.SHA256())))
    r, s = utils.decode_dss_signature(der)
    return r.to_bytes(32, "big") + s.to_bytes(32, "big")


def verify_digest(public_key_xy: bytes, digest: bytes, signature: bytes) -> bool:
    if len(public_key_xy) != PUBLIC_KEY_LEN:
        raise ValueError("public key must be 64 raw bytes")
    if len(signature) != SIGNATURE_LEN:
        raise ValueError("signature must be 64 raw bytes")
    x = int.from_bytes(public_key_xy[:32], "big")
    y = int.from_bytes(public_key_xy[32:], "big")
    pub = ec.EllipticCurvePublicNumbers(x, y, ec.SECP256R1()).public_key()
    r = int.from_bytes(signature[:32], "big")
    s = int.from_bytes(signature[32:], "big")
    der = utils.encode_dss_signature(r, s)
    try:
        pub.verify(der, digest, ec.ECDSA(utils.Prehashed(hashes.SHA256())))
        return True
    except InvalidSignature:
        return False


def signature_from_manifest_or_file(manifest: dict[str, Any], path: str | None) -> bytes:
    if path:
        return Path(path).read_bytes()
    sig = manifest.get("signature")
    if isinstance(sig, dict):
        sig = sig.get("value")
    return _hex_to_bytes(sig, SIGNATURE_LEN, "signature")


def build_manifest(args: argparse.Namespace) -> int:
    manifest: dict[str, Any] = {
        "format": args.format,
        "product": args.product,
        "hardware": args.hardware_mask,
        "version": args.version,
        "min_version": args.min_version or "",
        "created_at": args.created_at if args.created_at is not None else int(time.time()),
        "images": {},
    }
    image_args = [
        ("reader", args.reader_bin, args.reader_offset, "on_fail"),
        ("display", args.display_bin, args.display_offset, "on_fail"),
        ("bootloader", args.bootloader_bin, args.bootloader_offset, "none"),
        ("partition_table", args.partition_table_bin, args.partition_table_offset, "none"),
    ]
    for component, path, offset, rollback in image_args:
        if path:
            manifest["images"][component] = image_record(Path(path), component, offset, rollback)
    write_json(Path(args.out), manifest)
    return 0


def cmd_digest(args: argparse.Namespace) -> int:
    print(manifest_digest(load_manifest(Path(args.manifest))).hex())
    return 0


def cmd_sign(args: argparse.Namespace) -> int:
    manifest = load_manifest(Path(args.manifest))
    digest = manifest_digest(manifest)
    key = load_private_key(Path(args.private_key))
    signature = sign_digest(key, digest)
    if args.signature_out:
        Path(args.signature_out).write_bytes(signature)
    if args.signed_manifest_out:
        signed = dict(manifest)
        signed["signature"] = {
            "scheme": "ecdsa_p256_sha256_raw",
            "value": signature.hex(),
        }
        write_json(Path(args.signed_manifest_out), signed)
    if not args.signature_out and not args.signed_manifest_out:
        print(signature.hex())
    return 0


def cmd_verify(args: argparse.Namespace) -> int:
    manifest = load_manifest(Path(args.manifest))
    digest = manifest_digest(manifest)
    signature = signature_from_manifest_or_file(manifest, args.signature)
    public_key = load_public_key_raw(args.public_key)
    if not verify_digest(public_key, digest, signature):
        print("signature invalid", file=sys.stderr)
        return 1
    print("signature ok")
    return 0


def cmd_public_key(args: argparse.Namespace) -> int:
    if args.private_key:
        public_key = load_private_key(Path(args.private_key)).public_key()
    else:
        loaded = serialization.load_pem_public_key(Path(args.public_key_pem).read_bytes())
        if not isinstance(loaded, ec.EllipticCurvePublicKey) or not isinstance(loaded.curve, ec.SECP256R1):
            raise ValueError("public key must be ECDSA P-256 / secp256r1")
        public_key = loaded
    raw = public_key_raw(public_key)
    if args.out:
        Path(args.out).write_bytes(raw)
    print(raw.hex())
    return 0


def cmd_generate_key(args: argparse.Namespace) -> int:
    private_key = ec.generate_private_key(ec.SECP256R1())
    private_pem = private_key.private_bytes(
        serialization.Encoding.PEM,
        serialization.PrivateFormat.PKCS8,
        serialization.NoEncryption(),
    )
    Path(args.private_key_out).write_bytes(private_pem)
    raw = public_key_raw(private_key.public_key())
    if args.public_key_raw_out:
        Path(args.public_key_raw_out).write_bytes(raw)
    if args.public_key_hex_out:
        Path(args.public_key_hex_out).write_text(raw.hex() + "\n", encoding="ascii")
    print(raw.hex())
    return 0


def cmd_emit_upload(args: argparse.Namespace) -> int:
    manifest = load_manifest(Path(args.manifest))
    signature_hex = _optional_signature_hex(manifest, args.signature)
    image_paths = {
        "reader": Path(args.reader_bin) if args.reader_bin else None,
        "display": Path(args.display_bin) if args.display_bin else None,
        "bootloader": Path(args.bootloader_bin) if args.bootloader_bin else None,
        "partition_table": Path(args.partition_table_bin) if args.partition_table_bin else None,
    }
    paths = {k: v for k, v in image_paths.items() if v is not None}
    for line in iter_upload_envelopes(
        manifest,
        paths,
        chunk_size=args.chunk_size,
        req_prefix=args.req_prefix,
        signature_hex=signature_hex,
    ):
        print(line)
    return 0


def add_common_offsets(parser: argparse.ArgumentParser) -> None:
    parser.add_argument("--reader-offset", type=lambda s: int(s, 0), default=0)
    parser.add_argument("--display-offset", type=lambda s: int(s, 0), default=0)
    parser.add_argument("--bootloader-offset", type=lambda s: int(s, 0), default=0)
    parser.add_argument("--partition-table-offset", type=lambda s: int(s, 0), default=0x8000)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)

    p = sub.add_parser("make-manifest", help="create manifest JSON from binaries")
    p.add_argument("--product", required=True)
    p.add_argument("--version", required=True)
    p.add_argument("--min-version", default="")
    p.add_argument("--hardware-mask", type=lambda s: int(s, 0), default=0)
    p.add_argument("--format", type=int, default=FORMAT_VERSION_DEFAULT)
    p.add_argument("--created-at", type=int)
    p.add_argument("--reader-bin")
    p.add_argument("--display-bin")
    p.add_argument("--bootloader-bin")
    p.add_argument("--partition-table-bin")
    p.add_argument("--out", required=True)
    add_common_offsets(p)
    p.set_defaults(func=build_manifest)

    p = sub.add_parser("digest", help="print canonical Phoenix manifest digest")
    p.add_argument("--manifest", required=True)
    p.set_defaults(func=cmd_digest)

    p = sub.add_parser("sign", help="sign manifest digest with P-256 private key")
    p.add_argument("--manifest", required=True)
    p.add_argument("--private-key", required=True)
    p.add_argument("--signature-out")
    p.add_argument("--signed-manifest-out")
    p.set_defaults(func=cmd_sign)

    p = sub.add_parser("verify", help="verify raw r||s manifest signature")
    p.add_argument("--manifest", required=True)
    p.add_argument("--public-key", required=True, help="raw key file, key hex, or PEM public key")
    p.add_argument("--signature", help="raw signature file; if omitted, uses manifest.signature")
    p.set_defaults(func=cmd_verify)

    p = sub.add_parser("public-key", help="extract raw X||Y public key hex")
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument("--private-key")
    group.add_argument("--public-key-pem")
    p.add_argument("--out")
    p.set_defaults(func=cmd_public_key)

    p = sub.add_parser("generate-key", help="generate development P-256 signing key")
    p.add_argument("--private-key-out", required=True)
    p.add_argument("--public-key-raw-out")
    p.add_argument("--public-key-hex-out")
    p.set_defaults(func=cmd_generate_key)

    p = sub.add_parser("emit-upload", help="emit JSON envelope lines for firmware upload")
    p.add_argument("--manifest", required=True, help="Phoenix manifest JSON; may include signature")
    p.add_argument("--signature", help="raw r||s signature file; overrides manifest.signature")
    p.add_argument("--reader-bin")
    p.add_argument("--display-bin")
    p.add_argument("--bootloader-bin")
    p.add_argument("--partition-table-bin")
    p.add_argument("--chunk-size", type=int, default=UPLOAD_CHUNK_MAX)
    p.add_argument("--req-prefix", default="ota")
    p.set_defaults(func=cmd_emit_upload)

    args = parser.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
