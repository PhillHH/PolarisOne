#!/usr/bin/env python3
"""Export Polaris One measurement results to LIMS-friendly formats.

This is a host/gateway tool, not firmware logic. It keeps patient/order data
outside the reader firmware and converts a normalized Phoenix result JSON into
HL7 v2 ORU^R01, CSV, FHIR Bundle, or normalized JSON.
"""

from __future__ import annotations

import argparse
import copy
import csv
import io
import json
import re
import sys
from datetime import datetime, timezone
from pathlib import Path
from typing import Any


DEFAULT_DEVICE_ID = "polaris-one-reader"
DEFAULT_PANEL_CODE = "PO-PANEL"
DEFAULT_PANEL_NAME = "Polaris One Measurement Panel"
QC_BLOCKING_VALUES = {"fail", "failed", "invalid", "rejected", "blocked"}

DX365_UNIT_CODES = {
    1: "%",
    2: "/uL",
    3: "IU/L",
    6: "g/dL",
    7: "g/L",
    8: "g/mL",
    9: "mIU/mL",
    10: "mEq/L",
    11: "mg/dL",
    12: "mmol/L",
    13: "ng/mL",
    14: "nmol/L",
    15: "pg/mL",
    16: "pmol/L",
    17: "U/L",
    18: "uIU/mL",
    19: "ug/dL",
    20: "ug/L",
    21: "ug/mL",
    22: "umol/L",
    24: "mIU/mL",
    29: "Elisa U/mL",
    30: "IU/mL",
    31: "kIU/mL",
    32: "IU/dL",
    33: "EU/dL",
    34: "mIU/L",
    36: "fmol/mL",
    37: "pmol/mL",
    38: "nmol/mL",
    39: "umol/mL",
    40: "mol/mL",
    41: "pmol/dL",
    42: "nmol/dL",
    43: "umol/dL",
    44: "mmol/dL",
    49: "mol/L",
    50: "ueq/mL",
    52: "eq/mL",
    54: "10^6 eq/mL",
    57: "eq/L",
    58: "mEq/dL",
    59: "mOsm/L",
    60: "Osm/L",
    63: "ng/mL RBCs",
    65: "mg/mL",
    67: "pg/dL",
    68: "ng/dL",
    70: "ug/dL RBCs",
    74: "ng/L",
    75: "pg/L",
    77: "mg/L",
    79: "kg/L",
    80: "/mm3",
    81: "Cells/uL",
    82: "RBC/mm3",
    83: "10^3/uL",
    84: "10^6/uL",
    85: "10^9/uL",
    86: "/mL",
    88: "Copies/mL",
    89: "10^3/mL",
    90: "10^3 copies/mL",
    91: "10^6/mL",
    92: "10^9/mL",
    93: "/dL",
    94: "/L",
    95: "10^3/L",
    96: "10^6/L",
    97: "10^12/L",
    98: "10^9/L",
    99: "kUA/L",
    100: "RU/L",
    101: "kIU/L",
    102: "arb.U/mL",
}

DX365_INTERPRETATION_CODES = {
    2: "mild",
    3: "moderate",
    4: "pronounced",
    5: "severe",
    6: "significant",
    9: "few",
    11: "large amount",
    12: "numerous",
    13: "not detected",
    14: "detected",
    15: "negative",
    16: "positive",
    22: "traces",
    43: "insufficient",
    44: "deficient",
    45: "optimal",
    46: "excess",
    47: "critical low",
    48: "very high",
    49: "critical high",
    50: "sufficient",
}


class QCExportBlocked(RuntimeError):
    """Raised when a QC-failed result would otherwise be exported as reportable."""


