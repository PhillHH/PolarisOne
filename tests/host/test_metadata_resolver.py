#!/usr/bin/env python3
import json
import sys
import tempfile
import unittest
import zipfile
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "host_tools"))

import phoenix_metadata_resolver as resolver


class MetadataResolverTest(unittest.TestCase):
    def write_json(self, tmp: str, name: str, payload: object) -> Path:
        path = Path(tmp) / name
        path.write_text(json.dumps(payload), encoding="utf-8")
        return path

    def resolve_one(self, source: Path, **overrides):
        req = resolver.ResolveRequest(
            test_name=overrides.get("test_name", "D-Dimer"),
            lot=overrides.get("lot", "LOT26A"),
            ref=overrides.get("ref", "REF001"),
            gtin=overrides.get("gtin", "04251766300002"),
            current_date=overrides.get("current_date", date(2026, 5, 30)),
            req_id="meta-test-1",
        )
        candidates, invalid = resolver.load_candidates([source])
        return resolver.resolve_metadata(req, candidates, invalid)

    def test_matching_metadata_builds_import_envelope(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_json(tmp, "metadata.json", {
                "testName": "D-Dimer",
                "lot": "LOT26A",
                "ref": "REF001",
                "gtin": "04251766300002",
                "metadataId": 1201,
                "metadataName": "D-Dimer",
                "expirationYear": 2027,
                "expirationMonth": 3,
                "supported": True,
                "patientId": "MUST-NOT-LEAK",
            })
            result = self.resolve_one(source)

        self.assertEqual(result["decision"], "ready_import")
        envelope = result["importEnvelope"]
        self.assertEqual(envelope["method"], "phx_metadata_cache_import")
        params = envelope["params"]
        self.assertEqual(params["metadataLot"], "LOT26A")
        self.assertEqual(params["metadataRef"], "REF001")
        self.assertEqual(params["metadataId"], 1201)
        self.assertEqual(params["currentYear"], 2026)
        text = json.dumps(result, sort_keys=True)
        self.assertIn('"patientData": false', text)
        self.assertNotIn("MUST-NOT-LEAK", text)
        self.assertNotIn("patientId", text)

    def test_wrong_lot_ref_fails_closed_as_mismatch(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_json(tmp, "metadata.json", {
                "testName": "D-Dimer",
                "lot": "OTHER",
                "ref": "REF999",
                "metadataId": 1,
            })
            result = self.resolve_one(source)

        self.assertEqual(result["decision"], "mismatch")
        self.assertIsNone(result["importEnvelope"])

    def test_expired_metadata_fails_closed(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_json(tmp, "metadata.json", {
                "testName": "D-Dimer",
                "lot": "LOT26A",
                "ref": "REF001",
                "expirationYear": 2026,
                "expirationMonth": 4,
            })
            result = self.resolve_one(source)

        self.assertEqual(result["decision"], "expired")
        self.assertIsNone(result["importEnvelope"])

    def test_unsupported_metadata_fails_closed(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_json(tmp, "metadata.json", {
                "testName": "D-Dimer",
                "lot": "LOT26A",
                "ref": "REF001",
                "supported": False,
            })
            result = self.resolve_one(source)

        self.assertEqual(result["decision"], "unsupported")
        self.assertIsNone(result["importEnvelope"])

    def test_dx365_api_preview_shape_is_normalized(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_json(tmp, "dx365_result.json", {
                "content": {
                    "fileName": "1734468676.json",
                    "deviceId": "010426247918003401S0DA2446000003",
                    "data": {
                        "patientId": "6545",
                        "birthDate": "1970-01-01",
                        "testName": "D-Dimer",
                        "lotNumber": "LOT26A",
                        "refNumber": "REF001",
                    },
                }
            })
            result = self.resolve_one(source)

        self.assertEqual(result["decision"], "ready_import")
        self.assertEqual(result["match"]["metadataName"], "D-Dimer")
        self.assertGreater(result["match"]["metadataId"], 0)
        text = json.dumps(result, sort_keys=True)
        self.assertNotIn("6545", text)
        self.assertNotIn("birthDate", text)

    def test_nested_studio_project_zip_is_scanned_without_extracting(self):
        project = {
            "version": 1,
            "projects": {
                "items": {
                    "PROJECT_TYPE_LABORATORY": {
                        "name": "CPV",
                        "lot": "20250618",
                        "refNumber": "HPF-C002",
                        "expirationDate": "2027-08-31",
                        "patientNote": "MUST-NOT-LEAK",
                    }
                }
            },
            "cartridge": {
                "roi": {"x": 10, "y": 20, "w": 300, "h": 80},
                "assaysItems": {
                    "assay-1": {
                        "name": "Canine parvovirus Ag [Presence] in Stool by Immunoassay",
                    }
                },
            },
        }
        with tempfile.TemporaryDirectory() as tmp:
            inner = Path(tmp) / "CPV20250708.zip"
            with zipfile.ZipFile(inner, "w") as z:
                z.writestr("CPV20250708/project.json", json.dumps(project))
            outer = Path(tmp) / "WhatsApp-Chat.zip"
            with zipfile.ZipFile(outer, "w") as z:
                z.write(inner, "CPV20250708.zip")

            result = self.resolve_one(
                outer,
                test_name="Canine parvovirus Ag [Presence] in Stool by Immunoassay",
                lot="20250618",
                ref="HPF-C002",
                gtin="",
            )

        self.assertEqual(result["decision"], "ready_import")
        self.assertIn("CPV20250708.zip::CPV20250708/project.json",
                      result["match"]["source"])
        self.assertEqual(result["match"]["expirationYear"], 2027)
        self.assertEqual(result["match"]["expirationMonth"], 8)
        text = json.dumps(result, sort_keys=True)
        self.assertNotIn("MUST-NOT-LEAK", text)
        self.assertNotIn("patientNote", text)

    def test_invalid_source_reports_invalid_source(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / "broken.json"
            source.write_text("{", encoding="utf-8")
            result = self.resolve_one(source)

        self.assertEqual(result["decision"], "invalid_source")
        self.assertEqual(result["sourceSummary"]["invalidSources"], 1)


if __name__ == "__main__":
    unittest.main()
