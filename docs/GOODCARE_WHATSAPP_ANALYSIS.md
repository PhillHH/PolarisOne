# Goodcare WhatsApp Export Analysis

Date: 2026-05-29

Source: `/Users/adrianozuccala/Downloads/WhatsApp-Chat mit Goodcare China.zip`

Clean-room note: this document extracts product behavior, workflow
requirements, failure modes and data-shape requirements only. Attachments were
listed, hashed, decoded or inspected as documents/data; no Windows executable
or firmware binary was executed, and no proprietary implementation was copied
into Phoenix.

## Inventory

The WhatsApp export contains 310 exported items:

| Type | Count | Notes |
|---|---:|---|
| Chat text | 1 | 2,527 lines, June 2024 to March 2026 |
| Images | 229 | Device photos, Dx Studio/Care screenshots, barcode examples, adapter drawings, result tables |
| Videos | 5 | Reader operation, Dx Care display/result behavior, peak-not-found examples |
| Voice notes | 4 | Not transcribed in this pass |
| PDFs | 16 | Reader/Igloo Pro IFUs, quick start, cassette dimensions, Pepsin IFU, vendor IFUs |
| Spreadsheets | 3 | CRP/SAA/Auker verification data with target/test/C/T/CV fields |
| PowerPoint | 1 | Igloo Pro hardware review |
| STEP CAD | 14 | Adapter geometry for multiple cassette manufacturers |
| Firmware TAR packages | 5 | `1.7.37.0`, `1.8.8.0`, `1.8.11.0`, `1.8.49.0`, `1.8.66.0` |
| Calibration/project archives | 29 | ZIP/RAR project exports with images, `project.json`, measurement CSVs, barcodes, IFUs |
| Windows executable | 1 | `firmware_update.exe`, identified as PE32+; not executed |

Follow-up 2026-05-30: the nested ZIP project exports were scanned directly by
`host_tools/phoenix_metadata_resolver.py` without extracting the chat archive
into the repository. The scan found 37 readable `project.json` files and 53
patient-data-free metadata candidates after combining project LOT/REF/expiry
with assay names. A real positive import check succeeded against
`CPV20250708.zip::CPV20250708/project.json` for LOT `20250618`, REF `HPF-C002`.

Follow-up 2026-05-30 C-159: `host_tools/phoenix_studio_export.py` now converts
those Studio-style `project.json` files into the neutral Polaris One cartridge
metadata JSON model and can emit a V4 binary golden vector with
`phoenix_cartridge_smoke.py`. The real CPV export above converted as one strip,
one control marker, one test marker, TRF detection, LOT `20250618`, REF
`HPF-C002`, expiry 2027-06, and a 122-byte V4 vector. The converter is covered
with a synthetic nested-ZIP fixture; no real chat/project attachment is copied
into the repository.

Follow-up 2026-05-30 C-161: the project inventory identified real multi-assay
exports in the chat archive. The highest-signal pair is GC704L/GC704R inside
`Projects-1.zip`: both share LOT `251017` and REF `704`, with 4 assays/5 lines
on the left project and 3 assays/4 lines on the right project. The converter
can now combine matching LOT/REF projects into one multi-strip V4 vector. The
real GC704 pair converted as 2 strips, 2 controls, 7 assays, 7 test markers,
colorimetric detection, expiry 2027-09, and a 455-byte V4 vector. No real
project JSON, coefficients, UUIDs, images, chat text or patient data were copied
into the repository.

## High-Signal Findings

### Calibration carriers

The chat confirms three intended ways to move calibration into the reader:

1. NFC/tag on the adapter.
2. QR/barcode printed on a blank cassette or adapter.
3. Mobile app scans QR and stores the calibration in the device.

The quick-start/IFU material also says adapters can carry NFC metadata and that
Data Matrix/barcode/QR fallback is part of the user workflow. Phoenix currently
has NFC/binary metadata storage, but it still lacks real 1D barcode, Data Matrix
and QR decoding plus the mobile-scan-to-device storage flow.

### Barcode is a real field risk

