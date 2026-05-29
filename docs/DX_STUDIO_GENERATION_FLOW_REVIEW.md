# DX Studio Generation Flow Review

Date: 2026-05-29

Scope: clean-room review of the DX Studio/Care host source and firmware string
reports to identify what the host software generates, what the firmware stores,
and what Phoenix still needs for an Immunoassay / colorimetric / dry chemistry /
microfluidic reader. This document describes behavior and data contracts only.

## Main Finding

DX Studio does not generate runnable reader firmware. It generates and moves
calibration data, cartridge/NFC metadata, firmware update packages, and device
setup state. The reader firmware then stores calibration, validates cartridge
metadata, captures/processes images, executes assay algorithms, and applies OTA
updates.

For Phoenix this means the firmware clone must be compatible with the generated
data flows, not with a copied vendor firmware body.

## Device Connect Flow

On device connection the Studio update manager makes the reader usable by:

1. writing the host RTC time to the device,
2. reading the last firmware update timestamp,
3. requesting coordinate calibration with type `COORDINATE`,
4. caching `x_bias`, `y_bias`, and `scale_factor`,
5. reading user settings, firmware auto-update flag, base color, Wi-Fi flag,
   and QC valid-until date.

Those coordinate values drive all project ROI and NFC metadata conversion. The
Phoenix factory defaults currently match the observed geometry starting point:

- `x_bias = 656.0`
- `y_bias = 404.0`
- `scale_factor = 0.035185184`

## 5PL Coefficient Generation

For quantitative assays, DX Studio:

1. selects only quantitative assays,
2. reads enabled calibration measurement sessions,
3. filters sessions containing the current assay,
4. groups the data by known concentration,
5. averages three signals per concentration group:
   - test-line intensity,
   - control-line intensity,
   - test-line / control-line ratio,
6. refuses to materialize coefficients when fewer than six distinct
   concentration groups exist,
7. calls the native driver `getPLRatio` three times,
8. stores three coefficient sets on the assay:
   - `test5PLCoefficients`,
   - `control5PLCoefficients`,
   - `div5PLCoefficients`.

Reports then use `signalType` to decide whether the displayed quantitative
signal is raw test-line intensity or test/control ratio. Concentration CV is
computed by applying the inverse 5PL per replicate, then std/mean * 100.

Phoenix status:

- `phx_5pl_eval`, `phx_5pl_invert`, and the LM fitter are implemented.
- A new `phx_5pl_fit_dxstudio_policy()` wrapper now enforces the Studio-style
  six-concentration minimum for coefficient generation.
- `phx_assay_model_t` can hold test/control/div coefficients, but the default
  catalog currently carries only the test coefficient placeholder/value. Project
  import/export should retain the full triplet.

## Qualitative / Accuracy Generation

DX Studio groups qualitative calibration sessions by interpretation and computes
mean intensity, standard deviation, and an accuracy value against interpretation
ranges.

Important clean-room note: the observed host condition for range membership uses
an OR-style check. Phoenix should use explicit range membership semantics in its
own code and tests, because this is safer and easier to validate.

## NFC / Cartridge Metadata Generation

DX Studio serializes host project metadata into a compact binary V4 payload:

- little-endian numeric fields,
- binary version byte `4`,
- payload length excluding the version byte,
- fixed strings for name, lot, ref, and assay code,
- coordinate ROI stored as millimeters * 100,
- CRC16/XMODEM footer.

The host project model includes coordinate calibration (`x_bias`, `y_bias`,
`scale_factor`). Pixel/metric conversion follows:

- `x_mm = (x_px - x_bias) * scale_factor`
- `y_mm = (y_bias - y_px) * scale_factor`

Marker encoding:

- lateral-flow style cartridges normalize marker left/deviation/size by ROI
  height,
- dry chemistry normalizes by strip width,
- dry chemistry deviation is encoded as zero,
- marker size is scaled by factor 5 before packing.

Assay encoding:

- algorithm `2` means 5PL,
- algorithm `1` means cutoff,
- the high algorithm bit marks the signal variant,
- bits `2..3` carry the active channel (`all`, `red`, `green`, `blue`) in the
  newer export path; reserved bits `4..6` stay zero,
- coefficient fields are five little-endian float32 values.

Dry-chemistry blank reference:

- `tlDivBl` is computed as `(BL - TL) / BL` when a valid blank signal exists,
- the corresponding blank is the most recent blank measured before the test and
  no older than seven minutes,
- missing or invalid blank references must fail closed for this signal type.

Interpretation result byte:

- bits `0..5`: result code,
- bit `6`: hide concentration,
- bit `7`: normal flag.

Phoenix status:

- The V4 codec, CRC check, and round-trip tests are implemented.
- The result-byte bit layout has been corrected to match the Studio-generated
  layout.
- C-125 aligns generated `cameraBrightness` detection bits, algorithm channel
  bits, and marker even/deviation rules with the observed Studio/Care export
  path.
- C-128 adds the deterministic `tlDivBl` signal and corresponding-blank
  selection helper to the concentration module.
- A Studio-exported golden vector should still be added when a known-good
  project export is selected.

## Firmware Update Generation

DX Studio/Care firmware update flow:

1. checks a connected-device manifest,
2. checks hardware-specific firmware manifests:
   - `f4/manifest.json` for AC-era hardware,
   - `s3/manifest.json` for CA-era hardware,
3. downloads the update tar/package,
4. subscribes to request progress,
5. writes the package to device storage via the native driver,
6. calls `applyFirmware` with `later` or `now`,
7. polls `readStatusUpdate` every 3 seconds,
8. allows a 3-minute reconnect/install window.

Firmware string evidence shows matching device-side concepts: firmware update
state, rollback/failure states, bootloader update, external flash/uSD fallback,
camera calibration info load/save, LFT metadata validation, assay counts, and
CRC/version errors.

Phoenix status:

- OTA state and manifest tooling exist.
- Reader build still passes after metadata and 5PL policy fixes.
- Next OTA work is package-field alignment with the S3 manifest format and real
  ESP-IDF partition write/rollback integration.

## Gap List

1. Add full test/control/div coefficient persistence in host/project import and
   assay catalog handoff.
2. Add a real calibration command path: capture chart image, run color/geometry
   calibration, then store `x_bias`, `y_bias`, `scale_factor`, and color matrix.
3. Add a golden metadata vector exported by DX Studio to lock V4 byte-level
   compatibility.
4. Align Phoenix firmware update package validation with the observed S3
   manifest fields.
5. Keep dry chemistry and microfluidic marker interpretation explicit in tests,
   because their ROI semantics differ from lateral-flow strips.
