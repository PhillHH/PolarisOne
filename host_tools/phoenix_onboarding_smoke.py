#!/usr/bin/env python3
"""Build an end-to-end cartridge-onboarding bring-up command plan.

The plan stitches together the clean-room reader seams without contacting a
reader: barcode decode -> preflight miss -> metadata import -> preflight ready.
It is a host-side dry run for bench work and deliberately carries no patient
fields.
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass
from datetime import date
from pathlib import Path
from typing import Any

import phoenix_metadata_resolver as metadata_resolver


@dataclass(frozen=True)
class OnboardingInput:
    identity_payload: str
    test_name: str
    metadata_sources: tuple[Path, ...]
    current_date: date | None = None
    expected: str = "patient"
    req_prefix: str = "onboard"
    confidence_pct: int = 92
    min_confidence_pct: int = 60
    symbology: str = "datamatrix"
    source: str = "camera_roi"


def envelope(req_id: str, method: str, params: dict[str, Any] | None = None) -> dict[str, Any]:
    return {
        "reqId": req_id,
        "method": method,
        "params": params or {},
    }


def current_date_params(current: date | None) -> dict[str, Any]:
    if not current:
        return {}
    return {
        "currentYear": current.year,
        "currentMonth": current.month,
        "currentDay": current.day,
    }


def decode_step(inp: OnboardingInput) -> dict[str, Any]:
    return {
        "name": "decode_cartridge_identity",
        "send": envelope(
            f"{inp.req_prefix}-decode",
            "phx_barcode_decode",
            {
                "purpose": "cartridge",
                "payload": inp.identity_payload,
                "symbology": inp.symbology,
                "confidencePct": inp.confidence_pct,
                "minConfidencePct": inp.min_confidence_pct,
                "source": inp.source,
                "patientData": False,
            },
        ),
        "expected": {
            "status": "accepted",
            "selectedRole": "cartridge",
            "patientData": False,
        },
    }


def preflight_step(inp: OnboardingInput, suffix: str, expected_decision: str) -> dict[str, Any]:
    params = {
        "identityPayload": inp.identity_payload,
        "testName": inp.test_name,
        "expected": inp.expected,
        "patientData": False,
    }
    params.update(current_date_params(inp.current_date))
    return {
        "name": f"cartridge_preflight_{suffix}",
        "send": envelope(
            f"{inp.req_prefix}-preflight-{suffix}",
            "phx_cartridge_preflight",
            params,
        ),
        "expected": {
            "decision": expected_decision,
            "patientData": False,
        },
    }


def resolver_request(inp: OnboardingInput) -> metadata_resolver.ResolveRequest:
    fields = metadata_resolver.parse_identity_payload(inp.identity_payload)
    return metadata_resolver.ResolveRequest(
        test_name=inp.test_name,
        lot=fields.get("lot", ""),
        ref=fields.get("ref", ""),
        gtin=fields.get("gtin", ""),
        identity_payload=inp.identity_payload,
        current_date=inp.current_date,
        req_id=f"{inp.req_prefix}-metadata-import",
    )


def build_plan(inp: OnboardingInput) -> dict[str, Any]:
    req = resolver_request(inp)
    candidates, invalid_sources = metadata_resolver.load_candidates(inp.metadata_sources)
    resolved = metadata_resolver.resolve_metadata(req, candidates, invalid_sources)

    steps: list[dict[str, Any]] = [
        decode_step(inp),
        preflight_step(inp, "before_import", "need_metadata_import"),
    ]
    import_envelope = resolved.get("importEnvelope")
    if import_envelope:
        steps.append({
            "name": "metadata_cache_import",
            "send": import_envelope,
            "expected": {
                "decision": "cache_hit",
                "patientData": False,
            },
        })
        steps.append(preflight_step(inp, "after_import", "ready_offline"))

    plan = {
        "tool": "phoenix_onboarding_smoke",
        "version": 1,
        "patientData": False,
        "readyForBench": bool(import_envelope),
        "metadataDecision": resolved["decision"],
        "reason": resolved["reason"],
        "stepCount": len(steps),
        "steps": steps,
    }
    metadata_resolver.ensure_no_patient_fields(plan)
    return plan


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="Build a patient-data-free cartridge-onboarding dry-run plan.",
    )
    parser.add_argument("--source", action="append", type=Path, required=True,
                        help="Metadata JSON file or directory; may be repeated")
    parser.add_argument("--identity-payload", required=True,
                        help="Decoded cartridge identity payload")
    parser.add_argument("--test-name", required=True, help="Expected test/panel name")
    parser.add_argument("--current-date", default="",
                        help="Current date YYYY-MM-DD for expiry checks")
    parser.add_argument("--expected", default="patient",
                        choices=("patient", "qc_any", "qc_colorimetric", "qc_fluorescent"),
                        help="Expected cartridge workflow type")
    parser.add_argument("--req-prefix", default="onboard",
                        help="Request id prefix for generated envelopes")
    parser.add_argument("--pretty", action="store_true", help="Pretty-print JSON")
    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    current = date.fromisoformat(args.current_date) if args.current_date else None
    inp = OnboardingInput(
        identity_payload=args.identity_payload,
        test_name=args.test_name,
        metadata_sources=tuple(args.source),
        current_date=current,
        expected=args.expected,
        req_prefix=args.req_prefix,
    )
    plan = build_plan(inp)
    print(json.dumps(plan, indent=2 if args.pretty else None, sort_keys=True))
    return 0 if plan["readyForBench"] else 2


if __name__ == "__main__":
    sys.exit(main())
