#!/usr/bin/env python3
"""Convert Studio-style project exports into Polaris One metadata vectors.

The tool scans JSON files, ZIP files and nested ZIPs via
phoenix_metadata_resolver. It emits a patient-data-free, clean-room metadata
object that can be imported into the Polaris host/firmware test flow. Real
exports are read in place; no archive contents are extracted into the repo.
"""

from __future__ import annotations

import argparse
import base64
import json
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable

import phoenix_cartridge_smoke as smoke
import phoenix_metadata_resolver as resolver


TOOL_VERSION = 1


@dataclass(frozen=True)
class ProjectExport:
    source: str
    data: dict[str, Any]


def parse_float(value: Any, default: float = 0.0) -> float:
    if value is None or isinstance(value, bool):
        return default
    if isinstance(value, (int, float)):
        return float(value)
    text = resolver.normalize_text(value)
    if not text:
        return default
    try:
        return float(text.replace(",", "."))
    except ValueError:
        return default


def parse_bool(value: Any, default: bool = False) -> bool:
    return resolver.parse_bool(value, default=default)


def as_dict(value: Any) -> dict[str, Any]:
    return value if isinstance(value, dict) else {}


def first_nonempty(obj: dict[str, Any], aliases: Iterable[str]) -> Any:
    for alias in aliases:
        value = resolver.get_path(obj, alias) if "." in alias else obj.get(alias)
        if resolver.normalize_text(value) != "":
            return value
    return None


def is_project_export(data: Any) -> bool:
    return (
        isinstance(data, dict)
        and isinstance(data.get("cartridge"), dict)
        and isinstance(resolver.get_path(data, "projects.items"), dict)
    )


def load_project_exports(paths: Iterable[Path]) -> tuple[list[ProjectExport], list[str]]:
    documents, invalid = resolver.iter_source_documents(paths)
    exports = [
        ProjectExport(source=source, data=data)
        for source, data in documents
        if is_project_export(data)
    ]
    return exports, invalid


def project_items(data: dict[str, Any]) -> list[dict[str, Any]]:
    items = resolver.get_path(data, "projects.items")
    if not isinstance(items, dict):
        return []
    preferred = "PROJECT_TYPE_LABORATORY"
    ordered: list[dict[str, Any]] = []
    if isinstance(items.get(preferred), dict):
        ordered.append(items[preferred])
    for key, value in items.items():
        if key == preferred:
            continue
        if isinstance(value, dict):
            ordered.append(value)
    return ordered


def select_project_item(data: dict[str, Any], lot: str = "", ref: str = "") -> dict[str, Any]:
    items = project_items(data)
    if not items:
        return {}
    if lot or ref:
        for item in items:
            item_lot = resolver.normalize_text(first_nonempty(item, resolver.LOT_ALIASES))
            item_ref = resolver.normalize_text(first_nonempty(item, resolver.REF_ALIASES))
            if (not lot or item_lot == lot) and (not ref or item_ref == ref):
                return item
    return items[0]


def ordered_records(items: Any, order: Any) -> list[dict[str, Any]]:
    if isinstance(items, list):
        return [value for value in items if isinstance(value, dict)]
    if not isinstance(items, dict):
        return []

    out: list[dict[str, Any]] = []
    used: set[str] = set()
    if isinstance(order, list):
        for key in order:
            skey = str(key)
            value = items.get(skey)
            if isinstance(value, dict):
                out.append(value)
                used.add(skey)
    for key, value in items.items():
        if key in used:
            continue
        if isinstance(value, dict):
            out.append(value)
    return out


def map_cartridge_family(value: Any) -> tuple[str, str | None]:
    text = resolver.normalize_text(value).casefold().replace("-", "_").replace(" ", "_")
    if "micro" in text:
        return "microfluidic", None
    if "dry" in text or "chem" in text:
        return "dry_chemistry", None
    if "dip" in text or "strip" in text:
        return "dipstick", None
    if text in {"", "cartridge", "cassette", "lft", "lateral_flow"}:
        return "cassette", None
    return "cassette", f"unknown cartridge family {resolver.normalize_text(value)!r}; using cassette"


