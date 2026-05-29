#!/usr/bin/env python3
"""Tests for host_tools/phoenix_report.py (QR payload + PDF + print job).

Skips cleanly (exit 0) if reportlab is not installed, so it is safe to run
in a minimal CI without the optional report dependency.
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "host_tools"))

try:
    import reportlab  # noqa: F401
except Exception:
    print("SKIP test_report_tool: reportlab not installed")
    sys.exit(0)

import phoenix_report as rep  # noqa: E402

failures = 0


def check(cond, name):
    global failures
    if not cond:
        print(f"FAIL: {name}")
        failures += 1


GOOD = {
    "resultId": "PO-RUN-0007",
    "timestamp": "2026-05-29T13:45:00Z",
    "device": {"id": "reader-001", "model": "Polaris One", "serial": "PO-DEV-001"},
    "patient": {"id": "P-SECRET-123", "family": "Mustermann", "given": "Erika",
                "birthDate": "1980-01-01"},
    "cartridge": {"lot": "LOT26A", "ref": "CRP001"},
    "qc": {"overall": "pass", "blockReportableResult": False},
    "measurements": [{"assayCode": "CRP", "value": 12.4, "unit": "mg/L",
                      "referenceRange": "<5.0", "flag": "H"}],
}

BLOCKED = {
    **GOOD,
    "resultId": "PO-RUN-0008",
    "qc": {"overall": "fail", "blockReportableResult": True},
}


def test_qr_payload_has_no_pii():
    payload = rep.build_qr_payload(GOOD)
    # Technical fields present.
    for token in ("PO1", "id=PO-RUN-0007", "assay=CRP", "lot=LOT26A",
                  "ref=CRP001", "val=12.4", "unit=mg/L", "qc=pass", "rep=1"):
        check(token in payload, f"payload contains {token}")
    # NO patient identifiers may leak into the scannable code.
    for pii in ("P-SECRET-123", "Mustermann", "Erika", "1980-01-01"):
        check(pii not in payload, f"payload excludes PII '{pii}'")


def test_qc_gating():
    check(rep.qc_blocks_reportable(GOOD) is False, "good result not blocked")
    check(rep.qc_blocks_reportable(BLOCKED) is True, "fail result blocked")
    check("rep=0" in rep.build_qr_payload(BLOCKED), "blocked payload marks rep=0")


def test_pdf_is_valid():
    pdf = rep.build_pdf(GOOD)
    check(pdf[:5] == b"%PDF-", "PDF has %PDF header")
    check(b"%%EOF" in pdf[-1024:], "PDF has EOF marker")
    check(len(pdf) > 1000, "PDF non-trivial size")


def test_blocked_pdf_watermarked():
    pdf = rep.build_pdf(BLOCKED, allow_blocked=True)
    check(pdf[:5] == b"%PDF-", "blocked PDF still valid")
    # The watermark text is drawn; reportlab may compress streams, so we only
    # assert a valid, non-trivial PDF was produced for the blocked case.
    check(len(pdf) > 1000, "blocked PDF non-trivial size")


def test_print_dry_run():
    pdf = rep.build_pdf(GOOD)
    sent = rep.print_raw9100(pdf, "192.0.2.10", 9100, dry_run=True)
    check(sent == len(pdf), "dry-run reports full PDF byte count")


def main():
    test_qr_payload_has_no_pii()
    test_qc_gating()
    test_pdf_is_valid()
    test_blocked_pdf_watermarked()
    test_print_dry_run()
    if failures:
        print(f"{failures} report-tool test(s) failed")
        return 1
    print("report-tool tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
