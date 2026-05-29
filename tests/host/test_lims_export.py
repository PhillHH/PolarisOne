#!/usr/bin/env python3
import csv
import contextlib
import io
import json
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "host_tools"))

import phoenix_lims_export as lims


class LimsExportTest(unittest.TestCase):
    def setUp(self):
        self.result = lims.normalize_result(lims.SAMPLE_RESULT)

    def test_hl7_contains_core_oru_segments(self):
        hl7 = lims.render_hl7(
            self.result,
            message_control_id="MSG1",
            generated_at="2026-05-29T13:45:00Z",
        )
        segments = hl7.strip("\r").split("\r")
        self.assertTrue(segments[0].startswith("MSH|^~\\&|POLARIS_ONE|"))
        self.assertIn("ORU^R01", segments[0])
        self.assertTrue(any(segment.startswith("PID|1||P-EXAMPLE-001") for segment in segments))
        self.assertTrue(any(segment.startswith("OBR|1|ORD-1001|RUN-1001|") for segment in segments))
        obx = [segment for segment in segments if segment.startswith("OBX|1|NM|1988-5^C-reactive protein^LN")]
        self.assertEqual(len(obx), 1)
        self.assertIn("|12.4|mg/L|<5.0|H|", obx[0])

    def test_csv_has_one_observation_row(self):
        text = lims.render_csv(self.result)
        rows = list(csv.DictReader(io.StringIO(text)))
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["patient_id"], "P-EXAMPLE-001")
        self.assertEqual(rows[0]["loinc"], "1988-5")
        self.assertEqual(rows[0]["value"], "12.4")
        self.assertEqual(rows[0]["qc_overall"], "pass")

    def test_fhir_bundle_links_report_to_observation(self):
        bundle = lims.render_fhir(self.result)
        self.assertEqual(bundle["resourceType"], "Bundle")
        resources = [entry["resource"] for entry in bundle["entry"]]
        report = next(r for r in resources if r["resourceType"] == "DiagnosticReport")
        observation = next(r for r in resources if r["resourceType"] == "Observation")
        self.assertEqual(report["result"][0]["reference"], f"Observation/{observation['id']}")
        self.assertEqual(observation["valueQuantity"]["value"], 12.4)
        self.assertEqual(observation["code"]["coding"][0]["code"], "1988-5")

    def test_raw_measurement_is_normalized(self):
        raw = {
            "event": "MEASURE_DONE",
            "device": "reader",
            "concentration": 3.2,
            "ratio": 0.12,
            "quality": 94,
            "control": {"detected": True},
            "imageQuality": {"passed": True},
            "calibrated": True,
            "error": "OK",
        }
        normalized = lims.normalize_result(raw)
        self.assertEqual(normalized["measurements"][0]["value"], 3.2)
        self.assertEqual(normalized["qc"]["overall"], "pass")
        self.assertEqual(normalized["device"]["id"], "reader")

    def test_all_cli_writes_files(self):
        import tempfile

        with tempfile.TemporaryDirectory() as tmp:
            captured = io.StringIO()
            with contextlib.redirect_stdout(captured):
                rc = lims.main(["--sample", "--format", "all", "--out-dir", tmp])
            self.assertEqual(rc, 0)
            names = {p.name for p in Path(tmp).iterdir()}
            self.assertIn("PO-RUN-0001.hl7", names)
            self.assertIn("PO-RUN-0001.csv", names)
            self.assertIn("PO-RUN-0001.json", names)
            self.assertIn("PO-RUN-0001.fhir.json", names)


if __name__ == "__main__":
    unittest.main()
