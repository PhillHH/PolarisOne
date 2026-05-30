#!/usr/bin/env python3
import json
import subprocess
import sys
import tempfile
import unittest
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "host_tools"))

import phoenix_onboarding_smoke as smoke


class OnboardingSmokeTest(unittest.TestCase):
    def write_json(self, tmp: str, payload: object) -> Path:
        path = Path(tmp) / "metadata.json"
        path.write_text(json.dumps(payload), encoding="utf-8")
        return path

    def input_for(self, source: Path, payload: str | None = None) -> smoke.OnboardingInput:
        return smoke.OnboardingInput(
            identity_payload=payload or "role=cartridge;gtin=04251766300002;lot=LOT26A;ref=REF001",
            test_name="D-Dimer",
            metadata_sources=(source,),
            current_date=date(2026, 5, 30),
            req_prefix="test-onboard",
        )

    def test_plan_links_decode_preflight_import_ready(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_json(tmp, {
                "content": {
                    "data": {
                        "testName": "D-Dimer",
                        "lotNumber": "LOT26A",
                        "refNumber": "REF001",
                        "gtin": "04251766300002",
                        "metadataId": 501,
                        "expirationYear": 2027,
                        "expirationMonth": 6,
                        "patientName": "MUST-NOT-LEAK",
                    }
                }
            })
            plan = smoke.build_plan(self.input_for(source))

        self.assertTrue(plan["readyForBench"])
        self.assertEqual(plan["metadataDecision"], "ready_import")
        self.assertEqual(plan["stepCount"], 4)
        self.assertEqual(
            [step["send"]["method"] for step in plan["steps"]],
            [
                "phx_barcode_decode",
                "phx_cartridge_preflight",
                "phx_metadata_cache_import",
                "phx_cartridge_preflight",
            ],
        )
        self.assertEqual(plan["steps"][1]["expected"]["decision"], "need_metadata_import")
        self.assertEqual(plan["steps"][3]["expected"]["decision"], "ready_offline")
        text = json.dumps(plan, sort_keys=True)
        self.assertIn('"patientData": false', text)
        self.assertNotIn("MUST-NOT-LEAK", text)
        self.assertNotIn("patientName", text)

    def test_mismatch_stops_before_import(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_json(tmp, {
                "testName": "D-Dimer",
                "lot": "OTHER",
                "ref": "REF999",
                "metadataId": 502,
            })
            plan = smoke.build_plan(self.input_for(source))

        self.assertFalse(plan["readyForBench"])
        self.assertEqual(plan["metadataDecision"], "mismatch")
        self.assertEqual(plan["stepCount"], 2)
        self.assertNotIn("phx_metadata_cache_import", json.dumps(plan))

    def test_cli_returns_zero_for_ready_plan(self):
        cli = ROOT / "host_tools" / "phoenix_onboarding_smoke.py"
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_json(tmp, {
                "testName": "D-Dimer",
                "lot": "LOT26A",
                "ref": "REF001",
                "metadataId": 503,
                "expirationDate": "2027-06-30",
            })
            proc = subprocess.run(
                [
                    sys.executable,
                    str(cli),
                    "--source",
                    str(source),
                    "--identity-payload",
                    "role=cartridge;lot=LOT26A;ref=REF001",
                    "--test-name",
                    "D-Dimer",
                    "--current-date",
                    "2026-05-30",
                ],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
            )
        self.assertEqual(proc.returncode, 0, proc.stderr)
        plan = json.loads(proc.stdout)
        self.assertTrue(plan["readyForBench"])


if __name__ == "__main__":
    unittest.main()
