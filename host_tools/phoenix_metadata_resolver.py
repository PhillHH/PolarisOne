#!/usr/bin/env python3
"""Resolve local cartridge metadata into a reader import envelope.

This is a host-side bridge for the C-143/C-147 metadata-cache commands. It
searches local JSON exports/downloads, including zipped Studio project exports;
it does not contact a cloud service and it never forwards patient/order/specimen
fields to the reader.
"""

from __future__ import annotations

import argparse
import io
import json
import sys
import zipfile
import zlib
from dataclasses import dataclass
from datetime import date
from pathlib import Path
from typing import Any, Iterable


TEST_ALIASES = (
    "testName",
    "test",
    "assayName",
    "panelName",
    "analyte",
    "name",
    "metadataName",
)
LOT_ALIASES = (
    "metadataLot",
    "lot",
    "lotNumber",
    "lot_number",
    "cartridgeLot",
    "cartridge.lot",
    "metadata.lot",
)
REF_ALIASES = (
    "metadataRef",
    "ref",
    "refNumber",
    "ref_number",
    "reference",
    "catalogNumber",
    "catalogNo",
    "cartridge.ref",
    "metadata.ref",
    "metadata.refNumber",
)
GTIN_ALIASES = (
    "gtin",
    "GTIN",
    "udiGtin",
    "cartridge.gtin",
    "metadata.gtin",
)
METADATA_ID_ALIASES = (
    "metadataId",
    "metadata_id",
    "calibrationId",
    "calibration_id",
    "metadata.id",
    "id",
)
METADATA_NAME_ALIASES = (
    "metadataName",
    "metadata_name",
    "metadata.name",
    "testName",
    "test",
    "name",
)
EXPIRATION_YEAR_ALIASES = (
    "expirationYear",
    "expiration_year",
    "expiryYear",
    "expiry_year",
    "metadata.expirationYear",
    "metadata.expiration_year",
)
EXPIRATION_MONTH_ALIASES = (
    "expirationMonth",
    "expiration_month",
    "expiryMonth",
    "expiry_month",
    "metadata.expirationMonth",
    "metadata.expiration_month",
)
EXPIRATION_DATE_ALIASES = (
    "expirationDate",
    "expiration",
    "expiryDate",
    "expiry",
    "validUntil",
    "metadata.expirationDate",
    "metadata.expiryDate",
)
SUPPORTED_ALIASES = (
    "supported",
    "isSupported",
    "enabled",
    "metadata.supported",
)

PATIENT_KEY_PREFIXES = (
    "patient",
    "birth",
    "order",
    "specimen",
)

MAX_JSON_BYTES = 5_000_000
MAX_NESTED_ZIP_BYTES = 90_000_000
MAX_ZIP_DEPTH = 3


@dataclass(frozen=True)
class ResolveRequest:
    test_name: str
    lot: str
    ref: str
    gtin: str = ""
    identity_payload: str = ""
    current_date: date | None = None
    req_id: str = "metadata-import-1"


@dataclass(frozen=True)
class MetadataCandidate:
    source: str
    test_name: str
    lot: str
    ref: str
    gtin: str
    metadata_id: int
    metadata_name: str
    expiration_year: int
    expiration_month: int
    supported: bool

    def public_json(self) -> dict[str, Any]:
        return {
            "source": self.source,
            "testName": self.test_name,
            "lot": self.lot,
            "ref": self.ref,
            "gtin": self.gtin,
            "metadataId": self.metadata_id,
            "metadataName": self.metadata_name,
            "expirationYear": self.expiration_year,
            "expirationMonth": self.expiration_month,
            "supported": self.supported,
        }


def normalize_text(value: Any) -> str:
    if value is None:
        return ""
    return str(value).strip()


def comparable(value: Any) -> str:
    return " ".join(normalize_text(value).casefold().split())


def get_path(obj: dict[str, Any], path: str) -> Any:
    cur: Any = obj
    for part in path.split("."):
        if not isinstance(cur, dict) or part not in cur:
            return None
        cur = cur[part]
    return cur


def first_value(obj: dict[str, Any], aliases: Iterable[str]) -> Any:
    for alias in aliases:
        if "." in alias:
            value = get_path(obj, alias)
        else:
            value = obj.get(alias)
        if value is not None and normalize_text(value) != "":
            return value
    return None


