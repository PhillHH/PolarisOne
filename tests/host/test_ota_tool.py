#!/usr/bin/env python3
import copy
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "host_tools"))

import phoenix_ota_tool as ota


SAMPLE_MANIFEST = {
    "format": 1,
    "product": "phoenix-reader-001",
    "hardware": 0,
    "version": "0.3.1",
    "min_version": "0.3.0",
    "created_at": 1_700_000_000,
    "images": {
        "reader": {
            "component": "reader",
            "flash_offset": 0,
            "image_size": 4,
            "sha256": "3316348dbadfb7b11c7c2ea235949419e23f9fa898ad2c198f999617912a9925",
            "secure_version": 0,
            "compression": "none",
            "rollback_policy": "on_fail",
            "present": True,
        },
        "display": {
            "component": "display",
            "flash_offset": 0,
            "image_size": 3,
            "sha256": "77909277a1ffc4b06a39d95f00d94b495a5c099351155c60d552c4dc8822cf9a",
            "secure_version": 0,
            "compression": "none",
            "rollback_policy": "on_fail",
            "present": True,
        },
    },
}


class OtaToolTest(unittest.TestCase):
    def test_digest_is_stable(self):
        digest = ota.manifest_digest(SAMPLE_MANIFEST).hex()
        self.assertEqual(
            digest,
            "7c00f7d92d8aca9a081c784be432540cd8844e080e52b538b154a2398db994f5",
        )

    def test_sign_verify_and_tamper(self):
        key = ota.ec.generate_private_key(ota.ec.SECP256R1())
        digest = ota.manifest_digest(SAMPLE_MANIFEST)
        sig = ota.sign_digest(key, digest)
        pub = ota.public_key_raw(key.public_key())

        self.assertEqual(len(sig), 64)
        self.assertEqual(len(pub), 64)
        self.assertTrue(ota.verify_digest(pub, digest, sig))

        tampered = copy.deepcopy(SAMPLE_MANIFEST)
        tampered["version"] = "0.3.2"
        self.assertFalse(ota.verify_digest(pub, ota.manifest_digest(tampered), sig))

    def test_make_manifest_records_image_hashes(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            reader = root / "reader.bin"
            display = root / "display.bin"
            reader.write_bytes(b"read")
            display.write_bytes(b"dsp")

            rec = ota.image_record(reader, "reader", 0, "on_fail")
            self.assertEqual(rec["image_size"], 4)
            self.assertEqual(
                rec["sha256"],
                "3316348dbadfb7b11c7c2ea235949419e23f9fa898ad2c198f999617912a9925",
            )

    def test_emit_upload_envelopes_are_bounded_and_ordered(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            reader = root / "reader.bin"
            display = root / "display.bin"
            reader.write_bytes(b"read")
            display.write_bytes(b"dsp")

            lines = list(
                ota.iter_upload_envelopes(
                    SAMPLE_MANIFEST,
                    {"reader": reader, "display": display},
                    chunk_size=2,
                    req_prefix="t",
                    signature_hex="aa" * 64,
                )
            )
            self.assertEqual(len(lines), 6)
            first = json.loads(lines[0])
            self.assertEqual(first["method"], "phx_firmware_upload")
            self.assertEqual(first["params"]["action"], "begin")
            self.assertEqual(first["params"]["readerSize"], 4)
            self.assertEqual(first["params"]["displaySize"], 3)
            self.assertLess(max(len(line) for line in lines), 1536)
            self.assertEqual(json.loads(lines[-1])["params"]["action"], "finish")


if __name__ == "__main__":
    unittest.main()
