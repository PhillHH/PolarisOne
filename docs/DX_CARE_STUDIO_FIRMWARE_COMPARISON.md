# DX Care / DX Studio vs Phoenix Firmware Comparison

Date: 2026-05-29

Clean-room note: this is a behavioral comparison only. It summarizes host
software and firmware evidence as requirements and compares them with Phoenix
implementation status. No proprietary source is copied into Phoenix.

## Executive Assessment

Phoenix is already close to Dx Studio / Dx Care at the **contract and workflow
level**. It is not yet equivalent to a production DX365 reader on real hardware.

| Area | Phoenix comparability | Reason |
|---|---:|---|
| Dx Studio generated data | 78-82% | Calibration geometry, 5PL policy, cartridge V4 binary layout, CRC, OTA intent and full RGB coefficient triplet persistence are implemented or specified. Remaining work is full host project import/export flow and golden vectors. |
| Dx Care reader API workflow | 72-78% | Main settings, Wi-Fi, logs, NFC read/write/store/clear, RTC, OTA status/upload/apply, measurement, progress, numeric interpretation status and legacy error compatibility exist. Remaining work is identifier-only cloud metadata cache, generated multi-strip result-order exercise and real NFC. |
| Firmware feature family match | 65-70% | Dual ESP32-S3 architecture, OV9281 direction, display target, battery, LEDs, OTA, LFT, dry chemistry, TRF, kinetic and microarray families are represented. Barcode/DataMatrix, session/file-by-type/DC config and real hardware integration are incomplete. |
| Measurement equivalence | 55-65% | The clean-room pipeline is strong: QC gate, auto ROI, peak finding, filters, 5PL, calibration correction, deconvolution and multi-family assay modules exist. It still runs synthetic bring-up frames until real OV9281 capture, illumination and bench calibration are validated. |
| Production / clinical equivalence | 20-30% | Requires real hardware, real cartridges, lot-specific calibration, clinical/bench validation, risk controls and locked QC limits. |

Overall: **about 70% comparable to Dx Care / Dx Studio software behavior**, but
only **about 45-55% comparable to a proven DX365 hardware reader** until the
physical reader is flashed, calibrated and tested.

## Dx Studio Comparison

Dx Studio is not a firmware generator. It mainly generates and moves:

- coordinate calibration (`x_bias`, `y_bias`, `scale_factor`);
- 5PL coefficient sets and interpretation ranges;
- cartridge/NFC metadata V4 binaries;
- firmware update packages and update state;
- device setup state such as settings, QC date and Wi-Fi enable flag.

Phoenix match:

- `phx_5pl_eval`, `phx_5pl_invert`, LM fitting and the Studio-style six
  concentration-group policy are implemented.
- The cartridge V4 codec supports little-endian packing, fixed strings,
  result flags, count validation and CRC16/XMODEM.
- Factory default geometry matches the observed starting values from the
  reviewed material.
- OTA manifest, signing and reader/display update flow exist.

Gaps:

- Full test/control/div 5PL coefficient triplet persistence is not fully wired
  through project import/export and assay catalog handoff.
- Need a Studio-exported golden cartridge metadata vector to lock byte-level
  compatibility.
- Calibration command path still needs real chart capture, geometry solve,
  color-matrix solve and persistent per-unit calibration.
- Phoenix OTA is intentionally its own signed format; it is compatible in
  workflow, not byte-identical to DX365 packages.

## Dx Care Comparison

Dx Care is closer to the real reader workflow. It configures devices, reads and
stores cartridge metadata, starts measurements, handles Wi-Fi, downloads logs
and manages updates.

Phoenix match:

- Public `phx_*` envelope commands cover the main Care-style functions:
  device select/status, battery, calibration read/run, image capture,
  measurement, NFC read/write/store/clear, settings read/write, Wi-Fi
  status/scan/credentials/connect/disconnect/clear, logs, firmware upload/apply
  and RTC.
- NFC storage accepts Care-style binary metadata byte arrays or base64 payloads.
- Cartridge reads report presence, byte counts, decode status and metadata
  summary.
- Audit log and log export exist.
- Progress/event concepts are present.

Gaps:

- C-132 maps observed Care-style legacy numeric errors to stable Phoenix
  errors with optional compatibility aliases.
- Identifier-only cartridges need a host-side metadata cache/cloud-resolution
  policy.
- Multi-strip result ordering needs explicit host tests against generated
  metadata.
- Physical NFC frontend is still mock/abstract until the final chip and tag
  capacity are confirmed.
- Async event behavior is functionally represented, but not yet an exact
  native-driver compatibility layer.

## Firmware Evidence Comparison

DX365 firmware evidence shows:

- dual ESP32-S3 architecture;
- reader/display split;
- OV9281 camera evidence;
- LED, battery, RTC, Wi-Fi, NFC/LFT metadata, concentration, calibration,
  session and system groups;
- DataMatrix and later 1D barcode / ZXing evidence;
- kinetic LFT, dry chemistry and microarray strings;
- MQTT/AWS OTA evidence and local storage partitions.

Phoenix match:

- Reader/display firmware targets are separate and both build.
- Driver skeletons and runtime hooks exist for camera, display, LEDs, battery,
  NFC, OTA, Wi-Fi/BLE/cloud, RTC, audit and cartridge mount.
- Measurement families exist for colorimetric LFT, dry chemistry, TRF, kinetic
  LFT and microarray/microfluidic spot-field analysis.
- New runtime `MEASURE` path now runs image-quality QC plus adaptive ROI before
  quantifying.

Missing / weak:

- DataMatrix and 1D barcode decoding are not implemented in firmware.
- Real OV9281 capture is not yet the production path.
- Real display/touch pump and UI verification still require the physical panel.
- Real LED illumination current/timing must be validated on hardware.
- Session/file-by-type/DC-config compatibility is not yet implemented.
- Original firmware uses a 16 MB flash layout; Phoenix currently builds, but
  final partition policy must match the chosen module and update strategy.

## Bottom Line

Phoenix is **software-compatible in shape** with Dx Studio and Dx Care: the main
host workflows are known, documented and mostly represented in firmware.

Phoenix is **not yet hardware-equivalent**: the decisive missing proof is a real
run on the two ESP32-S3 boards with OV9281 frames, illumination, NFC tag, display
and calibrated cartridges. The next highest-value step is to replace the
synthetic measurement frame with a real OV9281 capture path and then run:

1. image QC;
2. adaptive ROI;
3. line/spot measurement;
4. 5PL / cutoff / dry chemistry / microarray concentration;
5. cartridge metadata result-order validation.
