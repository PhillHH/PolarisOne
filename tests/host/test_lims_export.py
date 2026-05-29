#!/usr/bin/env python3
import csv
import contextlib
import copy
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
        self.assertEqual(rows[0]["qc_blocked"], "False")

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

    def test_interpretation_status_code_passthrough(self):
        """DX365-compatible numeric status flows raw -> normalized -> CSV (C-126/C-130)."""
        raw = {
            "event": "MEASURE_DONE",
            "device": "reader",
            "concentration": 5.4,
            "unit": "%",
            "error": "OK",
            "interpretation": {"status": "normal", "statusCode": 1,
                               "referenceRange": "4 - 6.5 %"},
        }
        normalized = lims.normalize_result(raw)
        meas = normalized["measurements"][0]
        self.assertEqual(meas.get("statusCode"), 1)
        self.assertEqual(meas.get("interpretationStatus"), "normal")
        rows = list(csv.DictReader(io.StringIO(lims.render_csv(normalized))))
        self.assertEqual(rows[0]["status_code"], "1")
        self.assertEqual(rows[0]["interpretation_status"], "normal")

    def test_dx365_measurement_api_preview_is_normalized(self):
        raw = {
            "content": {
                "fileName": "1734468676.json",
                "deviceId": "010426247918003401S0DA2446000003",
                "data": {
                    "patientId": "6545",
                    "sex": "male",
                    "age": "0",
                    "timestamp": 1734468676,
                    "testName": "D-Dimer",
                    "testSerialNumber": "0",
                    "lotNumber": "2023102305",
                    "refNumber": "A1C5050200",
                    "assays": [
                        {
                            "codeInterpretation": 46,
                            "units": 77,
                            "loincCode": "91556-1",
                            "result": "1.8",
                            "interpretationCount": 1,
                            "interpretations": [
                                {
                                    "refMin": "0",
                                    "refMax": "0.5",
                                    "refInterpretation": 46,
                                }
                            ],
                        }
                    ],
                },
            }
        }
        normalized = lims.normalize_result(raw)
        self.assertEqual(normalized["resultId"], "1734468676")
        self.assertEqual(normalized["device"]["id"], "010426247918003401S0DA2446000003")
        self.assertEqual(normalized["device"]["serial"], "010426247918003401S0DA2446000003")
        self.assertEqual(normalized["patient"]["id"], "6545")
        self.assertEqual(normalized["patient"]["sex"], "M")
        self.assertEqual(normalized["cartridge"]["lot"], "2023102305")
        self.assertEqual(normalized["cartridge"]["ref"], "A1C5050200")
        meas = normalized["measurements"][0]
        self.assertEqual(meas["analyte"], "D-Dimer")
        self.assertEqual(meas["loinc"], "91556-1")
        self.assertEqual(meas["value"], 1.8)
        self.assertEqual(meas["unit"], "mg/L")
        self.assertEqual(meas["statusCode"], 46)
        self.assertEqual(meas["interpretationStatus"], "excess")
        self.assertEqual(meas["referenceRange"], "0 - 0.5")

        rows = list(csv.DictReader(io.StringIO(lims.render_csv(normalized))))
        self.assertEqual(rows[0]["device_serial"], "010426247918003401S0DA2446000003")
        self.assertEqual(rows[0]["status_code"], "46")
        self.assertEqual(rows[0]["interpretation_status"], "excess")

    def test_qc_fail_is_blocked_by_default(self):
        failed = copy.deepcopy(self.result)
        failed["qc"] = {
            "overall": "fail",
            "blockReportableResult": True,
            "operatorHint": "control line missing",
        }
        args = type("Args", (), {"qc_policy": "reject"})()
        with self.assertRaises(lims.QCExportBlocked):
            lims.render_output(failed, "hl7", args)

    def test_qc_fail_export_invalid_marks_outputs(self):
        failed = copy.deepcopy(self.result)
        failed["qc"] = {
            "overall": "fail",
            "blockReportableResult": True,
            "operatorHint": "control line missing",
        }
        prepared = lims.prepare_result_for_export(failed, "export-invalid")

        hl7 = lims.render_hl7(prepared, message_control_id="MSG2")
        self.assertIn("NTE|1|L|control line missing", hl7)
        self.assertIn("OBX|1|ST|1988-5^C-reactive protein^LN|||mg/L|<5.0|H|||X|", hl7)

        csv_rows = list(csv.DictReader(io.StringIO(lims.render_csv(prepared))))
        self.assertEqual(csv_rows[0]["qc_blocked"], "True")
        self.assertEqual(csv_rows[0]["qc_reason"], "control line missing")

        bundle = lims.render_fhir(prepared)
        resources = [entry["resource"] for entry in bundle["entry"]]
        report = next(r for r in resources if r["resourceType"] == "DiagnosticReport")
        observation = next(r for r in resources if r["resourceType"] == "Observation")
        self.assertEqual(report["status"], "cancelled")
        self.assertEqual(observation["status"], "cancelled")
        self.assertEqual(observation["dataAbsentReason"]["coding"][0]["code"], "not-performed")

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

    def test_cli_qc_fail_returns_two_unless_export_invalid(self):
        import tempfile

        failed = copy.deepcopy(lims.SAMPLE_RESULT)
        failed["qc"] = {
            "overall": "fail",
            "blockReportableResult": True,
            "operatorHint": "bad image",
        }
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "failed.json"
            path.write_text(json.dumps(failed), encoding="utf-8")
            stderr = io.StringIO()
            with contextlib.redirect_stderr(stderr):
                rc = lims.main(["--input", str(path), "--format", "hl7"])
            self.assertEqual(rc, 2)
            self.assertIn("QC blocks reportable", stderr.getvalue())

            stdout = io.StringIO()
            with contextlib.redirect_stdout(stdout):
                rc = lims.main([
                    "--input",
                    str(path),
                    "--format",
                    "hl7",
                    "--qc-policy",
                    "export-invalid",
                ])
            self.assertEqual(rc, 0)
            self.assertIn("NTE|1|L|bad image", stdout.getvalue())


if __name__ == "__main__":
    unittest.main()