def parse_bool(value: Any, default: bool = True) -> bool:
    if value is None:
        return default
    if isinstance(value, bool):
        return value
    if isinstance(value, (int, float)):
        return bool(value)
    text = normalize_text(value).casefold()
    if text in {"true", "1", "yes", "y", "supported", "enabled", "ok"}:
        return True
    if text in {"false", "0", "no", "n", "unsupported", "disabled", "blocked"}:
        return False
    return default


def parse_int(value: Any, default: int = 0) -> int:
    if value is None:
        return default
    if isinstance(value, bool):
        return int(value)
    if isinstance(value, int):
        return value
    text = normalize_text(value)
    if not text:
        return default
    try:
        return int(float(text))
    except ValueError:
        return default


def parse_expiration_date(value: Any) -> tuple[int, int]:
    text = normalize_text(value)
    if not text:
        return 0, 0
    for sep in ("T", " "):
        if sep in text:
            text = text.split(sep, 1)[0]
    parts = text.replace("/", "-").replace(".", "-").split("-")
    if len(parts) >= 2 and len(parts[0]) == 4:
        return parse_year(parts[0]), parse_int(parts[1])
    if len(parts) >= 2 and len(parts[-1]) == 4:
        return parse_year(parts[-1]), parse_int(parts[-2])
    return 0, 0


def parse_year(value: Any) -> int:
    year = parse_int(value)
    if 1 <= year <= 99:
        return 2000 + year
    if 2000 <= year <= 2255:
        return year
    return 0


def stable_metadata_id(test_name: str, lot: str, ref: str) -> int:
    text = f"{test_name}|{lot}|{ref}".encode("utf-8", errors="replace")
    return zlib.crc32(text) & 0x7FFFFFFF


def candidate_from_dict(obj: dict[str, Any], source: str) -> MetadataCandidate | None:
    test_name = normalize_text(first_value(obj, TEST_ALIASES))
    lot = normalize_text(first_value(obj, LOT_ALIASES))
    ref = normalize_text(first_value(obj, REF_ALIASES))
    if not test_name or not lot or not ref:
        return None

    gtin = normalize_text(first_value(obj, GTIN_ALIASES))
    metadata_id = parse_int(first_value(obj, METADATA_ID_ALIASES))
    if metadata_id <= 0:
        metadata_id = stable_metadata_id(test_name, lot, ref)

    metadata_name = normalize_text(first_value(obj, METADATA_NAME_ALIASES)) or test_name
    exp_year = parse_year(first_value(obj, EXPIRATION_YEAR_ALIASES))
    exp_month = parse_int(first_value(obj, EXPIRATION_MONTH_ALIASES))
    if not exp_year or not exp_month:
        date_year, date_month = parse_expiration_date(first_value(obj, EXPIRATION_DATE_ALIASES))
        exp_year = exp_year or date_year
        exp_month = exp_month or date_month
    if exp_month < 1 or exp_month > 12:
        exp_month = 0

    supported = parse_bool(first_value(obj, SUPPORTED_ALIASES), default=True)
    return MetadataCandidate(
        source=source,
        test_name=test_name,
        lot=lot,
        ref=ref,
        gtin=gtin,
        metadata_id=metadata_id,
        metadata_name=metadata_name,
        expiration_year=exp_year,
        expiration_month=exp_month,
        supported=supported,
    )


