# DX365 IFU + Measurement API Review

Date: 2026-05-29

Inputs reviewed:

- `/Users/adrianozuccala/Downloads/API_DOCUMENTATION (1).md`
- `/Users/adrianozuccala/Downloads/Igloo_Reader_Pro_IFU_A8_1_2_2_DE (1).pdf`

## Measurement API Findings

The API is a read-only partner-scoped file API for measurement results. The
important integration shape is:

- Bearer-token authentication.
- Device folders are listed under `/api/files`.
- Result files are listed per device folder and can be filtered with `since`
  for incremental polling.
- `/api/files/preview` returns parsed JSON content.
- Files stay permanently; the integrator tracks processed `key` or
  `lastModified` locally.
- Recommended polling interval is at least 60 seconds.

The result payload carries:

- `deviceId`
- patient fields (`patientId`, `sex`, `age`)
- Unix timestamp
- `testName`
- cartridge identifiers (`testSerialNumber`, `lotNumber`, `refNumber`)
- one or more assay records with `result`, numeric unit code, LOINC code,
  numeric interpretation code, and reference-range interpretations.

Implementation impact:

- C-141 added direct DX365 API-preview normalization to
  `host_tools/phoenix_lims_export.py`, so downloaded/previewed files can be
  converted into Polaris normalized JSON, HL7, CSV and FHIR without a separate
  script.
- C-154 added `host_tools/phoenix_metadata_resolver.py`, a patient-data-free
  local resolver that can scan DX365-style `content.data` JSON plus metadata
  export files, match `testName`/LOT/REF/optional GTIN, and emit a
  `phx_metadata_cache_import` envelope for the reader cache.
- Unit and interpretation numeric-code maps are now host-side gateway logic.
  This keeps patient/LIMS processing outside firmware.

## IFU Findings

The German Igloo Reader Pro IFU confirms several product-level behaviours that
matter for Polaris One:

- Intended use: professional-use portable IVD reader for qualitative,
  quantitative and semiquantitative lateral-flow, colorimetric and
  time-resolved fluorescence tests.
- Test identity comes from barcode/QR/Data Matrix on the cartridge. The reader
  must use that identifier to obtain the matching test metadata/calibration.
- First use of a new LOT/REF requires Wi-Fi/cloud metadata download. After a
  LOT/REF has been used, metadata is stored locally for offline future runs.
- Unsupported tests must be rejected and not measured.
- The reader asks for patient ID, with optional age and sex, then either uses
  its internal timer or lets the user run without timer.
- The device reads incubation time and test-ID data from the printed code.
- Adapter insertion, removal during incubation, and moving the device during
  measurement are safety-relevant error conditions.
- A removed adapter for longer than 10 seconds resets incubation and the same
  test should not be reused.
- Measurement history, QR export to mobile device and printing are user-visible
  features.
- Display dimming after 10 minutes and standby after 15 minutes are specified.
- Reset button behaviour includes a 10-second factory firmware/settings reset
  path and a double-press recovery path.
- Heated adapter support is version-index dependent: S0DA does not support
  heating; S0DB/S0DC support heated adapters, including optical-prism variants.
  If heating is not available/needed, the reader asks for manual environment
  temperature confirmation.
- Factory QC is performed with a special QC cartridge. QC validity is one year
  from the QC date and is visible under Settings/About.
- User-run QC follows the normal measurement flow. A successful QC extends QC
  validity by one year.
- Technical specs: Li-ion 3.7 V 2000 mAh, 5 V/1400 mA input, USB-C, 2.4 GHz
  Wi-Fi/Bluetooth, IP20, operating 5-40 C / 20-80% RH, roughly 270 g and
  87.5 x 87.5 x 91 mm.

## Firmware / Host Gaps Closed Or Reinforced

- C-139/C-140 identity parsing and Factory-QC barcode role checks align with
  the IFU's barcode/QR/Data Matrix dependency.
- C-143 adds the LOT/REF/test metadata-cache policy: a decoded cartridge
  identity misses into "cloud/import needed", verified metadata can populate
  the local cache, later matching runs can proceed offline, and unsupported,
  expired or mismatched metadata blocks measurement.
- C-146 adds a versioned CRC32 persistence blob for that metadata cache, so the
  future NVS/cloud-import bridge can store verified LOT/REF records without
  patient data and reject corrupted/stale blobs fail-closed.
- C-147 wires that blob into the reader runtime: NVS namespace `phx_meta`,
  boot-time load, status/lookup/import/clear host-envelope commands, SELFTEST
  NVS probing, and secure wipe. The remaining bridge is now the real barcode
  image decoder and host/cloud polling client.
- C-148 adds the cartridge preflight/onboarding gate: decoded identity +
  selected test + expected cartridge type + local metadata cache now collapse
  into one `ready_offline` / `need_metadata_import` / explicit block decision
  before a measurement may start.
- C-150 adds the barcode scan bridge in front of that path:
  `phx_barcode_scan_parse` consumes already-decoded Code128/DataMatrix/QR
  payloads with confidence, purpose and bounding-box metadata, rejects
  low-confidence/wrong-role scans, and returns patient-data-free normalized
  identity JSON for factory/QC/cartridge workflows.
- C-138 Factory/Periodic/Service QC workflow aligns with the IFU's one-year QC
  validity model, but the persistent QC-valid-until setting still needs to be
  wired into settings/results once the RTC policy is finalized.
- Existing LIMS export is reinforced by the API result-file model; C-141 adds
  import compatibility for the observed DX365 cloud payload.

## Remaining Clean-Room Work

1. Add the real pixel-level barcode/image decoder backend that feeds the C-150
   scan bridge, `phx_identity`, and then `phx_cartridge_preflight`.
2. ~~Wire the C-146 metadata-cache blob into NVS/runtime commands.~~
   **Implemented in C-147** — remaining work is the real host/cloud polling
   client around the C-143/C-146/C-147 policy.
3. ~~Add a QC-valid-until field in settings/about and advance it by one year on
   successful QC.~~ **Implemented in C-142** — `phx_qc_validity` (leap-safe
   one-year extension on a passing QC, never on a failure; status valid /
   expiring-soon / expired / unknown; patient-data-free About model + JSON) and
   the display `phx_settings_view` `qcValidUntil`/`qcStatus` fields. Remaining:
   wire it to the real RTC + the persistent setting and emit `qcValidUntil`/
   `qcStatus` in the Reader->Display settings snapshot.
4. Add timer/adapter-removal policy: adapter removed for more than 10 seconds
   invalidates the current incubation/run and blocks reuse.
5. Model S0DA/S0DB/S0DC capability flags for heated adapter support and manual
   temperature confirmation.