def map_detection_family(value: Any) -> tuple[str, str | None]:
    text = resolver.normalize_text(value).casefold().replace("-", " ")
    if "time" in text or "trf" in text:
        return "time_resolved_fluorescence", None
    if "fluo" in text or "fluor" in text:
        return "fluorescence", None
    if text in {"", "color", "colour", "colorimetric", "colourimetric", "visual"}:
        return "colorimetric", None
    return "colorimetric", f"unknown detection family {resolver.normalize_text(value)!r}; using colorimetric"


def short_year(full_year: int) -> int:
    if 2000 <= full_year <= 2255:
        return full_year - 2000
    if 1 <= full_year <= 99:
        return full_year
    return 0


def even_u8(value: float) -> int:
    if value <= 0:
        return 0
    rounded = int(round(value))
    if rounded > 255:
        rounded = 255
    if rounded % 2:
        rounded -= 1
    return max(0, min(254, rounded))


def roi_dimension_for_markers(roi_px: dict[str, Any], family: str) -> float:
    if family == "dry_chemistry":
        return max(1.0, parse_float(roi_px.get("w"), 255.0))
    return max(1.0, parse_float(roi_px.get("h"), 255.0))


def marker_from_line(line: dict[str, Any], roi_px: dict[str, Any], family: str) -> dict[str, Any]:
    coords = as_dict(line.get("coords"))
    left_px = parse_float(first_nonempty(coords, ("x", "left")), 0.0)
    width_px = parse_float(first_nonempty(coords, ("w", "width")), 0.0)
    denom = roi_dimension_for_markers(roi_px, family)
    left = even_u8((left_px / denom) * 255.0)
    size = even_u8((width_px / denom) * 255.0)
    deviation = 0 if family == "dry_chemistry" else even_u8(size * 1.5)
    return {
        "id": resolver.normalize_text(line.get("id")),
        "assay_id": resolver.normalize_text(line.get("assayId")),
        "control": parse_bool(line.get("control"), default=False),
        "left_px": left_px,
        "width_px": width_px,
        "encoded": {
            "left": left,
            "deviation": deviation,
            "size": size,
        },
    }


def coefficient_dict(value: Any) -> list[float]:
    obj = as_dict(value)
    return [
        parse_float(obj.get("A")),
        parse_float(obj.get("B")),
        parse_float(obj.get("C")),
        parse_float(obj.get("D")),
        parse_float(obj.get("G")),
    ]


def has_coefficients(values: list[float]) -> bool:
    return any(abs(value) > 0.000001 for value in values)


def selected_channel_bits(value: Any) -> int:
    text = resolver.normalize_text(value).casefold()
    if text in {"r", "red", "channel_r", "red_channel"}:
        return 1
    if text in {"g", "green", "channel_g", "green_channel"}:
        return 2
    if text in {"b", "blue", "channel_b", "blue_channel"}:
        return 3
    return 0


def algorithm_byte(assay: dict[str, Any]) -> int:
    signal = resolver.normalize_text(assay.get("signalType")).casefold()
    raw_signal = signal in {"tl", "testline", "test_line", "raw", "raw_tl"}
    channel = selected_channel_bits(assay.get("selectedChannel"))
    coeffs = coefficient_dict(assay.get("div5PLCoefficients"))
    if not has_coefficients(coeffs):
        coeffs = coefficient_dict(assay.get("test5PLCoefficients"))
    kind = 2 if has_coefficients(coeffs) else 1
    out = kind & 0x03
    out |= (channel & 0x03) << 2
    if raw_signal:
        out |= 0x80
    return out