def project_export_candidates(data: Any, source: str) -> list[MetadataCandidate]:
    """Lift Dx Studio project-level LOT/REF onto assay names.

    Real Studio exports commonly keep LOT/REF on `projects.items.*` and the
    long analyte/test names under `cartridge.assaysItems.*`. The generic
    recursive extractor sees those records separately, so this adapter creates
    additional candidates that combine the project identity with each assay
    name. It is intentionally schema-tolerant and only emits candidates when
    the project-level record is already complete.
    """
    if not isinstance(data, dict):
        return []

    projects = get_path(data, "projects.items")
    if not isinstance(projects, dict):
        return []

    assay_names: list[str] = []
    assays = get_path(data, "cartridge.assaysItems")
    if isinstance(assays, dict):
        for assay in assays.values():
            if not isinstance(assay, dict):
                continue
            name = normalize_text(first_value(assay, TEST_ALIASES))
            if name and name not in assay_names:
                assay_names.append(name)

    out: list[MetadataCandidate] = []
    for item in projects.values():
        if not isinstance(item, dict):
            continue
        base = candidate_from_dict(item, source)
        if not base:
            continue
        names = [base.test_name]
        for name in assay_names:
            if name not in names:
                names.append(name)
        for name in names:
            metadata_id = base.metadata_id
            if name != base.test_name:
                metadata_id = stable_metadata_id(name, base.lot, base.ref)
            out.append(MetadataCandidate(
                source=source,
                test_name=name,
                lot=base.lot,
                ref=base.ref,
                gtin=base.gtin,
                metadata_id=metadata_id,
                metadata_name=name,
                expiration_year=base.expiration_year,
                expiration_month=base.expiration_month,
                supported=base.supported,
            ))
    return out


def iter_dicts(obj: Any) -> Iterable[dict[str, Any]]:
    if isinstance(obj, dict):
        yield obj
        for value in obj.values():
            yield from iter_dicts(value)
    elif isinstance(obj, list):
        for value in obj:
            yield from iter_dicts(value)


def skip_archive_member(name: str) -> bool:
    lower = name.lower()
    return (
        lower.endswith("/")
        or lower.startswith("__macosx/")
        or "/__macosx/" in lower
        or Path(name).name.startswith("._")
    )


def load_json_bytes(raw: bytes, label: str, invalid: list[str]) -> Any | None:
    if len(raw) > MAX_JSON_BYTES:
        invalid.append(f"{label}: JSON too large")
        return None
    try:
        return json.loads(raw.decode("utf-8-sig"))
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        invalid.append(f"{label}: {exc.__class__.__name__}")
        return None


def iter_zip_documents_from_handle(
    zf: zipfile.ZipFile,
    label: str,
    invalid: list[str],
    depth: int,
) -> Iterable[tuple[str, Any]]:
    for info in zf.infolist():
        name = info.filename
        if skip_archive_member(name):
            continue
        lower = name.lower()
        member_label = f"{label}::{name}"
        if lower.endswith(".json"):
            if info.file_size > MAX_JSON_BYTES:
                invalid.append(f"{member_label}: JSON too large")
                continue
            try:
                data = zf.read(info)
            except (OSError, RuntimeError, zipfile.BadZipFile) as exc:
                invalid.append(f"{member_label}: {exc.__class__.__name__}")
                continue
            obj = load_json_bytes(data, member_label, invalid)
            if obj is not None:
                yield member_label, obj
        elif lower.endswith(".zip") and depth < MAX_ZIP_DEPTH:
            if info.file_size > MAX_NESTED_ZIP_BYTES:
                invalid.append(f"{member_label}: nested ZIP too large")
                continue
            try:
                nested = zf.read(info)
                with zipfile.ZipFile(io.BytesIO(nested)) as nested_zip:
                    yield from iter_zip_documents_from_handle(
                        nested_zip,
                        member_label,
                        invalid,
                        depth + 1,
                    )
            except (OSError, RuntimeError, zipfile.BadZipFile) as exc:
                invalid.append(f"{member_label}: {exc.__class__.__name__}")


def iter_zip_documents(path: Path, invalid: list[str]) -> Iterable[tuple[str, Any]]:
    try:
        with zipfile.ZipFile(path) as zf:
            yield from iter_zip_documents_from_handle(zf, str(path), invalid, 0)
    except (OSError, RuntimeError, zipfile.BadZipFile) as exc:
        invalid.append(f"{path}: {exc.__class__.__name__}")


