#!/usr/bin/env python3
import json
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "host_tools"))

import phoenix_studio_export as studio


class StudioExportTest(unittest.TestCase):
    def make_project(self) -> dict:
        return {
            "version": 1,
            "projects": {
                "items": {
                    "PROJECT_TYPE_LABORATORY": {
                        "name": "Polaris CRP",
                        "lot": "LOT26A",
                        "refNumber": "CRP001",
                        "expirationDate": "2027-12-31T23:59:59.999Z",
                        "detectionType": "colorimetric",
                        "cartridgeType": "cartridge",
                        "manufacturerRef": 7,
                        "patientNote": "MUST-NOT-LEAK",
                    }
                }
            },
            "cartridge": {
                "roi": {"x": 600, "y": 150, "w": 100, "h": 500},
                "roiMM": {"x": -1.5, "y": 8.8, "w": 3.5, "h": 18.0},
                "roiXBias": 643,
                "roiYBias": 401,
                "roiScaleFactor": 0.0361,
                "linesOrder": ["ctrl-1", "test-1"],
                "linesItems": {
                    "ctrl-1": {
                        "id": "ctrl-1",
                        "control": True,
                        "coords": {"x": 130, "w": 30},
                    },
                    "test-1": {
                        "id": "test-1",
                        "control": False,
                        "assayId": "assay-1",
                        "coords": {"x": 260, "w": 30},
                    },
                },
                "assaysOrder": ["assay-1"],
                "assaysItems": {
                    "assay-1": {
                        "id": "assay-1",
                        "name": "CRP [Mass/volume] in Serum",
                        "lineId": "test-1",
                        "loincId": "1988-5",
                        "signalType": "tlDivCl",
                        "selectedChannel": "R",
                        "measureUnitId": 1,
                        "incubationTime": 10,
                        "div5PLCoefficients": {
                            "A": 1.0,
                            "B": 2.0,
                            "C": 3.0,
                            "D": 4.0,
                            "G": 5.0,
                        },
                        "rangesOrder": ["range-1", "range-2"],
                        "specimenType": "MUST-NOT-LEAK",
                    }
                },
                "rangesItems": {
                    "range-1": {
                        "id": "range-1",
                        "assayId": "assay-1",
                        "from": "",
                        "till": "5.0",
                        "isNormal": True,
                    },
                    "range-2": {
                        "id": "range-2",
                        "assayId": "assay-1",
                        "from": "5.0",
                        "till": "200.0",
                        "isNormal": False,
                        "notExactValue": True,
                    },
                },
                "measurementPointsItems": {
                    "point-1": {
                        "sampleId": "MUST-NOT-LEAK",
                    }
                },
            },
        }

    def write_nested_zip(self, tmp: str) -> Path:
        inner = Path(tmp) / "CRP202701.zip"
        with zipfile.ZipFile(inner, "w") as zf:
            zf.writestr("CRP202701/project.json", json.dumps(self.make_project()))
        outer = Path(tmp) / "WhatsApp-Chat.zip"
        with zipfile.ZipFile(outer, "w") as zf:
            zf.write(inner, "CRP202701.zip")
        return outer

    def test_nested_project_converts_to_clean_metadata(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_nested_zip(tmp)
            exports, invalid = studio.load_project_exports([source])

        self.assertEqual(invalid, [])
        self.assertEqual(len(exports), 1)
        converted = studio.convert_project(exports[0], lot="LOT26A", ref="CRP001")
        metadata = converted["metadata"]
        cartridge = metadata["cartridge"]
        strip = metadata["strips"][0]
        assay = strip["assays"][0]

        self.assertFalse(converted["patientData"])
        self.assertEqual(cartridge["lot"], "LOT26A")
        self.assertEqual(cartridge["ref_number"], "CRP001")
        self.assertEqual(cartridge["expires"]["year"], 27)
        self.assertEqual(cartridge["expires"]["full_year"], 2027)
        self.assertEqual(cartridge["detection_family"], "colorimetric")
        self.assertEqual(cartridge["cartridge_family"], "cassette")
        self.assertEqual(metadata["coord"]["x_bias"], 643)
        self.assertEqual(len(strip["controls"]), 1)
        self.assertEqual(len(assay["test_markers"]), 1)
        self.assertEqual(assay["algorithm_byte"], 0x06)
        self.assertEqual(assay["coefficients"]["div"], [1.0, 2.0, 3.0, 4.0, 5.0])
        self.assertEqual(len(assay["ranges"]), 2)
        self.assertTrue(assay["ranges"][0]["is_normal"])
        self.assertTrue(assay["ranges"][1]["hide_concentration"])

        text = json.dumps(converted, sort_keys=True)
        self.assertNotIn("MUST-NOT-LEAK", text)
        self.assertNotIn("patientNote", text)
        self.assertNotIn("specimenType", text)
        self.assertNotIn("sampleId", text)

    def test_vector_output_builds_v4_binary_payload(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_nested_zip(tmp)
            exports, _ = studio.load_project_exports([source])
            converted = studio.convert_project(exports[0], lot="LOT26A", ref="CRP001")
            vector = studio.build_vector(converted)

        self.assertEqual(vector["vector"]["binaryVersion"], 4)
        self.assertGreater(vector["vector"]["bytes"], 60)
        self.assertTrue(vector["vector"]["base64"])
        self.assertEqual(vector["vector"]["smokeSummary"]["assayCount"], 1)

    def test_cli_selects_nested_project(self):
        with tempfile.TemporaryDirectory() as tmp:
            source = self.write_nested_zip(tmp)
            proc = subprocess.run(
                [
                    sys.executable,
                    str(ROOT / "host_tools" / "phoenix_studio_export.py"),
                    "--source",
                    str(source),
                    "--match-test",
                    "CRP [Mass/volume] in Serum",
                    "--lot",
                    "LOT26A",
                    "--ref",
                    "CRP001",
                    "--format",
                    "vector",
                ],
                check=False,
                text=True,
                capture_output=True,
            )

        self.assertEqual(proc.returncode, 0, proc.stderr)
        payload = json.loads(proc.stdout)
        self.assertEqual(payload["metadata"]["cartridge"]["lot"], "LOT26A")
        self.assertEqual(payload["vector"]["smokeSummary"]["name"], "Polaris CRP")


if __name__ == "__main__":
    unittest.main()