def ranges_for_assay(assay: dict[str, Any], ranges_items: dict[str, Any]) -> list[dict[str, Any]]:
    assay_id = resolver.normalize_text(assay.get("id"))
    order = assay.get("rangesOrder")
    candidates = ordered_records(ranges_items, order)
    out: list[dict[str, Any]] = []
    for index, range_item in enumerate(candidates):
        range_assay_id = resolver.normalize_text(range_item.get("assayId"))
        if range_assay_id and assay_id and range_assay_id != assay_id:
            continue
        high = first_nonempty(range_item, ("till", "highBoundary", "high_boundary", "to", "upper"))
        low = first_nonempty(range_item, ("from", "lowBoundary", "low_boundary", "lower"))
        out.append({
            "id": resolver.normalize_text(range_item.get("id")),
            "low_boundary": parse_float(low, 0.0),
            "high_boundary": parse_float(high, 0.0),
            "result_code": resolver.parse_int(first_nonempty(range_item, ("resultCode", "result_code")), index + 1),
            "is_normal": parse_bool(range_item.get("isNormal"), default=False),
            "hide_concentration": parse_bool(
                first_nonempty(range_item, ("hideConcentration", "hide_concentration", "notExactValue")),
                default=False,
            ),
        })
    return out


def line_counts(cartridge: dict[str, Any]) -> tuple[int, int]:
    lines = ordered_records(cartridge.get("linesItems"), cartridge.get("linesOrder"))
    controls = sum(1 for line in lines if parse_bool(line.get("control"), default=False))
    return controls, max(0, len(lines) - controls)


def assay_code(assay: dict[str, Any], index: int) -> str:
    code = resolver.normalize_text(first_nonempty(assay, ("code", "loincId", "titleId", "id")))
    if not code:
        code = f"A{index + 1}"
    safe = "".join(ch for ch in code if ch.isalnum() or ch in {"-", "_"})
    return (safe or f"A{index + 1}")[:10]


def assay_name(assay: dict[str, Any], index: int) -> str:
    return resolver.normalize_text(first_nonempty(assay, ("name", "titleId", "loincId"))) or f"Assay {index + 1}"


def build_assay(
    assay: dict[str, Any],
    index: int,
    lines_by_id: dict[str, dict[str, Any]],
    test_lines_by_assay: dict[str, list[dict[str, Any]]],
    ranges_items: dict[str, Any],
    warnings: list[str] | None = None,
) -> dict[str, Any]:
    assay_id = resolver.normalize_text(assay.get("id"))
    line_id = resolver.normalize_text(assay.get("lineId"))
    test_lines: list[dict[str, Any]] = []
    if line_id and line_id in lines_by_id:
        test_lines.append(lines_by_id[line_id])
    elif line_id and warnings is not None:
        warnings.append(f"assay {assay_name(assay, index)!r} references missing lineId")
    for line in test_lines_by_assay.get(assay_id, []):
        if line not in test_lines:
            test_lines.append(line)
    if not test_lines and warnings is not None:
        warnings.append(f"assay {assay_name(assay, index)!r} has no test marker")

    coeffs = {
        "test": coefficient_dict(assay.get("test5PLCoefficients")),
        "control": coefficient_dict(assay.get("control5PLCoefficients")),
        "div": coefficient_dict(assay.get("div5PLCoefficients")),
        "test_r": coefficient_dict(assay.get("test5PLCoefficientsR")),
        "test_g": coefficient_dict(assay.get("test5PLCoefficientsG")),
        "test_b": coefficient_dict(assay.get("test5PLCoefficientsB")),
        "div_r": coefficient_dict(assay.get("div5PLCoefficientsR")),
        "div_g": coefficient_dict(assay.get("div5PLCoefficientsG")),
        "div_b": coefficient_dict(assay.get("div5PLCoefficientsB")),
    }
    return {
        "id": assay_id,
        "code": assay_code(assay, index),
        "name": assay_name(assay, index),
        "line_id": line_id,
        "loinc": resolver.normalize_text(assay.get("loincId")),
        "signal_type": resolver.normalize_text(assay.get("signalType")),
        "selected_channel": resolver.normalize_text(assay.get("selectedChannel")),
        "algorithm_byte": algorithm_byte(assay),
        "measure_unit": resolver.parse_int(assay.get("measureUnitId"), 1),
        "incubation_time": resolver.parse_int(assay.get("incubationTime"), 0),
        "coefficients": coeffs,
        "test_markers": test_lines,
        "ranges": ranges_for_assay(assay, ranges_items),
    }