def iter_source_documents(paths: Iterable[Path]) -> tuple[list[tuple[str, Any]], list[str]]:
    documents: list[tuple[str, Any]] = []
    invalid: list[str] = []

    def add_file(path: Path, explicit: bool) -> None:
        suffix = path.suffix.lower()
        if suffix == ".json":
            try:
                raw = path.read_bytes()
            except OSError as exc:
                invalid.append(f"{path}: {exc.__class__.__name__}")
                return
            obj = load_json_bytes(raw, str(path), invalid)
            if obj is not None:
                documents.append((str(path), obj))
        elif suffix == ".zip":
            documents.extend(iter_zip_documents(path, invalid))
        elif explicit:
            invalid.append(f"{path}: unsupported source type")

    for path in paths:
        if not path.exists():
            invalid.append(f"{path}: not found")
            continue
        if path.is_dir():
            for item in sorted(p for p in path.rglob("*") if p.is_file()):
                if item.suffix.lower() in {".json", ".zip"}:
                    add_file(item, explicit=False)
        elif path.is_file():
            add_file(path, explicit=True)
        else:
            invalid.append(f"{path}: not a file or directory")
    return documents, invalid


def load_candidates(paths: Iterable[Path]) -> tuple[list[MetadataCandidate], list[str]]:
    documents, invalid = iter_source_documents(paths)
    candidates: list[MetadataCandidate] = []
    seen: set[tuple[str, str, str, str, int]] = set()

    def add_candidate(cand: MetadataCandidate | None) -> None:
        if not cand:
            return
        key = (
            comparable(cand.test_name),
            cand.lot,
            cand.ref,
            cand.gtin,
            cand.metadata_id,
        )
        if key in seen:
            return
        seen.add(key)
        candidates.append(cand)

    for source, data in documents:
        for cand in project_export_candidates(data, source):
            add_candidate(cand)
        for obj in iter_dicts(data):
            add_candidate(candidate_from_dict(obj, source))
    return candidates, invalid


def parse_identity_payload(payload: str) -> dict[str, str]:
    out: dict[str, str] = {}
    for chunk in normalize_text(payload).split(";"):
        if "=" not in chunk:
            continue
        key, value = chunk.split("=", 1)
        out[key.strip().casefold()] = value.strip()
    return out


def request_from_args(args: argparse.Namespace) -> ResolveRequest:
    payload = normalize_text(args.identity_payload)
    fields = parse_identity_payload(payload)
    lot = normalize_text(args.lot) or fields.get("lot", "")
    ref = normalize_text(args.ref) or fields.get("ref", "")
    gtin = normalize_text(args.gtin) or fields.get("gtin", "")
    current = date.fromisoformat(args.current_date) if args.current_date else None
    return ResolveRequest(
        test_name=normalize_text(args.test_name),
        lot=lot,
        ref=ref,
        gtin=gtin,
        identity_payload=payload,
        current_date=current,
        req_id=normalize_text(args.req_id) or "metadata-import-1",
    )


def identity_payload_for(req: ResolveRequest) -> str:
    if req.identity_payload:
        return req.identity_payload
    parts = ["role=cartridge"]
    if req.gtin:
        parts.append(f"gtin={req.gtin}")
    parts.append(f"lot={req.lot}")
    parts.append(f"ref={req.ref}")
    return ";".join(parts)


def is_expired(candidate: MetadataCandidate, current: date | None) -> bool:
    if current is None:
        return False
    if candidate.expiration_year <= 0 or candidate.expiration_month <= 0:
        return False
    if current.year > candidate.expiration_year:
        return True
    if current.year < candidate.expiration_year:
        return False
    return current.month > candidate.expiration_month


def gtin_compatible(req: ResolveRequest, candidate: MetadataCandidate) -> bool:
    if not req.gtin or not candidate.gtin:
        return True
    return req.gtin == candidate.gtin


def build_import_envelope(req: ResolveRequest, candidate: MetadataCandidate) -> dict[str, Any]:
    params: dict[str, Any] = {
        "identityPayload": identity_payload_for(req),
        "testName": req.test_name,
        "metadataLot": candidate.lot,
        "metadataRef": candidate.ref,
        "metadataName": candidate.metadata_name,
        "metadataId": candidate.metadata_id,
        "expirationYear": candidate.expiration_year,
        "expirationMonth": candidate.expiration_month,
        "supported": candidate.supported,
        "patientData": False,
    }
    if req.gtin:
        params["gtin"] = req.gtin
    if req.current_date:
        params["currentYear"] = req.current_date.year
        params["currentMonth"] = req.current_date.month
        params["currentDay"] = req.current_date.day
    return {
        "reqId": req.req_id,
        "method": "phx_metadata_cache_import",
        "params": params,
    }