SAMPLE_RESULT: dict[str, Any] = {
    "resultId": "PO-RUN-0001",
    "timestamp": "2026-05-29T13:45:00Z",
    "device": {
        "id": "reader-001",
        "model": "Polaris One",
        "serial": "PO-DEV-001",
        "softwareVersion": "0.3.0",
    },
    "patient": {
        "id": "P-EXAMPLE-001",
        "family": "Example",
        "given": "Ada",
        "birthDate": "1980-01-01",
        "sex": "F",
    },
    "order": {
        "placerOrderNumber": "ORD-1001",
        "fillerOrderNumber": "RUN-1001",
        "accession": "ACC-1001",
    },
    "specimen": {
        "id": "SPEC-1001",
        "type": "whole blood",
        "collectedAt": "2026-05-29T13:40:00Z",
    },
    "cartridge": {
        "lot": "LOT26A",
        "ref": "CRP001",
        "family": "cassette",
        "detection": "colorimetric",
    },
    "qc": {
        "overall": "pass",
        "controlDetected": True,
        "imageQualityPassed": True,
        "calibrationValid": True,
    },
    "measurements": [
        {
            "id": "obs-crp",
            "assayCode": "CRP",
            "analyte": "C-reactive protein",
            "loinc": "1988-5",
            "value": 12.4,
            "unit": "mg/L",
            "referenceRange": "<5.0",
            "flag": "H",
            "status": "final",
            "method": "colorimetric",
            "ratio": 0.2842,
            "quality": 96,
        }
    ],
}