def build_strip(cartridge: dict[str, Any], family: str, warnings: list[str]) -> dict[str, Any]:
    roi_px = as_dict(cartridge.get("roi"))
    roi_mm = as_dict(cartridge.get("roiMM"))
    lines = ordered_records(cartridge.get("linesItems"), cartridge.get("linesOrder"))
    line_markers = [marker_from_line(line, roi_px, family) for line in lines]
    lines_by_id = {
        marker["id"]: marker
        for marker in line_markers
        if marker.get("id")
    }
    controls = [marker for marker in line_markers if marker.get("control")]
    if not controls:
        warnings.append("project has no explicit control marker")

    test_lines_by_assay: dict[str, list[dict[str, Any]]] = {}
    unassigned_lines: list[dict[str, Any]] = []
    for marker in line_markers:
        if marker.get("control"):
            continue
        assay_id = resolver.normalize_text(marker.get("assay_id"))
        if assay_id:
            test_lines_by_assay.setdefault(assay_id, []).append(marker)
        else:
            unassigned_lines.append(marker)

    assays_src = ordered_records(cartridge.get("assaysItems"), cartridge.get("assaysOrder"))
    assay_ids = {
        resolver.normalize_text(assay.get("id"))
        for assay in assays_src
        if resolver.normalize_text(assay.get("id"))
    }
    for assay_id, markers in sorted(test_lines_by_assay.items()):
        if assay_id not in assay_ids:
            warnings.append(f"{len(markers)} test marker(s) reference an unknown assay")
    if unassigned_lines:
        warnings.append(f"{len(unassigned_lines)} test marker(s) have no assayId")

    ranges_items = as_dict(cartridge.get("rangesItems"))
    assays = [
        build_assay(assay, idx, lines_by_id, test_lines_by_assay, ranges_items, warnings)
        for idx, assay in enumerate(assays_src)
    ]
    return {
        "roi_px": {
            "x": parse_float(roi_px.get("x")),
            "y": parse_float(roi_px.get("y")),
            "w": parse_float(roi_px.get("w")),
            "h": parse_float(roi_px.get("h")),
        },
        "roi_mm": {
            "x": parse_float(roi_mm.get("x")),
            "y": parse_float(roi_mm.get("y")),
            "w": parse_float(roi_mm.get("w")),
            "h": parse_float(roi_mm.get("h")),
        },
        "threshold": resolver.parse_int(cartridge.get("threshold"), 0),
        "controls": controls,
        "assays": assays,
    }


def inventory_entry(export: ProjectExport) -> dict[str, Any]:
    project = select_project_item(export.data)
    cartridge = as_dict(export.data.get("cartridge"))
    assays = ordered_records(cartridge.get("assaysItems"), cartridge.get("assaysOrder"))
    lines = ordered_records(cartridge.get("linesItems"), cartridge.get("linesOrder"))
    control_count, test_line_count = line_counts(cartridge)
    exp_year, exp_month = resolver.parse_expiration_date(project.get("expirationDate"))
    if not exp_year:
        exp_year = resolver.parse_year(project.get("expirationYear"))
    if not exp_month:
        exp_month = resolver.parse_int(project.get("expirationMonth"))
    return {
        "source": export.source,
        "projectName": resolver.normalize_text(first_nonempty(project, ("name", "testName"))) or "project",
        "lot": resolver.normalize_text(first_nonempty(project, resolver.LOT_ALIASES)),
        "ref": resolver.normalize_text(first_nonempty(project, resolver.REF_ALIASES)),
        "expirationYear": exp_year,
        "expirationMonth": exp_month,
        "assayCount": len(assays),
        "lineCount": len(lines),
        "controlCount": control_count,
        "testLineCount": test_line_count,
        "vectorReady": len(assays) <= 8 and len(lines) <= 16 and control_count <= 8,
        "assays": [assay_name(assay, idx) for idx, assay in enumerate(assays)],
    }