def resolve_metadata(
    req: ResolveRequest,
    candidates: list[MetadataCandidate],
    invalid_sources: list[str] | None = None,
) -> dict[str, Any]:
    invalid_sources = invalid_sources or []
    same_test = [c for c in candidates if comparable(c.test_name) == comparable(req.test_name)]
    exact = [
        c for c in same_test
        if c.lot == req.lot and c.ref == req.ref and gtin_compatible(req, c)
    ]

    decision = "not_found"
    reason = "no metadata source matched the requested test"
    match: MetadataCandidate | None = None

    if not candidates and invalid_sources:
        decision = "invalid_source"
        reason = "no readable metadata source produced candidates"
    elif exact:
        match = exact[0]
        if not match.supported:
            decision = "unsupported"
            reason = "metadata marks this test as unsupported"
        elif is_expired(match, req.current_date):
            decision = "expired"
            reason = "metadata is expired for the supplied current date"
        else:
            decision = "ready_import"
            reason = "metadata matched LOT/REF/test and can be imported"
    elif same_test:
        decision = "mismatch"
        reason = "metadata was found for the test, but LOT/REF/GTIN did not match"

    result: dict[str, Any] = {
        "tool": "phoenix_metadata_resolver",
        "version": 1,
        "patientData": False,
        "decision": decision,
        "reason": reason,
        "request": {
            "testName": req.test_name,
            "lot": req.lot,
            "ref": req.ref,
            "gtin": req.gtin,
        },
        "sourceSummary": {
            "validCandidates": len(candidates),
            "invalidSources": len(invalid_sources),
            "sameTestCandidates": len(same_test),
            "exactCandidates": len(exact),
        },
        "invalidSources": invalid_sources,
        "match": match.public_json() if match else None,
        "importEnvelope": None,
    }
    if decision == "ready_import" and match:
        result["importEnvelope"] = build_import_envelope(req, match)
    return result


def ensure_no_patient_fields(obj: Any) -> None:
    if isinstance(obj, dict):
        for key, value in obj.items():
            folded = str(key).casefold()
            if any(folded.startswith(prefix) for prefix in PATIENT_KEY_PREFIXES):
                if key != "patientData":
                    raise ValueError(f"patient field leaked into resolver output: {key}")
            ensure_no_patient_fields(value)
    elif isinstance(obj, list):
        for value in obj:
            ensure_no_patient_fields(value)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Resolve local cartridge metadata and build phx_metadata_cache_import JSON.",
    )
    parser.add_argument("--source", action="append", type=Path, required=True,
                        help="JSON/ZIP file or directory to scan; may be repeated")
    parser.add_argument("--identity-payload", default="",
                        help="Decoded cartridge identity payload")
    parser.add_argument("--lot", default="", help="Cartridge LOT when no identity payload is used")
    parser.add_argument("--ref", default="", help="Cartridge REF when no identity payload is used")
    parser.add_argument("--gtin", default="", help="Optional GTIN to match")
    parser.add_argument("--test-name", required=True, help="Test/panel name to resolve")
    parser.add_argument("--current-date", default="",
                        help="Current date YYYY-MM-DD for expiry checks")
    parser.add_argument("--req-id", default="metadata-import-1",
                        help="Request id used in the generated import envelope")
    parser.add_argument("--format", choices=("decision", "envelope"), default="decision",
                        help="Print full resolver decision or only the import envelope")
    parser.add_argument("--pretty", action="store_true", help="Pretty-print JSON")
    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    req = request_from_args(args)
    if not req.test_name or not req.lot or not req.ref:
        parser.error("test-name plus identity-payload or lot/ref are required")

    candidates, invalid_sources = load_candidates(args.source)
    result = resolve_metadata(req, candidates, invalid_sources)
    ensure_no_patient_fields(result)

    out: dict[str, Any] | None
    if args.format == "envelope":
        out = result.get("importEnvelope")
        if out is None:
            out = {
                "patientData": False,
                "decision": result["decision"],
                "reason": result["reason"],
            }
    else:
        out = result

    text = json.dumps(out, indent=2 if args.pretty else None, sort_keys=True)
    print(text)
    return 0 if result["decision"] == "ready_import" else 2


if __name__ == "__main__":
    sys.exit(main())