The chat shows a concrete failure where a calibration barcode was too long or
too low-quality to scan. Later Pepsin instructions explicitly require the
barcode to be stuck on the adapter with correct orientation. This makes
barcode/QR decoding a production feature, not a convenience.

Firmware implication: add a barcode subsystem with:

- 1D barcode and Data Matrix support;
- QR metadata import;
- image-quality/error reasons for print blur, overlength, low contrast and
  orientation;
- host/mobile fallback when the reader cannot decode directly.

### Multi-line and multi-window assays are mandatory

The export repeatedly shows comb and multi-analyte use cases:

- reader can be expected to read up to 8 lines on one strip;
- some CRP/hs-CRP layouts have 3 lines for one parameter or two ranges;
- a 7-item card is handled through multiple projects with shared lot/ref;
- one card can have 3 channels with 3 tests each, so up to 9 logical assays;
- left/right or multi-window cards need separate ROI/FOV handling.

Phoenix already supports multi-strip metadata and up to 8 assays per strip in
the metadata codec. This pass added a generic multi-peak scan helper to the
measurement pipeline so the firmware can detect more than one fixed
test/control pair before the result-ordering layer is completed.

### Calibration math and validation practices

The chat and screenshots reinforce the current Phoenix calibration model:

- signal selection is typically `Test line` or `Test div Control` (`T/C`);
- logarithmic scale views improve manual curve work, even when exported project
  metadata uses linear scale labels;
- at least six calibration concentration groups are expected;
- serial dilution from a standard material is preferred over sparse clinical
  samples;
- accuracy and precision studies are separate workflows;
- CV around 20% is treated as a practical threshold for qualitative boundary
  work;
- a reference-device value is used for correlation curves, not as a required
  field when no second reader exists;
- `inf`/out-of-range semantics must be handled carefully, especially for tests
  where high signal can mean zero/negative.

Phoenix already implements 5PL fitting, the six-group policy, range
classification, TL/T-C signal modes and calibration correction. The next gap is
importing real project exports into clean-room golden vectors for result-order
and edge-case tests.

### Optical families and wavelengths

The chat provides useful optical requirements:

- colorimetric reading uses 625 nm, 560 nm and 485 nm channels;
- fluorescence and time-resolved fluorescence use 365 nm excitation;
- regular Igloo was considered unsuitable for 635/665 nm tests;
- some tests need a filtered/special device version;
- 340/615 and 365/610 nm tests were discussed, with filter/quantum-dot
  uncertainty and peak-visibility problems.

Phoenix hardware docs already assume white/R/G/B/UV illumination, and firmware
has colorimetric, TRF, dry-chemistry and microarray modules. Missing is a
formal optical-profile table that binds assay metadata to illumination channel,
filter profile, exposure, integration window and accepted wavelength family.

### Adapter geometry is not cosmetic

The photos, PDFs and STEP files show that adapter geometry directly affects
reader function. Important examples:

- iSIA card was close to the aperture/FOV limit and needed a 0.7 mm shift
  toward camera center while keeping 0.8 mm minimum wall thickness;
- sample loading hole orientation could prevent full window illumination;
- Omega discussion states FOV position must be precise on the order of 1 mm,
  not several millimeters;
- HUMA/BT/Omega/Auker/Maxhealth drawings contain ROI, sample port and cassette
  dimensions useful for an adapter catalog.

Firmware implication: measurement metadata needs an adapter/FOV geometry layer,
not only assay coefficients.

### Firmware package evidence

The five update TARs all contain:

- `FIRMWARE.bin`;
- `esp32_factory.bin`;
- `esp32_bootloader.bin`;
- `esp32_table.bin`;
- `release_notes.json`;
- `manifest.bin`.

The release notes are identical/stale across these packages, but the binary
manifest carries the real firmware version and CRC fields. Package sizes grow
from `1.7.37.0` to `1.8.66.0`. Chat context ties versions to behavior:

- `1.8.8.0`: extended dynamic range of measurements;
- `1.8.49.0`: present during Kaimi/inf interpretation problem;
- `1.8.66.0`: sent as a fix/update, no recalibration needed;
- `1.8.77.0`: mentioned as fixing invisible peak cases but worsening CV;
- `1.8.100.0`: planned for recalibration after peak/CV issues.

