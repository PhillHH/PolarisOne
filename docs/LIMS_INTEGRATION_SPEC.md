# Polaris One LIMS Integration Specification

**Document id:** PO-LIMS-001
**Date:** 2026-05-29
**Scope:** host/gateway export of Polaris One measurement results into
laboratory information systems.

This integration is deliberately outside the reader firmware. The reader
produces deterministic measurement and QC data; the gateway adds patient/order
context and converts the result for hospital or lab systems.

---

## 1. Architecture

```mermaid
flowchart LR
    Reader["Polaris One reader firmware"] --> Host["Host USB JSON/ASCII channel"]
    Host --> Gateway["LIMS gateway / host_tools"]
    Gateway --> HL7["HL7 v2 ORU^R01"]
    Gateway --> CSV["CSV batch export"]
    Gateway --> FHIR["FHIR Bundle"]
    Gateway --> JSON["Normalized JSON archive"]
```

Responsibilities:

- Reader firmware: measurement, QC, calibration status, cartridge metadata,
  audit trail, and result identifiers.
- Gateway: patient/order/specimen context, export formatting, transport to
  LIS/LIMS, retry policy, operator workflow, and privacy controls.
- LIMS: result ingestion, review, laboratory record, downstream reporting.

The gateway must not reinterpret, grade, or diagnose the result. It only
formats and transmits the deterministic result and QC metadata.

---

## 2. Privacy And IVDR Boundary

Patient identifiers, order numbers, accession numbers, and specimen context
belong in the gateway input, not in firmware NVS. This keeps the device from
becoming a patient-data store and avoids unnecessary GDPR exposure.

The LIMS module is a reporting interface for an IVDR Class A instrument. It
must not add adaptive inference, clinical decision support, image upload for
diagnosis, or cloud concentration recalculation. Any such feature must be
reviewed separately before implementation.

---

## 3. Normalized Gateway Input

The canonical input to the exporter is JSON:

```json
{
  "resultId": "PO-RUN-0001",
  "timestamp": "2026-05-29T13:45:00Z",
  "device": {
    "id": "reader-001",
    "model": "Polaris One",
    "serial": "PO-DEV-001",
    "softwareVersion": "0.3.0"
  },
  "patient": {
    "id": "P-EXAMPLE-001",
    "family": "Example",
    "given": "Ada",
    "birthDate": "1980-01-01",
    "sex": "F"
  },
  "order": {
    "placerOrderNumber": "ORD-1001",
    "fillerOrderNumber": "RUN-1001",
    "accession": "ACC-1001"
  },
  "specimen": {
    "id": "SPEC-1001",
    "type": "whole blood",
    "collectedAt": "2026-05-29T13:40:00Z"
  },
  "cartridge": {
    "lot": "LOT26A",
    "ref": "CRP001",
    "family": "cassette",
    "detection": "colorimetric"
  },
  "qc": {
    "overall": "pass",
    "blockReportableResult": false,
    "controlDetected": true,
    "imageQualityPassed": true,
    "calibrationValid": true
  },
  "measurements": [
    {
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
      "quality": 96
    }
  ]
}
```

The exporter also accepts raw Phoenix `MEASURE_DONE` event JSON and normalizes
it into a one-observation result. Production deployments should prefer the
canonical gateway input because it carries patient/order/specimen context.

### QC Export Policy

The LIMS gateway treats device QC as a hard boundary:

- `qc.overall` values `fail`, `failed`, `invalid`, `rejected`, or `blocked`
  block normal export.
- `qc.blockReportableResult: true` also blocks normal export.
- The default CLI policy is `--qc-policy reject`, which exits with status `2`
  and does not create LIMS files.
- `--qc-policy export-invalid` is available when a receiving LIMS wants an
  explicit rejected/cancelled record. In that mode, HL7 uses cancelled result
  status and an `NTE` reason, FHIR marks `DiagnosticReport` and `Observation`
  as `cancelled` with `dataAbsentReason`, CSV carries `qc_blocked` and
  `qc_reason`, and numeric values are not reported.

This policy must remain aligned with the reader-side QC gate. A QC-failed
technical run is an instrument/QC event, not a reportable patient result.

---

## 4. Output Formats

### HL7 v2

Use ORU^R01, version 2.5.1:

- `MSH`: sender `POLARIS_ONE`, receiver `LIMS`.
- `PID`: patient identifier and demographics supplied by the gateway.
- `ORC`: order control `RE`, placer/filler order numbers.
- `OBR`: Polaris panel identifier and accession.
- `OBX`: one observation per measurement.

The first implementation writes to a file/stdout. Network transports such as
MLLP can wrap the generated HL7 message later without changing the result
mapping.

### CSV

One row per observation. CSV is intended for simple batch imports and
validation labs that do not yet expose HL7 or FHIR endpoints.

### FHIR

FHIR R4-style Bundle with:

- `Patient`
- `Device`
- `Specimen`
- one `Observation` per measurement
- one `DiagnosticReport` referencing the observations

FHIR output is JSON only; the gateway does not perform HTTP upload yet.

### Normalized JSON

Canonical archive form used for audit, replay, and debugging.

---

## 5. Tooling

Exporter:

```sh
python3 host_tools/phoenix_lims_export.py --sample --format hl7
python3 host_tools/phoenix_lims_export.py --input result.json --format all --out-dir lims_out
python3 host_tools/phoenix_lims_export.py --input result.json --format fhir
python3 host_tools/phoenix_lims_export.py --input qc_failed.json --format hl7 --qc-policy export-invalid
```

Supported formats:

- `json`
- `csv`
- `hl7`
- `fhir`
- `all`

The generated files are named from `resultId`, for example:

- `PO-RUN-0001.hl7`
- `PO-RUN-0001.csv`
- `PO-RUN-0001.fhir.json`
- `PO-RUN-0001.json`

---

## 6. Minimum Production Requirements

Before live LIMS connection:

- Confirm the exact LIMS interface contract with the lab: HL7 version,
  receiving application/facility, MLLP/TLS or file drop, acknowledgement
  handling, and resend policy.
- Map every commercial assay to a stable local code and, where available,
  LOINC.
- Add operator login/session identity in the gateway workflow.
- Include immutable audit fields: result id, device serial, firmware version,
  cartridge lot/ref, calibration id, QC status, timestamp, and export status.
- Validate with the receiving LIMS using non-clinical test orders before live
  patient data.

---

## 7. Next Firmware Support For Claude

The gateway works now with normalized input and raw `MEASURE_DONE` events. For
a stronger production path, firmware should expose a stable
`phx_result_export` envelope method that returns one complete result object:

- result id
- timestamp/RTC quality
- device serial and firmware version
- cartridge lot/ref/family/detection
- assay code/name/LOINC/unit
- concentration, flag, reference range, QC state
- calibration id/version
- audit sequence number

That method should contain no patient data.
