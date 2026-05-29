# DX365 Full Folder And Hex Review

Date: 2026-05-29

This review records the current clean-room check of the local source material in
`/Users/adrianozuccala/Desktop/DX365_KOMPLETT`, with special focus on the old
hex reverse-engineering folder. It is evidence for Phoenix requirements only.
It is not permission to copy original firmware, source code, strings, cloud
endpoints, artwork, marks, certificates, or wire formats.

## Scope Checked

The folder scan found `3800` files in `DX365_KOMPLETT`. The largest source
areas are:

| Source area | Size | Clean-room value |
|---|---:|---|
| `01_IGLOO_FIRMWARE` | 100 MB | Firmware packages, raw ESP32 images, strings |
| `02_IGLOO_FIRMWARE_ANALYSE` | 860 KB | Prior strings and protocol reports |
| `03_IGLOO_SOFTWARE_SOURCE` | 326 MB | Studio/Care host-app behavior requirements |
| `04_IGLOO_HARDWARE` | 89 MB | PCB drawings, color-chart references, QC support video |
| `05_IGLOO_BOM_LIEFERANTEN` | 203 MB | BOM, supplier certificates, part evidence |
| `06_IGLOO_ASSEMBLY_VIDEOS` | 653 MB | Assembly and QC workflow evidence |
| `07_IGLOO_IVDR_CERTIFICATION` | 153 MB | Historical CE/RED/IVDR validation evidence |
| `08_IGLOO_PRODUCTION` | 2.0 GB | Production pack, duplicated videos, QC docs, certificates |
| `09_IGLOO_KLINISCH` | 55 MB | Clinical/performance examples |
| `10_IGLOO_IFUS_MARKETING` | 111 MB | IFUs and market-positioning evidence |
| `11_PHOENIX_EIGENES_NACHFOLGER_PROJEKT` | 16 MB | Existing successor-design material |
| `12_HEX_REVERSE_ENGINEERING_BEREITS_GEMACHT` | 16 MB | Partial old hex extraction |
| `13_ORIGINAL_INSTALLER_BACKUP` | 1.3 GB | Original installers and update TAR archives |

Top file-type counts in the tree:

| Type | Count |
|---|---:|
| `.ts` | 1071 |
| `.pdf` | 689 |
| `.tsx` | 616 |
| `.bmp` | 300 |
| `.csv` | 151 |
| no extension | 115 |
| `.md` | 114 |
| `.txt` | 89 |
| `.bin` | 78 |
| `.jpg` | 63 |
| `.xlsx` | 57 |
| `.raw` | 51 |
| `.mp4` | 47 |
| `.docx` | 39 |
| `.json` | 37 |
| `.tar` | 15 |

Existing Phoenix review files already cover important parts of the same folder:

| Review | Coverage |
|---|---|
| `docs/DX365_DOCUMENT_SCAN.md` | high-value document map and hardware conclusions |
| `docs/FIRMWARE_UPDATE_REVIEW.md` | all firmware updates, manifests, partition maps |
| `docs/VIDEO_REVIEW.md` | 49 video files, assembly/QC conclusions |
| `docs/PART_CERTIFICATE_REVIEW.md` | supplier certificates and BOM gaps |
| `docs/CE_VALIDATION_REVIEW.md` | CE/RED/IVDR validation folder |
| `docs/FIRMWARE_BRINGUP_REQUIREMENTS.md` | requirements mapped into Phoenix firmware backlog |

## Firmware Package Inventory

The original update archive folder contains `13` TAR packages:

- S3 reader updates: `1.7.29`, `1.7.43`, `1.8.16`, `1.8.17`, `1.8.23`,
  `1.8.37`, `1.8.60`, `1.8.66`, `1.8.68`, `1.8.77`, `1.8.91`, `1.8.100`.
- Old F4 update: `1.7.32`.

The unpacked firmware area also contains `v1.8.25`, but no matching original TAR
was found in `13_ORIGINAL_INSTALLER_BACKUP/firmware_archive_originals`.

The S3 packages are zlib-compressed update payloads. After decompression they
are valid ESP32-S3 images with Espressif image headers and valid checksums. The
old F4 package is different and should stay historical only.

Latest confirmed S3 reader image:

