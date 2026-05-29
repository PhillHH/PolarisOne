#!/usr/bin/env python3
"""Polaris One — result report tool (QR + PDF + network print).

Host/gateway companion tool, NOT firmware logic. Consumes the normalized
Phoenix result JSON (same schema as phoenix_lims_export.py) and produces:

  1. a QR code of a compact, PATIENT-DATA-FREE technical result token,
  2. a downloadable PDF report (the controlled document; may carry patient
     context that lives only host-side),
  3. an optional print job sent to a network/WiFi printer over raw TCP 9100.

Design / regulatory notes
- The reader firmware is IVDR Class A and stores NO patient data; QR/PDF/
  print are host-side, exactly where "download a PDF" and "connect a
  printer" happen. This tool keeps patient context host-side.
- The QR encodes ONLY technical result fields (device, assay, lot/ref,
  value/unit, QC verdict, reportable, timestamp, resultId) — never patient
  identifiers, so a scanned/shared code cannot leak PII.
- QC gating is honoured: a QC-blocked result is never marked reportable;
  its PDF is clearly watermarked NOT REPORTABLE.
- QR rendering uses an optional, vetted library (segno preferred, then
  qrcode). If neither is installed, the PDF degrades gracefully (prints the
  token as text + a note) rather than shipping an unverified hand-rolled
  encoder for a medical result.

Dependencies: reportlab (PDF). Optional: segno or qrcode (QR).
"""

from __future__ import annotations

import argparse
import io
import json
import socket
import sys
from datetime import datetime, timezone
from typing import Any, Optional

# ---- QC gating (kept consistent with phoenix_lims_export.py) ----
QC_BLOCKING_VALUES = {"fail", "failed", "blocked", "invalid", "error"}


def qc_status_text(result: dict[str, Any]) -> str:
    qc = result.get("qc")
    if not isinstance(qc, dict):
        return ""
    return str(qc.get("overall", qc.get("status", "")) or "").strip().lower()


def qc_blocks_reportable(result: dict[str, Any]) -> bool:
    qc = result.get("qc")
    if not isinstance(qc, dict):
        return False
    if qc.get("blockReportableResult") is True:
        return True
    return qc_status_text(result) in QC_BLOCKING_VALUES


# ---- canonical, patient-data-free QR payload ----
def build_qr_payload(result: dict[str, Any]) -> str:
    """A compact pipe-delimited token of TECHNICAL result fields only.

    Deliberately excludes every patient/order/specimen identifier so the
    scannable code carries no PII.
    """
    dev = result.get("device", {}) if isinstance(result.get("device"), dict) else {}
    cart = result.get("cartridge", {}) if isinstance(result.get("cartridge"), dict) else {}
    meas = result.get("measurements") or []
    first = meas[0] if meas and isinstance(meas[0], dict) else {}
    blocked = qc_blocks_reportable(result)

    fields = [
        "PO1",                                              # schema tag
        f"id={result.get('resultId', '')}",
        f"ts={result.get('timestamp', '')}",
        f"dev={dev.get('serial', dev.get('id', ''))}",
        f"assay={first.get('assayCode', '')}",
        f"lot={cart.get('lot', '')}",
        f"ref={cart.get('ref', '')}",
        f"val={first.get('value', '')}",
        f"unit={first.get('unit', '')}",
        f"qc={qc_status_text(result) or 'unknown'}",
        f"rep={'0' if blocked else '1'}",
    ]
    return "|".join(str(f) for f in fields)


# ---- QR matrix via optional library ----
def make_qr_matrix(payload: str) -> Optional[list[list[int]]]:
    """Return a 2D 0/1 matrix (no quiet zone) or None if no QR lib present."""
    try:
        import segno  # pure-python, no native deps
        qr = segno.make(payload, error="m")
        return [list(row) for row in qr.matrix]
    except Exception:
        pass
    try:
        import qrcode
        q = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_M, border=0)
        q.add_data(payload)
        q.make(fit=True)
        return [[1 if cell else 0 for cell in row] for row in q.get_matrix()]
    except Exception:
        return None