def convert_project(export: ProjectExport, lot: str = "", ref: str = "") -> dict[str, Any]:
    data = export.data
    project = select_project_item(data, lot=lot, ref=ref)
    cartridge = as_dict(data.get("cartridge"))
    warnings: list[str] = []

    family, warning = map_cartridge_family(first_nonempty(project, ("cartridgeType", "typeCartridge")))
    if warning:
        warnings.append(warning)
    detection, warning = map_detection_family(project.get("detectionType"))
    if warning:
        warnings.append(warning)

    exp_year, exp_month = resolver.parse_expiration_date(project.get("expirationDate"))
    if not exp_year:
        exp_year = resolver.parse_year(first_nonempty(project, resolver.EXPIRATION_YEAR_ALIASES))
    if not exp_month:
        exp_month = resolver.parse_int(first_nonempty(project, resolver.EXPIRATION_MONTH_ALIASES))

    project_name = resolver.normalize_text(first_nonempty(project, ("name", "testName"))) or "Studio Project"
    lot_value = resolver.normalize_text(first_nonempty(project, resolver.LOT_ALIASES))
    ref_value = resolver.normalize_text(first_nonempty(project, resolver.REF_ALIASES))

    strip = build_strip(cartridge, family, warnings)
    assays = strip["assays"]

    metadata_id = resolver.stable_metadata_id(
        assays[0]["name"] if assays else project_name,
        lot_value,
        ref_value,
    )
    metadata = {
        "version": 1,
        "metadataId": metadata_id,
        "coord": {
            "x_bias": resolver.parse_int(cartridge.get("roiXBias"), 0),
            "y_bias": resolver.parse_int(cartridge.get("roiYBias"), 0),
            "scale_factor": parse_float(cartridge.get("roiScaleFactor"), 0.0),
        },
        "cartridge": {
            "name": project_name,
            "manufacturer_ref": resolver.parse_int(
                first_nonempty(project, ("manufacturerRef", "manufacturerId", "vendorId")),
                0,
            ),
            "lot": lot_value,
            "ref_number": ref_value,
            "expires": {
                "year": short_year(exp_year),
                "full_year": exp_year,
                "month": exp_month,
            },
            "cartridge_family": family,
            "detection_family": detection,
        },
        "strips": [strip],
    }
    out = {
        "tool": "phoenix_studio_export",
        "version": TOOL_VERSION,
        "patientData": False,
        "source": export.source,
        "summary": {
            "projectName": project_name,
            "lot": lot_value,
            "ref": ref_value,
            "expirationYear": exp_year,
            "expirationMonth": exp_month,
            "stripCount": 1,
            "assayCount": len(assays),
            "controlMarkerCount": len(strip["controls"]),
            "testMarkerCount": sum(len(assay["test_markers"]) for assay in assays),
            "warnings": warnings,
        },
        "metadata": metadata,
    }
    resolver.ensure_no_patient_fields(out)
    return out


def common_project_name(names: list[str]) -> str:
    clean = [name for name in names if name]
    if not clean:
        return "Studio Panel"
    prefix = clean[0]
    for name in clean[1:]:
        while prefix and not name.startswith(prefix):
            prefix = prefix[:-1]
    prefix = prefix.rstrip(" -_/")
    return prefix or clean[0]