| Field | Value |
|---|---|
| File | `01_IGLOO_FIRMWARE/v1.8.100/FIRMWARE.raw` |
| ESP image type | ESP32-S3 |
| Project | `DXREADER-ESP32` |
| App version | `1.8.100` |
| Build date | `Feb 19 2026 11:25:04` |
| ESP-IDF | `v5.5.1-dirty` |
| Raw size | 2,216,192 bytes |
| Segments | 7 |
| Checksum/hash | valid by `esptool.py image_info` |

The later S3 partition map is stable from `v1.8.23` through `v1.8.100` and
assumes a 16 MB flash budget with `factory`, `store`, `store1`, `coredump`, and
`reserved` partitions. Phoenix should therefore keep the current 16 MB ESP32-S3
module assumption unless the PCB deliberately changes the storage model.

## Hex Folder Findings

Folder reviewed:

`/Users/adrianozuccala/Desktop/DX365_KOMPLETT/12_HEX_REVERSE_ENGINEERING_BEREITS_GEMACHT`

The folder contains 14 files. Several are empty or failed extraction attempts.

| File | Size | Status |
|---|---:|---|
| `FIRMWARE_extra.bin` | 1,385,806 | valid zlib payload |
| `cleanhex.txt` | 3,481,284 | duplicate hex text with embedded offsets |
| `hex_clean.txt` | 3,481,284 | duplicate of `cleanhex.txt` |
| `hex_dump.txt` | 3,481,284 | duplicate of `cleanhex.txt` |
| `compressed.bin` | 1,740,642 | binary converted from offset-bearing hex; not valid zlib |
| `compressed_clean.bin` | 1,740,642 | duplicate of `compressed.bin` |
| `compressed_zlib.bin` | 1,740,637 | begins like zlib but still has inserted offset bytes; invalid stream |
| `hexdump_1k.txt` | 0 | empty |
| `partition_table.bin` | 0 | empty |
| `payload.bin` | 0 | empty |
| `payload_gz.bin` | 0 | empty |
| `payload_lzma.bin` | 0 | empty |
| `payload_xz.bin` | 0 | empty |
| `strings_output.txt` | 0 | empty |

SHA-256 findings:

| Artifact | SHA-256 |
|---|---|
| `FIRMWARE_extra.bin` | `4f76ae1063a40d41a06d4af330e75f27150507b649d42f55e62c63bf0d8113ae` |
| Decompressed `FIRMWARE_extra.bin` | `56ca2eb5d584fdd3f6f0d9aa1df712cdaa9965e8f87095bfdddf52ec7d772f16` |
| `compressed.bin` / `compressed_clean.bin` | `acf28076284d73f7d6c486983d5ee653201fe6d7c468940f6a7eaff40e9f3f98` |
| `compressed_zlib.bin` | `58f4f6e600bf32f3d69c62067f928eb8b2f94ef26093e598540520ccb465b326` |
| duplicate hex text files | `e3807d75b1f879868fc062cc2cf92eee29e9947f05e59cdefd10c3d1b80f3d43` |

Important correction: `FIRMWARE_extra.bin` is not an unknown extra firmware. It
matches the `FIRMWARE.bin` member from the original `v1.8.16` S3 TAR exactly.

| Source | Compressed SHA-256 | Raw SHA-256 |
|---|---|---|
| Hex folder `FIRMWARE_extra.bin` | `4f76ae1063a40d41a06d4af330e75f27150507b649d42f55e62c63bf0d8113ae` | `56ca2eb5d584fdd3f6f0d9aa1df712cdaa9965e8f87095bfdddf52ec7d772f16` |
| TAR `update_fw_1.8.16.0_boot_0.0.0_s3.tar/FIRMWARE.bin` | `4f76ae1063a40d41a06d4af330e75f27150507b649d42f55e62c63bf0d8113ae` | `56ca2eb5d584fdd3f6f0d9aa1df712cdaa9965e8f87095bfdddf52ec7d772f16` |

Decompressed hex image details:

