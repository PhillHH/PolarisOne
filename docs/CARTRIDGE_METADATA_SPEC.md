# Cartridge Metadata Spec

Date: 2026-05-28

This is a clean-room description of the cartridge metadata payload inferred from
Dx Studio/Care behavior. It is written as a Phoenix specification, not as copied
source.

## Layers

There are two layers:

- Host/project object: cartridge, assay, strip, ROI, interpretation, and
  calibration fields.
- NFC/storage binary: compact little-endian payload with a CRC16/XMODEM footer.

The observed host object labels its source schema as version 1, while the binary
encoder writes binary format version `4`. Phoenix should name these separately:

- `metadata_model_version = 1`
- `metadata_binary_version = 4`

## Coordinate Model

The metadata carries three calibration values:

- `x_bias`: pixel x origin offset.
- `y_bias`: pixel y origin offset.
- `scale_factor`: millimeters per pixel.

Conversions:

- `x_mm = (x_px - x_bias) * scale_factor`
- `y_mm = (y_bias - y_px) * scale_factor`
- `x_px = even_floor(x_mm / scale_factor + x_bias)`
- `y_px = even_floor(y_bias - y_mm / scale_factor)`
- `w_px = even_floor(w_mm / scale_factor)`
- `h_px = even_floor(h_mm / scale_factor)`

`even_floor(n)` means floor to the nearest lower even integer.

## Binary Layout

All numeric fields are little-endian.

| Field | Type | Notes |
|---|---|---|
| binary version | `u8` | value `4` |
| payload length | `u16` | excludes the version byte in the observed encoder |
| metadata id | `u32` | observed host writes zero |
| cartridge name | fixed string, 20 bytes | truncate/pad with zero |
| manufacturer ref | `u8` | vendor/manufacturer id |
| lot | fixed string, 10 bytes | truncate/pad with zero |
| ref number | fixed string, 10 bytes | truncate/pad with zero |
| expiration year | `u8` | two-digit year |
| expiration month | `u8` | 1..12 |
| cartridge/detection byte | `u8` | historically named camera brightness |
| strip count | `u8` | followed by strip records |
| strips | repeated | see below |
| crc | `u16` | CRC16/XMODEM over all preceding bytes |

## Cartridge And Detection Byte

The host reuses one byte as a compact bit field:

- bits `3..4`: cartridge family (`cassette = 0x00`, `dipstick = 0x08`,
  `dry_chemistry = 0x10`, `microfluidic = 0x18`).
- bits `0..2`: detection family (`time_resolved_fluorescence = 0x01`,
  `fluorescence = 0x02`, `colorimetric = 0x04`).

Phoenix should expose explicit fields in JSON and only pack them at the storage
boundary.

Recommended Phoenix enum values:

- cartridge family: `cassette`, `dipstick`, `dry_chemistry`, `microfluidic`.
- detection family: `colorimetric`, `fluorescence`,
  `time_resolved_fluorescence`.

## Strip Record

| Field | Type | Notes |
|---|---|---|
| control marker count | `u8` | number of control marker records |
| ROI x | `s16` | millimeters multiplied by 100 |
| ROI y | `s16` | millimeters multiplied by 100 |
| ROI w | `s16` | millimeters multiplied by 100 |
| ROI h | `s16` | millimeters multiplied by 100 |
| threshold | `u16` | control threshold/cutoff |
| control markers | repeated | encoded marker records |
| assay count | `u8` | number of assay records |
| assays | repeated | see below |

## Marker Record

Each marker is compacted into three bytes:

| Field | Type | Meaning |
|---|---|---|
| left | `u8` | marker start normalized to 0..255 |
| deviation | `u8` | tolerated search deviation normalized to 0..255 |
| size | `u8` | marker width normalized to 0..255 after width scaling |

Normalization:

- Lateral-flow style cartridges use ROI height as the denominator.
- Dry chemistry uses strip width as the denominator.
- Dry chemistry deviation is zero.
- Microfluidic / microarray cartridges use the strip record as a chamber or
  spot-field ROI; per-assay test markers may encode spot centers for
  `phx_microarray` analysis.
- Marker size is scaled before normalization; the observed factor is `5`.
- Encoded marker values are even. For lateral-flow style markers, encoded
  deviation is derived from the marker size as `round(size * 1.5)` and then
  forced even. Dry-chemistry metadata keeps encoded deviation at zero.

Phoenix should keep full precision in its internal structs and only quantize
for NFC/storage compatibility.

## Assay Record