def utc_now_iso() -> str:
    return datetime.now(timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")


def parse_iso(value: str | None) -> datetime:
    if not value:
        return datetime.now(timezone.utc).replace(microsecond=0)
    text = str(value).strip()
    if text.endswith("Z"):
        text = text[:-1] + "+00:00"
    try:
        dt = datetime.fromisoformat(text)
    except ValueError:
        return datetime.now(timezone.utc).replace(microsecond=0)
    if dt.tzinfo is None:
        dt = dt.replace(tzinfo=timezone.utc)
    return dt.astimezone(timezone.utc).replace(microsecond=0)


def hl7_ts(value: str | None) -> str:
    return parse_iso(value).strftime("%Y%m%d%H%M%S")


def safe_id(value: Any, default: str) -> str:
    text = str(value or default).strip()
    text = re.sub(r"[^A-Za-z0-9_.-]+", "-", text)
    return text or default


def hl7_escape(value: Any) -> str:
    text = "" if value is None else str(value)
    return (
        text.replace("\\", "\\E\\")
        .replace("|", "\\F\\")
        .replace("^", "\\S\\")
        .replace("&", "\\T\\")
        .replace("~", "\\R\\")
        .replace("\r", " ")
        .replace("\n", " ")
    )


def csv_text(value: Any) -> str:
    return "" if value is None else str(value)


def qc_status_text(result: dict[str, Any]) -> str:
    qc = result.get("qc")
    if not isinstance(qc, dict):
        return ""
    value = qc.get("overall", qc.get("status", ""))
    return str(value or "").strip().lower()


def qc_blocks_reportable(result: dict[str, Any]) -> bool:
    qc = result.get("qc")
    if not isinstance(qc, dict):
        return False
    if qc.get("blockReportableResult") is True:
        return True
    if qc_status_text(result) in QC_BLOCKING_VALUES:
        return True
    return False


def qc_failure_reason(result: dict[str, Any]) -> str:
    qc = result.get("qc")
    if not isinstance(qc, dict):
        return "QC failed"
    for key in ("operatorHint", "reason", "exportReason", "detail"):
        if qc.get(key):
            return str(qc[key])
    flags = qc.get("flags") or qc.get("failFlags") or qc.get("warnings")
    if isinstance(flags, list) and flags:
        return ",".join(str(flag) for flag in flags)
    if qc_status_text(result):
        return f"QC status {qc_status_text(result)}"
    return "QC failed"


def mark_qc_invalid_for_export(result: dict[str, Any]) -> dict[str, Any]:
    out = copy.deepcopy(result)
    qc = out.setdefault("qc", {})
    qc["blockReportableResult"] = True
    qc["exportStatus"] = "rejected"
    qc["exportReason"] = qc_failure_reason(result)
    for measurement in out.get("measurements") or []:
        if not isinstance(measurement, dict):
            continue
        measurement["status"] = "rejected"
        measurement["value"] = None
        measurement["flag"] = measurement.get("flag") or "QCF"
    return out


def prepare_result_for_export(result: dict[str, Any], qc_policy: str) -> dict[str, Any]:
    if not qc_blocks_reportable(result):
        return result
    if qc_policy == "export-invalid":
        return mark_qc_invalid_for_export(result)
    raise QCExportBlocked(f"QC blocks reportable LIMS export: {qc_failure_reason(result)}")


def unwrap_result(data: dict[str, Any]) -> dict[str, Any]:
    if data.get("ok") is True and isinstance(data.get("result"), dict):
        result = dict(data["result"])
        result.setdefault("device", {})
        meta = data.get("meta")
        if isinstance(meta, dict):
            result["device"].setdefault("id", meta.get("deviceId"))
        return result
    return data


def parse_number(value: Any) -> Any:
    if value is None:
        return None
    if isinstance(value, (int, float)):
        return value
    text = str(value).strip()
    if not text:
        return None
    try:
        return float(text)
    except ValueError:
        return text


def unix_to_iso(value: Any) -> str:
    try:
        ts = int(value)
    except (TypeError, ValueError):
        return utc_now_iso()
    return datetime.fromtimestamp(ts, tz=timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")


def dx365_unit_text(value: Any) -> str:
    try:
        code = int(value)
    except (TypeError, ValueError):
        return str(value or "")
    return DX365_UNIT_CODES.get(code, str(code))


def dx365_interpretation_text(value: Any) -> str:
    try:
        code = int(value)
    except (TypeError, ValueError):
        return str(value or "")
    return DX365_INTERPRETATION_CODES.get(code, str(code))


def dx365_reference_range(interpretations: Any) -> str:
    if not isinstance(interpretations, list) or not interpretations:
        return ""
    first = interpretations[0]
    if not isinstance(first, dict):
        return ""
    low = first.get("refMin")
    high = first.get("refMax")
    if low in (None, "") and high in (None, ""):
        return ""
    if low in (None, ""):
        return f"<= {high}"
    if high in (None, ""):
        return f">= {low}"
    return f"{low} - {high}"


def is_dx365_api_result(src: dict[str, Any]) -> bool:
    content = src.get("content")
    if isinstance(content, dict) and isinstance(content.get("data"), dict):
        data = content["data"]
        return isinstance(data.get("assays"), list) and "testName" in data
    if isinstance(src.get("data"), dict):
        data = src["data"]
        return isinstance(data.get("assays"), list) and "testName" in data
    return isinstance(src.get("assays"), list) and "testName" in src


def dx365_api_result_to_normalized(src: dict[str, Any]) -> dict[str, Any]:
    content = src.get("content") if isinstance(src.get("content"), dict) else {}
    data = content.get("data") if isinstance(content.get("data"), dict) else None
    if data is None and isinstance(src.get("data"), dict):
        data = src["data"]
    if data is None:
        data = src

    device_id = content.get("deviceId") or src.get("deviceId") or DEFAULT_DEVICE_ID
    file_name = content.get("fileName") or src.get("fileName") or ""
    timestamp = unix_to_iso(data.get("timestamp"))
    result_id = file_name.rsplit(".", 1)[0] if file_name else f"{device_id}-{data.get('timestamp', '')}"

    sex = str(data.get("sex") or "").strip().lower()
    sex = {"male": "M", "female": "F", "m": "M", "f": "F"}.get(sex, sex.upper())

    measurements = []
    for index, assay in enumerate(data.get("assays") or [], 1):
        if not isinstance(assay, dict):
            continue
        status_code = assay.get("codeInterpretation")
        interp_label = dx365_interpretation_text(status_code)
        measurements.append(
            {
                "id": f"obs-{index}",
                "assayCode": assay.get("loincCode") or data.get("testName") or f"ASSAY-{index}",
                "analyte": data.get("testName") or assay.get("loincCode") or f"Assay {index}",
                "loinc": assay.get("loincCode") or "",
                "value": parse_number(assay.get("result")),
                "unit": dx365_unit_text(assay.get("units")),
                "referenceRange": dx365_reference_range(assay.get("interpretations")),
                "flag": "",
                "status": "final",
                "statusCode": status_code,
                "interpretationStatus": interp_label,
                "interpretations": assay.get("interpretations") or [],
            }
        )

    return {
        "resultId": result_id or None,
        "timestamp": timestamp,
        "device": {
            "id": device_id,
            "serial": device_id,
            "model": "DX365 Igloo Reader Pro",
        },
        "patient": {
            "id": data.get("patientId") or "",
            "sex": sex,
            "age": data.get("age") or "",
        },
        "cartridge": {
            "lot": data.get("lotNumber") or "",
            "ref": data.get("refNumber") or "",
            "serial": data.get("testSerialNumber") or "",
        },
        "panel": {
            "code": safe_id(data.get("testName"), DEFAULT_PANEL_CODE),
            "name": data.get("testName") or DEFAULT_PANEL_NAME,
        },
        "qc": {
            "overall": "pass",
            "source": "dx365_measurement_api",
        },
        "measurements": measurements,
    }


def normalize_result(data: dict[str, Any]) -> dict[str, Any]:
    src = unwrap_result(dict(data))
    if isinstance(src.get("measurements"), list):
        normalized = dict(src)
    elif is_dx365_api_result(src):
        normalized = dx365_api_result_to_normalized(src)
    else:
        normalized = raw_measurement_to_normalized(src)

    normalized.setdefault("resultId", normalized.get("runId") or f"PO-{hl7_ts(normalized.get('timestamp'))}")
    normalized.setdefault("timestamp", utc_now_iso())
    for key in ("device", "patient", "order", "specimen", "cartridge", "qc", "panel"):
        if not isinstance(normalized.get(key), dict):
            normalized[key] = {}
    normalized["device"].setdefault("id", DEFAULT_DEVICE_ID)
    normalized["device"].setdefault("model", "Polaris One")
    normalized["panel"].setdefault("code", DEFAULT_PANEL_CODE)
    normalized["panel"].setdefault("name", DEFAULT_PANEL_NAME)

    cleaned_measurements = []
    for index, measurement in enumerate(normalized.get("measurements") or [], 1):
        if not isinstance(measurement, dict):
            continue
        cleaned = dict(measurement)
        cleaned.setdefault("id", f"obs-{index}")
        cleaned.setdefault("assayCode", cleaned.get("loinc") or f"ASSAY-{index}")
        cleaned.setdefault("analyte", cleaned.get("assayCode"))
        cleaned.setdefault("status", "final")
        cleaned.setdefault("unit", "")
        cleaned_measurements.append(cleaned)
    normalized["measurements"] = cleaned_measurements
    return normalized


def raw_measurement_to_normalized(src: dict[str, Any]) -> dict[str, Any]:
    measurement = {
        "id": "obs-1",
        "assayCode": src.get("assayCode") or "MEAS",
        "analyte": src.get("analyte") or "Phoenix measurement",
        "loinc": src.get("loinc") or "",
        "value": src.get("concentration"),
        "unit": src.get("unit") or "",
        "referenceRange": src.get("referenceRange") or "",
        "flag": src.get("flag") or "",
        "status": "final" if src.get("event") in (None, "MEASURE_DONE") else "preliminary",
        "ratio": src.get("ratio"),
        "quality": src.get("quality"),
        # DX365-compatible interpretation pass-through (additive; C-126/C-130).
        "statusCode": (src.get("interpretation") or {}).get("statusCode"),
        "interpretationStatus": (src.get("interpretation") or {}).get("status"),
    }
    qc = {
        "overall": "pass" if src.get("error") in (None, "OK") else "fail",
        "controlDetected": (src.get("control") or {}).get("detected"),
        "imageQualityPassed": (src.get("imageQuality") or {}).get("passed"),
        "calibrationValid": src.get("calibrated"),
    }
    return {
        "resultId": src.get("resultId") or src.get("reqId"),
        "timestamp": src.get("timestamp") or utc_now_iso(),
        "device": {"id": src.get("deviceId") or src.get("device") or DEFAULT_DEVICE_ID},
        "measurements": [measurement],
        "qc": qc,
    }


def flatten_observations(result: dict[str, Any]) -> list[dict[str, Any]]:
    rows = []
    patient = result.get("patient") or {}
    order = result.get("order") or {}
    specimen = result.get("specimen") or {}
    device = result.get("device") or {}
    cartridge = result.get("cartridge") or {}
    qc = result.get("qc") or {}
    for measurement in result.get("measurements") or []:
        rows.append(
            {
                "result_id": result.get("resultId"),
                "timestamp": result.get("timestamp"),
                "patient_id": patient.get("id"),
                "placer_order": order.get("placerOrderNumber"),
                "filler_order": order.get("fillerOrderNumber"),
                "accession": order.get("accession"),
                "specimen_id": specimen.get("id"),
                "device_id": device.get("id"),
                "device_serial": device.get("serial"),
                "cartridge_lot": cartridge.get("lot"),
                "cartridge_ref": cartridge.get("ref"),
                "assay_code": measurement.get("assayCode"),
                "loinc": measurement.get("loinc"),
                "analyte": measurement.get("analyte"),
                "value": measurement.get("value"),
                "unit": measurement.get("unit"),
                "reference_range": measurement.get("referenceRange"),
                "flag": measurement.get("flag"),
                "status": measurement.get("status"),
                "qc_overall": qc.get("overall"),
                "qc_blocked": qc_blocks_reportable(result),
                "qc_reason": qc_failure_reason(result) if qc_blocks_reportable(result) else "",
                "quality": measurement.get("quality"),
                "ratio": measurement.get("ratio"),
                "interpretation_status": measurement.get("interpretationStatus"),
                "status_code": measurement.get("statusCode"),
            }
        )
    return rows


def render_csv(result: dict[str, Any]) -> str:
    rows = flatten_observations(result)
    output = io.StringIO()
    fieldnames = list(rows[0].keys()) if rows else [
        "result_id",
        "timestamp",
        "patient_id",
        "assay_code",
        "value",
        "unit",
        "status",
    ]
    writer = csv.DictWriter(output, fieldnames=fieldnames, lineterminator="\n")
    writer.writeheader()
    for row in rows:
        writer.writerow({key: csv_text(value) for key, value in row.items()})
    return output.getvalue()


def render_hl7(result: dict[str, Any], *,
               sending_app: str = "POLARIS_ONE",
               sending_facility: str = "POLARIS",
               receiving_app: str = "LIMS",
               receiving_facility: str = "LAB",
               message_control_id: str | None = None,
               generated_at: str | None = None) -> str:
    patient = result.get("patient") or {}
    order = result.get("order") or {}
    specimen = result.get("specimen") or {}
    device = result.get("device") or {}
    panel = result.get("panel") or {}
    ts = hl7_ts(generated_at or result.get("timestamp"))
    msg_id = message_control_id or safe_id(result.get("resultId"), f"PO-{ts}")
    placer = order.get("placerOrderNumber") or result.get("resultId") or ""
    filler = order.get("fillerOrderNumber") or result.get("resultId") or ""
    accession = order.get("accession") or ""
    patient_name = "^".join(
        [
            hl7_escape(patient.get("family")),
            hl7_escape(patient.get("given")),
        ]
    )
    patient_id = hl7_escape(patient.get("id"))
    birth = str(patient.get("birthDate") or "").replace("-", "")
    sex = hl7_escape(patient.get("sex"))
    panel_code = panel.get("code") or DEFAULT_PANEL_CODE
    panel_name = panel.get("name") or DEFAULT_PANEL_NAME
    qc_blocked = qc_blocks_reportable(result)
    qc_reason = qc_failure_reason(result) if qc_blocked else ""

    lines = [
        "|".join(
            [
                "MSH",
                "^~\\&",
                hl7_escape(sending_app),
                hl7_escape(sending_facility),
                hl7_escape(receiving_app),
                hl7_escape(receiving_facility),
                ts,
                "",
                "ORU^R01",
                hl7_escape(msg_id),
                "P",
                "2.5.1",
            ]
        ),
        "|".join(["PID", "1", "", patient_id, "", patient_name, "", birth, sex]),
        "|".join(
            [
                "ORC",
                "RE",
                hl7_escape(placer),
                hl7_escape(filler),
                "",
                "CM",
            ]
        ),
        "|".join(
            [
                "OBR",
                "1",
                hl7_escape(placer),
                hl7_escape(filler),
                f"{hl7_escape(panel_code)}^{hl7_escape(panel_name)}^99POLARIS",
                "",
                hl7_ts(result.get("timestamp")),
                "",
                "",
                "",
                "",
                "",
                "",
                "",
                hl7_escape(specimen.get("type")),
                "",
                "",
                "",
                hl7_escape(accession),
                "",
                "",
                "",
                "",
                "X" if qc_blocked else "F",
            ]
        ),
    ]
    if qc_blocked:
        lines.append("|".join(["NTE", "1", "L", hl7_escape(qc_reason)]))

    for index, measurement in enumerate(result.get("measurements") or [], 1):
        value_type = "NM" if isinstance(measurement.get("value"), (int, float)) else "ST"
        obs_id = measurement.get("loinc") or measurement.get("assayCode") or f"OBS{index}"
        obs_name = measurement.get("analyte") or measurement.get("assayCode") or "Observation"
        status = "X" if qc_blocked else ("F" if measurement.get("status", "final") == "final" else "P")
        lines.append(
            "|".join(
                [
                    "OBX",
                    str(index),
                    value_type,
                    f"{hl7_escape(obs_id)}^{hl7_escape(obs_name)}^LN",
                    "",
                    "" if qc_blocked else hl7_escape(measurement.get("value")),
                    hl7_escape(measurement.get("unit")),
                    hl7_escape(measurement.get("referenceRange")),
                    hl7_escape(measurement.get("flag")),
                    "",
                    "",
                    status,
                    "",
                    "",
                    hl7_ts(result.get("timestamp")),
                    "",
                    "",
                    hl7_escape(device.get("serial") or device.get("id")),
                ]
            )
        )
    return "\r".join(lines) + "\r"


def fhir_reference(resource_type: str, id_: str) -> dict[str, str]:
    return {"reference": f"{resource_type}/{id_}"}


def render_fhir(result: dict[str, Any]) -> dict[str, Any]:
    patient = result.get("patient") or {}
    order = result.get("order") or {}
    specimen = result.get("specimen") or {}
    device = result.get("device") or {}
    panel = result.get("panel") or {}

    result_id = safe_id(result.get("resultId"), "result")
    patient_id = safe_id(patient.get("id"), "patient-unknown")
    device_id = safe_id(device.get("id") or device.get("serial"), DEFAULT_DEVICE_ID)
    specimen_id = safe_id(specimen.get("id"), "specimen-unknown")
    report_id = f"dr-{result_id}"
    qc_blocked = qc_blocks_reportable(result)
    qc_reason = qc_failure_reason(result) if qc_blocked else ""

    entries: list[dict[str, Any]] = []
    patient_resource = {
        "resourceType": "Patient",
        "id": patient_id,
        "identifier": [{"value": patient.get("id", "")}],
        "name": [{"family": patient.get("family", ""), "given": [patient.get("given", "")]}],
    }
    if patient.get("birthDate"):
        patient_resource["birthDate"] = patient.get("birthDate")
    if patient.get("sex"):
        patient_resource["gender"] = {"M": "male", "F": "female"}.get(str(patient.get("sex")).upper(), "unknown")
    entries.append({"resource": patient_resource})

    entries.append(
        {
            "resource": {
                "resourceType": "Device",
                "id": device_id,
                "deviceName": [{"name": device.get("model", "Polaris One"), "type": "manufacturer-name"}],
                "serialNumber": device.get("serial", ""),
                "version": [{"value": device.get("softwareVersion", "")}],
            }
        }
    )

    entries.append(
        {
            "resource": {
                "resourceType": "Specimen",
                "id": specimen_id,
                "identifier": [{"value": specimen.get("id", "")}],
                "type": {"text": specimen.get("type", "")},
                "subject": fhir_reference("Patient", patient_id),
            }
        }
    )

    observation_refs = []
    for index, measurement in enumerate(result.get("measurements") or [], 1):
        obs_id = safe_id(measurement.get("id"), f"obs-{index}")
        observation_refs.append(fhir_reference("Observation", obs_id))
        obs: dict[str, Any] = {
            "resourceType": "Observation",
            "id": obs_id,
            "status": "cancelled" if qc_blocked else (
                "final" if measurement.get("status", "final") == "final" else "preliminary"
            ),
            "code": {
                "coding": [
                    {
                        "system": "http://loinc.org",
                        "code": measurement.get("loinc", ""),
                        "display": measurement.get("analyte", ""),
                    }
                ],
                "text": measurement.get("analyte") or measurement.get("assayCode", ""),
            },
            "subject": fhir_reference("Patient", patient_id),
            "specimen": fhir_reference("Specimen", specimen_id),
            "device": fhir_reference("Device", device_id),
            "effectiveDateTime": result.get("timestamp"),
        }
        if qc_blocked:
            obs["dataAbsentReason"] = {
                "coding": [
                    {
                        "system": "http://terminology.hl7.org/CodeSystem/data-absent-reason",
                        "code": "not-performed",
                        "display": "Not Performed",
                    }
                ],
                "text": qc_reason,
            }
            obs["note"] = [{"text": qc_reason}]
        elif isinstance(measurement.get("value"), (int, float)):
            obs["valueQuantity"] = {
                "value": measurement.get("value"),
                "unit": measurement.get("unit", ""),
                "system": "http://unitsofmeasure.org",
                "code": measurement.get("unit", ""),
            }
        elif measurement.get("value") is not None:
            obs["valueString"] = str(measurement.get("value"))
        if measurement.get("flag"):
            obs["interpretation"] = [{"coding": [{"system": "http://terminology.hl7.org/CodeSystem/v3-ObservationInterpretation", "code": measurement.get("flag")}]}]
        if measurement.get("referenceRange"):
            obs["referenceRange"] = [{"text": measurement.get("referenceRange")}]
        entries.append({"resource": obs})

    report = {
        "resourceType": "DiagnosticReport",
        "id": report_id,
        "status": "cancelled" if qc_blocked else "final",
        "code": {
            "coding": [
                {
                    "system": "urn:polaris-one:panel",
                    "code": panel.get("code", DEFAULT_PANEL_CODE),
                    "display": panel.get("name", DEFAULT_PANEL_NAME),
                }
            ],
            "text": panel.get("name", DEFAULT_PANEL_NAME),
        },
        "subject": fhir_reference("Patient", patient_id),
        "specimen": [fhir_reference("Specimen", specimen_id)],
        "effectiveDateTime": result.get("timestamp"),
        "issued": result.get("timestamp"),
        "performer": [fhir_reference("Device", device_id)],
        "result": observation_refs,
        "identifier": [
            {"system": "urn:polaris-one:result", "value": result.get("resultId", "")},
            {"system": "urn:polaris-one:accession", "value": order.get("accession", "")},
        ],
    }
    if qc_blocked:
        report["conclusion"] = f"Result not reportable: {qc_reason}"
    entries.append({"resource": report})
    return {"resourceType": "Bundle", "type": "collection", "entry": entries}


def render_json(result: dict[str, Any]) -> str:
    return json.dumps(result, indent=2, sort_keys=True) + "\n"


def render_output(result: dict[str, Any], fmt: str, args: argparse.Namespace) -> str:
    result = prepare_result_for_export(result, getattr(args, "qc_policy", "reject"))
    if fmt == "json":
        return render_json(result)
    if fmt == "csv":
        return render_csv(result)
    if fmt == "hl7":
        return render_hl7(
            result,
            sending_app=args.sending_app,
            sending_facility=args.sending_facility,
            receiving_app=args.receiving_app,
            receiving_facility=args.receiving_facility,
            message_control_id=args.message_control_id,
            generated_at=args.generated_at,
        )
    if fmt == "fhir":
        return json.dumps(render_fhir(result), indent=2, sort_keys=True) + "\n"
    raise ValueError(f"unsupported format {fmt}")


def load_input(path: str | None, sample: bool) -> dict[str, Any]:
    if sample:
        return dict(SAMPLE_RESULT)
    if path:
        return json.loads(Path(path).read_text(encoding="utf-8"))
    if not sys.stdin.isatty():
        return json.load(sys.stdin)
    raise SystemExit("Provide --input, --sample, or JSON on stdin")


def output_filename(result: dict[str, Any], fmt: str) -> str:
    ext = {"json": "json", "csv": "csv", "hl7": "hl7", "fhir": "fhir.json"}[fmt]
    return f"{safe_id(result.get('resultId'), 'polaris-result')}.{ext}"


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", help="Normalized Phoenix result JSON file; stdin also accepted")
    parser.add_argument("--sample", action="store_true", help="Use a built-in synthetic example")
    parser.add_argument("--format", choices=["json", "csv", "hl7", "fhir", "all"], default="hl7")
    parser.add_argument("--out-dir", help="Write output file(s) to this directory")
    parser.add_argument("--sending-app", default="POLARIS_ONE")
    parser.add_argument("--sending-facility", default="POLARIS")
    parser.add_argument("--receiving-app", default="LIMS")
    parser.add_argument("--receiving-facility", default="LAB")
    parser.add_argument("--message-control-id")
    parser.add_argument("--generated-at", help="Override message generation timestamp")
    parser.add_argument(
        "--qc-policy",
        choices=["reject", "export-invalid"],
        default="reject",
        help="reject blocks QC-failed export; export-invalid emits rejected/cancelled records",
    )
    args = parser.parse_args(argv)

    result = normalize_result(load_input(args.input, args.sample))
    formats = ["json", "csv", "hl7", "fhir"] if args.format == "all" else [args.format]

    try:
        if args.out_dir:
            out_dir = Path(args.out_dir)
            out_dir.mkdir(parents=True, exist_ok=True)
            for fmt in formats:
                path = out_dir / output_filename(result, fmt)
                path.write_text(render_output(result, fmt, args), encoding="utf-8", newline="")
                print(path)
            return 0

        if len(formats) > 1:
            for fmt in formats:
                print(f"--- {fmt} ---")
                print(render_output(result, fmt, args), end="" if fmt == "hl7" else "")
                if fmt == "hl7":
                    print()
            return 0

        sys.stdout.write(render_output(result, formats[0], args))
        return 0
    except QCExportBlocked as exc:
        print(str(exc), file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