`firmware_update.exe` is a Windows PE bundle with strings indicating esptool,
serial-port support, ESP32-S3 targets, reader firmware payloads and a
microarray helper script. It remains unexecuted and is useful only as
behavioral evidence.

### Project archive evidence

The ZIP/RAR calibration exports are valuable because they contain real field
project data, full/cropped/raw BMPs, color-chart CSVs and JSON project models.
ZIP projects inspected in this pass show:

- 37 `project.json` files;
- ROI bias ranges: x `602..656`, y `384..408`, scale `0.03558..0.03668`;
- signal types: `tl` and `tlDivCl`;
- line counts up to 5 and assay counts up to 4 in inspected ZIPs;
- real veterinary and human targets: CRP, cCRP, CPV, SDMA, D-Dimer, fNT-proBNP,
  Getein T4/cPL/fPL/cTSH/cNT-proBNP, MCP MxA/CRP, Pepsin, Ferritin and others.

Some RAR files can be listed with `7z`, but extraction reports unsupported RAR
method on this machine; their internal data was therefore not parsed in this
pass.

### Pepsin example

The Pepsin material shows the product tension clearly: an older document is
qualitative, while the later PDF is quantitative through Igloo Reader Pro. The
updated IFU includes:

- 10 minute default timer;
- barcode on adapter;
- saliva sample handling;
- LoD around 16 ng/mL;
- reference/cutoff regions including 16 ng/mL and 75 ng/mL;
- reportable range up to 3000 ng/mL.

This is a good clean-room test case for timer + barcode + quantitative
interpretation + IFU/range alignment.

## Phoenix Delta

What Phoenix already covers well:

- dual ESP32-S3 reader/display project shape;
- NFC/binary metadata codec and CRC validation;
- TL/T-C signal math, 5PL, six-group calibration policy, ranges;
- image QC, adaptive ROI, peak measurement, deconvolution support;
- dry chemistry, TRF, kinetic LFT and microarray/spot-field modules;
- Wi-Fi/BLE/cloud skeletons, logs, audit, OTA and settings.

New or confirmed gaps from the WhatsApp export:

- real 1D barcode, Data Matrix and QR decoding;
- mobile QR-to-device calibration storage path;
- multi-peak result ordering from detected peaks to multi-strip metadata;
- adapter/FOV geometry catalog and validation;
- optical-profile table for 625/560/485/365 and filtered/special devices;
- real project-import golden vectors from the WhatsApp calibration archives;
- `inf`/out-of-range semantics for competitive or inverted-response assays;
- real OV9281 capture and bench validation on physical cassettes.

## Firmware Work Done From This Pass

Added clean-room multi-line detection support:

- `firmware/reader_esp32s3/main/measurement/phx_measurement.h`
- `firmware/reader_esp32s3/main/measurement/phx_measurement.c`
- `tests/host/test_measurement_multipeak.c`

The new `phx_find_peaks()` scans a baselined strip profile for up to
`PHX_MAX_PEAKS_PER_STRIP` line peaks, enforces minimum spacing, ranks by
strength and returns peaks sorted by strip position. This is the firmware
foundation for 3-line CRP/hs-CRP, comb tests and multi-window assay handling.

Verification:

- `test_measurement_multipeak`: passed.
- `test_concentration`: passed.
- `test_roi_detect`: passed.
- `test_measurement_extensions`: passed.
- Reader ESP-IDF build: passed, `phoenix_reader_esp32s3.bin` size `0x624c0`,
  62% free in the app partition.

## Recommended Next Steps

1. Add a barcode/QR abstraction and host-side decode path first, then decide
   whether the embedded reader needs direct decoding or can delegate some
   cases to Dx Care/mobile.
2. Extend C-161 from metadata packing into firmware result-order replay tests
   that feed synthetic line results through `phx_result_order`.
3. Create an adapter/FOV geometry catalog from STEP/PDF/image evidence.
4. Add optical profile metadata for colorimetric 625/560/485, UV/TRF 365 and
   special filtered device variants.