| Field | Type | Notes |
|---|---|---|
| assay code | fixed string, 10 bytes | e.g. LOINC-like or project assay id |
| exposure | `u8` | illumination/capture exposure selector |
| expiration | `u8` | assay-specific expiration or calibration bucket |
| algorithm | `u8` | encoded algorithm/signal flags |
| coefficient 1 | `f32` | first model coefficient |
| coefficient 2 | `f32` | second model coefficient |
| coefficient 3 | `f32` | third model coefficient |
| coefficient 4 | `f32` | fourth model coefficient |
| coefficient 5 | `f32` | fifth model coefficient |
| test marker count | `u8` | number of test marker records |
| test markers | repeated | marker records |
| low boundary | `f32` | interpretation lower bound |
| measure unit | `u8` | unit enum |
| range count | `u8` | interpretation range count |
| ranges | repeated | see below |

Range record:

| Field | Type | Notes |
|---|---|---|
| high boundary | `f32` | upper bound |
| result flags | `u8` | result code plus normal/display flags |

The result byte combines a base interpretation code with flags. Phoenix should
store this as structured data:

- bits `0..5`: `result_code`
- bit `6`: `hide_concentration`
- bit `7`: `is_normal`

Then pack it into one byte only for NFC/storage export.

Algorithm byte:

- bit `7`: signal selector (`0 = ratio/background-relative`, `1 = raw TL`).
- bits `2..3`: channel selector (`0 = all`, `1 = red`, `2 = green`,
  `3 = blue`).
- bits `0..1`: observed algorithm kind (`1 = cutoff`, `2 = 5PL`).
- bits `4..6`: reserved; must be zero in newly generated metadata.

Phoenix also accepts the observed legacy values `1..5` and `129..133` when
reading older project exports, but newly generated binary should use the
structured bit layout above.

## Phoenix JSON Schema

Recommended clean-room object:

```json
{
  "version": 1,
  "coord": {
    "x_bias": 0,
    "y_bias": 0,
    "scale_factor": 0.01
  },
  "cartridge": {
    "name": "name",
    "manufacturer_ref": 0,
    "lot": "lot",
    "ref_number": "ref",
    "expires": {
      "year": 26,
      "month": 12
    },
    "cartridge_family": "cassette",
    "detection_family": "colorimetric"
  },
  "strips": [
    {
      "roi_px": {"x": 0, "y": 0, "w": 0, "h": 0},
      "threshold": 0,
      "controls": [],
      "assays": []
    }
  ]
}
```

## Studio Export Bridge

`host_tools/phoenix_studio_export.py` (C-159) converts real Studio-style
`project.json` exports into the Phoenix JSON schema above. It reads JSON files,
ZIPs and nested ZIPs in place through `phoenix_metadata_resolver.py`; it does
not extract WhatsApp/project archives into the repository.

The bridge maps only patient-data-free project fields:

| Studio-style field | Phoenix field |
|---|---|
| `projects.items.*.lot` | `cartridge.lot` |
| `projects.items.*.refNumber` | `cartridge.ref_number` |
| `projects.items.*.expirationDate` | `cartridge.expires` |
| `projects.items.*.detectionType` | `cartridge.detection_family` |
| `projects.items.*.cartridgeType` | `cartridge.cartridge_family` |
| `cartridge.roiXBias`, `roiYBias`, `roiScaleFactor` | `coord` |
| `cartridge.roi`, `roiMM` | `strips[0].roi_px`, `strips[0].roi_mm` |
| `cartridge.linesItems` | control/test marker records |
| `cartridge.assaysItems` | assay code/name/signal/5PL/range records |
| `cartridge.rangesItems` | structured interpretation ranges |

The bridge also emits an optional V4 binary vector using the same clean-room
encoder as `phoenix_cartridge_smoke.py`. This is a host-side golden-vector aid:
it locks our own importer and encoder path against real project shapes without
committing vendor project JSON or chat attachments into the repo. Patient,
birth, order and specimen fields are excluded from every tool output.

C-161 extends the bridge with `--combine-lot-ref`: multiple matching exports
with the same LOT/REF can be combined into one multi-strip metadata object.
This models real split-panel projects where left/right project files share one
lot and catalog reference but carry separate ROIs and assay lines. The first
project supplies the global coordinate calibration; each project contributes one
strip record with its own ROI, controls, assays and ranges. The vector builder
now packs every strip into the V4 payload instead of only the first strip.

## Firmware Requirements

- Validate string lengths before packing.
- Validate month, strip count, marker count, assay count, and range count.
- Treat the two-digit expiration year as `2000 + year`; the cartridge remains
  valid through the last day of its expiration month. If the reader clock is
  not set, firmware must not silently claim the cartridge is expired; RTC
  absence is a separate QC/runtime policy.
- Reject payloads whose calculated CRC does not match.
- Preserve the unpacked JSON in logs/debug output when possible.
- Do not hard-code one strip forever; the source model supports a count.
- Keep coordinate conversion tests with known round-trip examples.
- Keep dry chemistry marker encoding separate from lateral-flow marker encoding.