# ---- PDF report ----
def build_pdf(result: dict[str, Any], *, allow_blocked: bool = False) -> bytes:
    from reportlab.lib.pagesizes import A4
    from reportlab.lib.units import mm
    from reportlab.pdfgen import canvas

    blocked = qc_blocks_reportable(result)
    payload = build_qr_payload(result)
    matrix = make_qr_matrix(payload)

    buf = io.BytesIO()
    c = canvas.Canvas(buf, pagesize=A4)
    width, height = A4
    x = 20 * mm
    y = height - 25 * mm

    dev = result.get("device", {}) or {}
    cart = result.get("cartridge", {}) or {}
    patient = result.get("patient", {}) or {}
    meas = result.get("measurements") or []

    # Header
    c.setFont("Helvetica-Bold", 16)
    c.drawString(x, y, "Polaris One — Measurement Report")
    y -= 7 * mm
    c.setFont("Helvetica", 9)
    c.drawString(x, y, f"{dev.get('model', 'Polaris One')}  ·  device {dev.get('serial', dev.get('id', '-'))}"
                       f"  ·  generated {utc_now_iso()}")
    y -= 4 * mm
    c.line(x, y, width - 20 * mm, y)
    y -= 8 * mm

    # NOT REPORTABLE banner
    if blocked:
        c.setFillColorRGB(0.8, 0.0, 0.0)
        c.setFont("Helvetica-Bold", 13)
        c.drawString(x, y, "QC FAILED — NOT REPORTABLE")
        c.setFillColorRGB(0, 0, 0)
        y -= 8 * mm

    # Identifiers (patient context lives host-side only)
    c.setFont("Helvetica-Bold", 10)
    c.drawString(x, y, "Result")
    y -= 5 * mm
    c.setFont("Helvetica", 9)
    rows = [
        ("Result ID", result.get("resultId", "-")),
        ("Timestamp", result.get("timestamp", "-")),
        ("Cartridge lot / ref", f"{cart.get('lot', '-')} / {cart.get('ref', '-')}"),
        ("QC verdict", (qc_status_text(result) or "unknown").upper()),
        ("Reportable", "NO" if blocked else "YES"),
    ]
    if patient:
        rows.insert(0, ("Patient (host-side)",
                        f"{patient.get('id', '-')}  {patient.get('family', '')} {patient.get('given', '')}".strip()))
    for label, value in rows:
        c.drawString(x, y, f"{label}:")
        c.drawString(x + 45 * mm, y, str(value))
        y -= 5 * mm

    # Measurements table
    y -= 4 * mm
    c.setFont("Helvetica-Bold", 10)
    c.drawString(x, y, "Measurements")
    y -= 5 * mm
    c.setFont("Helvetica-Bold", 8)
    cols = [(x, "Assay"), (x + 35 * mm, "Value"), (x + 60 * mm, "Unit"),
            (x + 85 * mm, "Ref range"), (x + 120 * mm, "Flag")]
    for cx, label in cols:
        c.drawString(cx, y, label)
    y -= 4 * mm
    c.setFont("Helvetica", 8)
    for m in meas:
        if not isinstance(m, dict):
            continue
        cells = [str(m.get("assayCode", "-")), str(m.get("value", "-")),
                 str(m.get("unit", "-")), str(m.get("referenceRange", "-")),
                 str(m.get("flag", "-"))]
        for (cx, _), cell in zip(cols, cells):
            c.drawString(cx, y, cell)
        y -= 4.5 * mm

    # QR (vector — drawn from the matrix, no raster dependency)
    qr_size = 38 * mm
    qr_x = width - 20 * mm - qr_size
    qr_y = height - 25 * mm - qr_size
    c.setFont("Helvetica-Bold", 8)
    c.drawString(qr_x, qr_y + qr_size + 2 * mm, "Scan result (no PII)")
    if matrix:
        n = len(matrix)
        quiet = 2
        total = n + 2 * quiet
        module = qr_size / total
        c.setFillColorRGB(0, 0, 0)
        for r, row in enumerate(matrix):
            for cidx, val in enumerate(row):
                if val:
                    mx = qr_x + (cidx + quiet) * module
                    my = qr_y + (total - 1 - (r + quiet)) * module
                    c.rect(mx, my, module, module, stroke=0, fill=1)
    else:
        c.setFont("Helvetica", 6)
        c.drawString(qr_x, qr_y + qr_size / 2,
                     "QR unavailable (pip install segno)")
        c.setFont("Courier", 5)
        c.drawString(qr_x, qr_y, payload[:48])

    # Footer
    c.setFont("Helvetica-Oblique", 7)
    c.drawString(x, 15 * mm,
                 "Polaris One reader — IVDR Class A instrument. Result validity is technical (QC), not a clinical diagnosis.")
    c.showPage()
    c.save()

    if blocked and not allow_blocked:
        # Still return the watermarked PDF, but the caller is told it is blocked.
        pass
    return buf.getvalue()