| Field | Value |
|---|---|
| Raw size | 2,168,672 bytes |
| ESP image type | ESP32-S3 |
| Project | `DXREADER-ESP32` |
| App version | `1.8.16` |
| Build date | `Apr 10 2025 19:04:37` |
| ESP-IDF | `v5.4.1-dirty` |
| App descriptor magic | `0xabcd5432` |
| Secure version | `0` |
| ELF SHA-256 in app descriptor | `06a95ad1345c3bdd8075dc92ce07aef3f1c16771f2e644bdbfda78826605fcb9` |
| ESP image checksum/hash | valid by `esptool.py image_info` |

Segment layout from the decompressed `v1.8.16` reader image:

| Segment | Load address | Length | Role |
|---:|---:|---:|---|
| 1 | `0x3c180020` | `0x701f0` | DROM |
| 2 | `0x3fca2300` | `0x05db4` | DRAM |
| 3 | `0x40374000` | `0x0a044` | IRAM |
| 4 | `0x42000020` | `0x1785ac` | IROM |
| 5 | `0x4037e044` | `0x14214` | IRAM |
| 6 | `0x600fe000` | `0x00100` | RTC/peripheral region |
| 7 | `0x600fe100` | `0x00020` | RTC/peripheral region |

Clean-room conclusion: the old hex folder adds one useful confirmation:
the missing `v1.8.16` unpacked reader app is recoverable from the original TAR
and was already present in the hex folder as a valid zlib stream. The other hex
files do not add new partition-table or payload evidence because they are empty,
duplicated, or invalid due to retained offset bytes.

## Feature Evidence From Firmware Strings

The firmware string evidence is strong enough to define Phoenix feature
requirements, but not to copy implementation. The recurring feature families
are:

- OV9281-style camera driver and camera calibration.
- Lens/color/glare/temperature compensation concepts.
- Lateral-flow line and ROI measurement.
- Colorimetric and dry-chemistry measurement.
- Kinetic measurement paths.
- Microarray or microfluidic spot-field concentration.
- Time-resolved/fluorescence-related modes.
- DataMatrix and later 1D barcode evidence.
- Cartridge metadata across multiple historical versions.
- NFC/RFID cartridge read/write behavior.
- Battery/charger monitoring.
- User-visible LED/case LED effects plus camera-synchronized illumination.
- USB serial, BLE, Wi-Fi, MQTT/cloud, and OTA flows.
- File/log/config storage and factory/reset/update audit behavior.

The most important product implication is that the original evolved from a
standalone LFT reader into a multi-modal reader: immunoassay/LFT, colorimetry,
dry chemistry, kinetic assays, fluorescence/TRF, and microarray-like spot
fields. Phoenix already has clean-room modules for those categories; the
remaining work is hardware calibration and real-device validation.

## Cross-Folder Conclusions

1. The folder is sufficient to reconstruct architecture and requirements:
   two ESP32-S3 controllers, reader/display split, camera plus illumination,
   battery charger, cartridge/NFC metadata, local storage, host API, and OTA.
2. The folder is not sufficient to guarantee a finished production device:
   exact PCB pinout, camera module, display/touch module, NFC chip, optics,
   LED currents, battery/fuel-gauge details, and per-unit calibration still
   need physical validation.
3. The certificates are useful for supplier history, not enough for a new
   2026 clone certification package.
4. The CE/RED/IVDR validation package is real historical evidence for the
   original product, not transferable certification for Phoenix.
5. The videos prove assembly and QC workflow requirements, especially barcode
   tracking, per-unit calibration, white/color adapter checks, LED checks,
   USB-C flip test, button tests, and final sealed-unit test.
6. The host-app source tree helps reconstruct user workflows and API
   expectations, but Phoenix must keep neutral command names and original code.
7. The old hex work should be treated as an incomplete scratch extraction,
   except for `FIRMWARE_extra.bin`, which is fully verified as the original
   `v1.8.16` S3 reader update image.

## Phoenix Implementation Status Against This Evidence

Already present in the clean-room clone:

- Reader and display ESP32-S3 firmware targets.
- Shared Phoenix protocol/envelope.
- Reader-to-display UART and display OTA bridge.
- Camera, LED, NFC, battery, Wi-Fi, BLE, cloud, RTC, audit, settings, and OTA
  skeletons/backends.