def convert_project_set(exports: list[ProjectExport], lot: str = "",
                        ref: str = "", name: str = "") -> dict[str, Any]:
    if not exports:
        raise ValueError("at least one project export is required")
    if len(exports) > 4:
        raise ValueError("V4 vector supports at most 4 strips")

    converted = [convert_project(export, lot=lot, ref=ref) for export in exports]
    warnings: list[str] = []
    for item in converted:
        for warning in item["summary"].get("warnings", []):
            if warning not in warnings:
                warnings.append(warning)

    first_meta = converted[0]["metadata"]
    first_cart = first_meta["cartridge"]
    project_names = [item["summary"]["projectName"] for item in converted]
    project_name = name or common_project_name(project_names)
    lot_value = resolver.normalize_text(lot) or first_cart["lot"]
    ref_value = resolver.normalize_text(ref) or first_cart["ref_number"]

    strips = []
    for item in converted:
        strips.extend(item["metadata"]["strips"])
        cart = item["metadata"]["cartridge"]
        if cart["cartridge_family"] != first_cart["cartridge_family"]:
            warnings.append("combined projects use different cartridge families")
        if cart["detection_family"] != first_cart["detection_family"]:
            warnings.append("combined projects use different detection families")
        if cart["expires"] != first_cart["expires"]:
            warnings.append("combined projects use different expiration metadata")
        if item["metadata"]["coord"] != first_meta["coord"]:
            warnings.append("combined projects use different coordinate calibration")

    metadata = {
        "version": 1,
        "metadataId": resolver.stable_metadata_id(project_name, lot_value, ref_value),
        "coord": first_meta["coord"],
        "cartridge": {
            **first_cart,
            "name": project_name,
            "lot": lot_value,
            "ref_number": ref_value,
        },
        "strips": strips,
    }
    out = {
        "tool": "phoenix_studio_export",
        "version": TOOL_VERSION,
        "patientData": False,
        "source": "combined",
        "sources": [item["source"] for item in converted],
        "summary": {
            "projectName": project_name,
            "projects": project_names,
            "projectCount": len(converted),
            "lot": lot_value,
            "ref": ref_value,
            "expirationYear": first_cart["expires"]["full_year"],
            "expirationMonth": first_cart["expires"]["month"],
            "stripCount": len(strips),
            "assayCount": sum(len(strip["assays"]) for strip in strips),
            "controlMarkerCount": sum(len(strip["controls"]) for strip in strips),
            "testMarkerCount": sum(
                len(assay["test_markers"])
                for strip in strips
                for assay in strip["assays"]
            ),
            "warnings": sorted(set(warnings)),
        },
        "metadata": metadata,
    }
    resolver.ensure_no_patient_fields(out)
    return out


def smoke_marker(marker: dict[str, Any]) -> smoke.Marker:
    encoded = as_dict(marker.get("encoded"))
    return smoke.Marker(
        resolver.parse_int(encoded.get("left"), 0),
        resolver.parse_int(encoded.get("deviation"), 0),
        resolver.parse_int(encoded.get("size"), 0),
    )


def smoke_range(range_: dict[str, Any]) -> smoke.Range:
    return smoke.Range(
        high_boundary=parse_float(range_.get("high_boundary"), 0.0),
        result_code=resolver.parse_int(range_.get("result_code"), 0),
        hide_concentration=parse_bool(range_.get("hide_concentration"), default=False),
        is_normal=parse_bool(range_.get("is_normal"), default=False),
    )


def smoke_assay(assay: dict[str, Any]) -> smoke.Assay:
    coeffs = assay.get("coefficients") if isinstance(assay.get("coefficients"), dict) else {}
    chosen = coeffs.get("div") or coeffs.get("test") or [0.0, 0.0, 0.0, 0.0, 0.0]
    if not isinstance(chosen, list) or len(chosen) != 5:
        chosen = [0.0, 0.0, 0.0, 0.0, 0.0]
    return smoke.Assay(
        code=resolver.normalize_text(assay.get("code"))[:10] or "ASSAY",
        coefficients=tuple(float(value) for value in chosen),
        test_markers=tuple(smoke_marker(marker) for marker in assay.get("test_markers", [])),
        ranges=tuple(smoke_range(range_) for range_ in assay.get("ranges", [])),
        algorithm=resolver.parse_int(assay.get("algorithm_byte"), 0),
        measure_unit=resolver.parse_int(assay.get("measure_unit"), 1),
    )