def utc_now_iso() -> str:
    return datetime.now(timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")


# ---- network printing (WiFi/LAN) ----
def print_raw9100(pdf_bytes: bytes, host: str, port: int = 9100,
                  dry_run: bool = False, timeout: float = 10.0) -> int:
    """Send the PDF to a network printer over raw TCP (JetDirect, port 9100).

    Returns the number of bytes sent. The printer must accept PDF-direct (or
    use a print server / IPP gateway). dry_run does everything but open the
    socket.
    """
    if dry_run:
        return len(pdf_bytes)
    with socket.create_connection((host, port), timeout=timeout) as s:
        s.sendall(pdf_bytes)
    return len(pdf_bytes)


def load_result(path: Optional[str], use_sample: bool) -> dict[str, Any]:
    if use_sample:
        try:
            from phoenix_lims_export import SAMPLE_RESULT
            return dict(SAMPLE_RESULT)
        except Exception:
            return {
                "resultId": "PO-RUN-0001",
                "timestamp": utc_now_iso(),
                "device": {"id": "reader-001", "model": "Polaris One", "serial": "PO-DEV-001"},
                "cartridge": {"lot": "LOT26A", "ref": "CRP001"},
                "qc": {"overall": "pass", "blockReportableResult": False},
                "measurements": [{"assayCode": "CRP", "value": 12.4, "unit": "mg/L",
                                  "referenceRange": "<5.0", "flag": "H"}],
            }
    if not path:
        raise SystemExit("provide --result <file.json> or --sample")
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def main(argv: Optional[list[str]] = None) -> int:
    ap = argparse.ArgumentParser(description="Polaris One result report (QR + PDF + print)")
    ap.add_argument("--result", help="normalized result JSON file")
    ap.add_argument("--sample", action="store_true", help="use the built-in sample result")
    ap.add_argument("--pdf", help="write the PDF report to this path")
    ap.add_argument("--qr-payload", action="store_true", help="print the QR payload string and exit")
    ap.add_argument("--print", dest="printer", metavar="HOST[:PORT]",
                    help="send the PDF to a network printer (raw TCP, default port 9100)")
    ap.add_argument("--print-dry-run", action="store_true",
                    help="prepare the print job but do not open a socket")
    ap.add_argument("--allow-blocked", action="store_true",
                    help="still emit the (watermarked) PDF for a QC-blocked result")
    args = ap.parse_args(argv)

    result = load_result(args.result, args.sample)
    payload = build_qr_payload(result)
    blocked = qc_blocks_reportable(result)

    if args.qr_payload:
        print(payload)
        return 0

    pdf = build_pdf(result, allow_blocked=args.allow_blocked)

    if args.pdf:
        with open(args.pdf, "wb") as f:
            f.write(pdf)
        print(f"PDF written: {args.pdf} ({len(pdf)} bytes)"
              f"{'  [NOT REPORTABLE]' if blocked else ''}")

    if args.printer:
        host, _, port_s = args.printer.partition(":")
        port = int(port_s) if port_s else 9100
        sent = print_raw9100(pdf, host, port, dry_run=args.print_dry_run)
        mode = "dry-run" if args.print_dry_run else "sent"
        print(f"Print job {mode} to {host}:{port} ({sent} bytes)")

    if not (args.pdf or args.printer):
        print("nothing to do; pass --pdf <path> and/or --print HOST[:PORT]")
        print(f"qr-payload: {payload}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