- LFT ROI/line measurement.
- 5PL concentration math.
- Color-chart calibration solver.
- Kinetic LFT, dry chemistry, TRF, and microarray/spot-field modules.
- Cartridge metadata codec with microfluidic family support.
- Host OTA manifest/signing/upload tooling.
- IVDR, SBOM, validation, manufacturing, service, supplier, PMS, UDI, and QMS
  documentation templates.

Main blockers before "real device works" can be claimed:

- Final display/touch hardware and pinout.
- Final camera module and sensor-ID probing.
- Final NFC frontend and transport.
- Actual PCB pinout and power tree.
- Optical fixture, focus, LED current, and exposure tuning.
- Per-unit calibration data captured on assembled hardware.
- End-to-end test on two physical ESP32-S3-WROOM boards.
- EMC/radio pre-scan and production certification work.

## Practical Answer

The folder is strong enough to keep building Phoenix firmware with high
confidence about the architecture and required feature set. It is not enough to
promise that the clone will work on first power-up without hardware iteration.
The most likely outcome is:

- Prototype firmware: achievable with the current evidence.
- Functional lab prototype: likely after pinout, sensor, display, NFC, and
  optical calibration are verified on hardware.
- Production/medical device: only after independent validation, certification,
  QMS records, and clinical/performance evidence for the Phoenix device itself.


---

## Re-check 2026-05-29 (firmware updates revisited)

Re-scanned `01_IGLOO_FIRMWARE/` and `13_ORIGINAL_INSTALLER_BACKUP/` (read-only).

**Inventory confirmed, nothing newer.** 13 S3 update TARs (1.7.29, 1.7.43,
1.8.16, 1.8.17, 1.8.23, 1.8.37, 1.8.60, 1.8.66, 1.8.68, 1.8.77, 1.8.91,
1.8.100) + one legacy F4 (1.7.32). Latest remains **v1.8.100**. The
`v1.8.25` unpacked image still has no matching original TAR.

**Real flash partition table** (from `v1.8.100/esp32_table.raw`, labels only):
`otadata · phy_init · factory · store · store1 · coredump · reserved`.
→ The device persists data in dedicated **`store` / `store1`** partitions
(not a single default `nvs`). This is the ground truth for the Polaris One
production partition design (answers the storage-layout question): a
dedicated data/store area + a backup, plus coredump + reserved, on a 16 MB
budget. (No `ota_0/ota_1` — the updater is the custom component-CRC scheme
below, applied to the `factory` slot.)

**OTA manifest schema** (`v1.8.100/manifest.bin`, structure only — NOT copied):
package UUID, "compatible hardware versions" list, firmware/esp32/bootloader
versions, a "user agreement changed" flag + agreement URL, and per-component
CRCs (Firmware / esp32_factory / esp32_bootloader / esp32_table).
→ Requirement evidence for Polaris One OTA: carry a **compatible-hardware
list** + a **user-agreement-change** signal. (Polaris One already exceeds
this with per-component SHA-256 + ECDSA-P256 signatures instead of plain
CRC.) **Clean-room caution:** the original's agreement/cloud URL
(`dx365.world`) is proprietary and must NOT appear in Polaris One.

**Capability evidence → two genuine Polaris One gaps (requirements):**
1. **Temperature in measurement/calibration.** Strings show cartridge / tube /
   adapter temperature readings and `AssayV4 ... exposition=%u temperature=%u`,
   `CalibrationV4 exposition=%u temperature=%u`. The original carries
   **exposure + temperature** in the assay/calibration record and does
   temperature-aware calibration. Polaris One's assay/calibration model does
   not yet carry exposure/temperature — candidate requirement.
2. **DataMatrix / barcode optical decode.** Strings `PbDataMatrixGroupCommand`,
   `BarCodeFacade bar(image)` → the original reads a DataMatrix/barcode from
   the camera image (cartridge/lot id), complementing NFC. Polaris One has NFC
   metadata only — candidate requirement (optical cartridge-id fallback).

**Correction to an earlier hunch:** the "hook" strings are
`MAX_DSLP_HOOKS` (deep-sleep callback hooks), NOT a high-dose/prozone hook
feature. No prozone-handling evidence was found in the firmware strings;
prozone remains an analytical-validation item (ANALYTICAL_PERFORMANCE_PLAN
§3.8), not an observed firmware feature.