def cartridge_profile_from_metadata(metadata: dict[str, Any]) -> smoke.CartridgeProfile:
    cartridge = as_dict(metadata.get("cartridge"))
    strips: list[smoke.Strip] = []
    for strip in metadata.get("strips", []):
        strip = as_dict(strip)
        roi_mm = as_dict(strip.get("roi_mm"))
        strips.append(smoke.Strip(
            controls=tuple(smoke_marker(marker) for marker in strip.get("controls", [])),
            assays=tuple(smoke_assay(assay) for assay in strip.get("assays", [])),
            roi_x_mm100=int(round(parse_float(roi_mm.get("x"), 0.0) * 100.0)),
            roi_y_mm100=int(round(parse_float(roi_mm.get("y"), 0.0) * 100.0)),
            roi_w_mm100=int(round(parse_float(roi_mm.get("w"), 0.0) * 100.0)),
            roi_h_mm100=int(round(parse_float(roi_mm.get("h"), 0.0) * 100.0)),
            threshold=resolver.parse_int(strip.get("threshold"), 0),
        ))
    if not strips:
        strips.append(smoke.Strip(controls=(), assays=()))
    return smoke.CartridgeProfile(
        metadata_id=resolver.parse_int(metadata.get("metadataId"), 0),
        name=resolver.normalize_text(cartridge.get("name"))[:20] or "Polaris",
        manufacturer_ref=resolver.parse_int(cartridge.get("manufacturer_ref"), 0),
        lot=resolver.normalize_text(cartridge.get("lot"))[:10],
        ref_number=resolver.normalize_text(cartridge.get("ref_number"))[:10],
        expiration_year=resolver.parse_int(resolver.get_path(cartridge, "expires.year"), 0),
        expiration_month=resolver.parse_int(resolver.get_path(cartridge, "expires.month"), 0),
        family=resolver.normalize_text(cartridge.get("cartridge_family")) or "cassette",
        detection=resolver.normalize_text(cartridge.get("detection_family")) or "colorimetric",
        strips=tuple(strips),
    )


def build_vector(converted: dict[str, Any]) -> dict[str, Any]:
    profile = cartridge_profile_from_metadata(as_dict(converted.get("metadata")))
    payload = smoke.encode_profile(profile)
    summary = smoke.profile_summary(profile, payload)
    out = {
        "tool": "phoenix_studio_export",
        "version": TOOL_VERSION,
        "patientData": False,
        "source": converted.get("source", ""),
        "summary": converted.get("summary", {}),
        "metadata": converted.get("metadata", {}),
        "vector": {
            "binaryVersion": smoke.PHX_CART_BINARY_VERSION,
            "bytes": len(payload),
            "crc16Xmodem": summary["crc16Xmodem"],
            "base64": base64.b64encode(payload).decode("ascii"),
            "hex": payload.hex(),
            "smokeSummary": summary,
        },
    }
    if isinstance(converted.get("sources"), list):
        out["sources"] = converted["sources"]
    return out


def project_matches(export: ProjectExport, match_test: str = "", lot: str = "", ref: str = "") -> bool:
    entry = inventory_entry(export)
    if lot and entry.get("lot") != lot:
        return False
    if ref and entry.get("ref") != ref:
        return False
    if match_test:
        needle = resolver.comparable(match_test)
        assays = [resolver.comparable(name) for name in entry.get("assays", [])]
        if needle not in assays and needle != resolver.comparable(entry.get("projectName")):
            return False
    return True


def matching_exports(exports: list[ProjectExport], match_test: str = "",
                     lot: str = "", ref: str = "") -> list[ProjectExport]:
    return [
        export for export in exports
        if project_matches(export, match_test=match_test, lot=lot, ref=ref)
    ]


def select_export(exports: list[ProjectExport], match_test: str = "",
                  lot: str = "", ref: str = "") -> ProjectExport | None:
    for export in exports:
        if project_matches(export, match_test=match_test, lot=lot, ref=ref):
            return export
    return exports[0] if exports and not (match_test or lot or ref) else None


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Inspect Studio-style project exports and emit Polaris One metadata vectors.",
    )
    parser.add_argument("--source", action="append", type=Path, required=True,
                        help="JSON/ZIP file or directory to scan; may be repeated")
    parser.add_argument("--match-test", default="", help="Optional assay/test name to select")
    parser.add_argument("--lot", default="", help="Optional project LOT selector")
    parser.add_argument("--ref", default="", help="Optional project REF selector")
    parser.add_argument("--name", default="", help="Optional output project/panel name")
    parser.add_argument("--combine-lot-ref", action="store_true",
                        help="Combine all matching LOT/REF projects into a multi-strip vector")
    parser.add_argument(
        "--format",
        choices=("inventory", "metadata", "vector"),
        default="inventory",
        help="Output project inventory, clean metadata, or metadata plus V4 binary vector",
    )
    parser.add_argument("--pretty", action="store_true", help="Pretty-print JSON")
    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    exports, invalid = load_project_exports(args.source)

    if args.format == "inventory":
        out: dict[str, Any] = {
            "tool": "phoenix_studio_export",
            "version": TOOL_VERSION,
            "patientData": False,
            "projectCount": len(exports),
            "invalidSources": invalid,
            "projects": [inventory_entry(export) for export in exports],
        }
        resolver.ensure_no_patient_fields(out)
        print(json.dumps(out, indent=2 if args.pretty else None, sort_keys=True))
        return 0 if exports else 2

    if args.combine_lot_ref:
        selected = matching_exports(exports, match_test=args.match_test, lot=args.lot, ref=args.ref)
        if not selected:
            out = {
                "tool": "phoenix_studio_export",
                "version": TOOL_VERSION,
                "patientData": False,
                "decision": "not_found",
                "reason": "no Studio projects matched the requested LOT/REF selectors",
                "invalidSources": invalid,
            }
            print(json.dumps(out, indent=2 if args.pretty else None, sort_keys=True))
            return 2
        try:
            converted_set = convert_project_set(selected, lot=args.lot, ref=args.ref, name=args.name)
        except ValueError as exc:
            out = {
                "tool": "phoenix_studio_export",
                "version": TOOL_VERSION,
                "patientData": False,
                "decision": "invalid_request",
                "reason": str(exc),
                "invalidSources": invalid,
            }
            print(json.dumps(out, indent=2 if args.pretty else None, sort_keys=True))
            return 2
        out = build_vector(converted_set) if args.format == "vector" else converted_set
        resolver.ensure_no_patient_fields(out)
        print(json.dumps(out, indent=2 if args.pretty else None, sort_keys=True))
        return 0

    export = select_export(exports, match_test=args.match_test, lot=args.lot, ref=args.ref)
    if export is None:
        out = {
            "tool": "phoenix_studio_export",
            "version": TOOL_VERSION,
            "patientData": False,
            "decision": "not_found",
            "reason": "no Studio project matched the requested selectors",
            "invalidSources": invalid,
        }
        print(json.dumps(out, indent=2 if args.pretty else None, sort_keys=True))
        return 2

    converted = convert_project(export, lot=args.lot, ref=args.ref)
    out = build_vector(converted) if args.format == "vector" else converted
    resolver.ensure_no_patient_fields(out)
    print(json.dumps(out, indent=2 if args.pretty else None, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
