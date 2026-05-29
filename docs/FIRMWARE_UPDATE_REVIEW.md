# DX365 Firmware Update Review

Date: 2026-05-28

This review checks the firmware/update material in
`/Users/adrianozuccala/Desktop/DX365_KOMPLETT` and records what can be used as
clean-room requirements for the dual ESP32-S3 clone.

The source folders checked were:

- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/01_IGLOO_FIRMWARE`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/02_IGLOO_FIRMWARE_ANALYSE`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/13_ORIGINAL_INSTALLER_BACKUP/firmware_archive_originals`
- firmware update manager sources under
  `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/03_IGLOO_SOFTWARE_SOURCE`

Generated evidence files are stored in
`/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/analysis/firmware_update_review`.

## Inventory

- `14` unpacked version directories were found.
- `13` original update TAR archives were found.
- `100` raw/bin firmware artifacts were indexed.
- `v1.8.25` exists as an unpacked folder but no matching original TAR was found.
- `v1.8.100` exists as raw images in the unpacked folder; its original TAR
  contains the normal compressed update files and release notes.
- `v1.8.16` is split: the original TAR is complete, but the unpacked folder is a
  display/boot/table-only fragment with a 6-byte broken manifest.

Normal S3 TAR members:

- `FIRMWARE.bin`: reader/controller app.
- `esp32_factory.bin`: display/UI app.
- `esp32_bootloader.bin`: ESP32-S3 bootloader.
- `esp32_table.bin`: partition table.
- `manifest.bin`: update metadata and CRCs.
- `release_notes.json`: release-note payload.

The old F4 archive adds `esp32_table_enc.bin` and its files are not zlib
streams. The S3 archives are zlib-compressed update payloads; after decompression
they are readable ESP32-S3 images.

## Version Matrix

| Folder | Update version | HW revisions | Reader CRC | Display CRC | Boot CRC | Table CRC | Reader raw | Notes |
|---|---:|---|---|---|---|---|---:|---|
| `v1.7.29` | `1.7.29.0` | CA, CB, DA, DB | `0xce04bdc2` | `0x9536be88` | `0x1344bdde` | `0xfdf1a0a8` | 1,963,456 | first S3 archive in set |
| `v1.7.32_f4` | `1.7.32.0` | AA, AB, AC | `0xc9c510b2` | `0x5a37d9cd` | `0xb553eb45` | `0xce584bee` | encrypted/not zlib | old F4 generation, has encrypted table |
| `v1.7.43` | `1.7.43.0` | CA, CB, DA, DB | `0x2158850d` | `0x14ce83f4` | `0x1344bdde` | `0xfdf1a0a8` | 1,990,080 | same boot/table as `v1.7.29` |
| `v1.8.16` | `1.8.16.0` in TAR | CA, CB, DA, DB in TAR | `0x52ebfbcb` in TAR | `0x928cfef6` | `0xbb5f400e` | `0xc0d5dc89` | 2,168,672 in TAR | unpacked folder is incomplete/broken |
| `v1.8.17` | `1.8.17.0` | CA, CB, DA, DB | `0xf0f056c7` | `0x928cfef6` | `0xbb5f400e` | `0xc0d5dc89` | 2,169,840 | display/boot/table match `v1.8.16` TAR |
| `v1.8.23` | `1.8.23.0` | CA, CB, DA, DB | `0xe392ad6e` | `0x2a5920a3` | `0x2ada5931` | `0xb09d07a2` | 2,177,568 | partition layout changes to stable 16 MB map |
| `v1.8.25` | `1.8.25.0` | CA, CB, DA, DB | `0x9f1f55b9` | `0xe8782bb8` | `0x2ada5931` | `0xb09d07a2` | 2,177,424 | unpacked only, no original TAR found |
| `v1.8.37` | `1.8.37.0` | CA, CB, DA, DB | `0xa18b41c6` | `0x35a45e20` | `0x0a550261` | `0xb09d07a2` | 2,184,688 | bootloader becomes stable through latest |
| `v1.8.60` | `1.8.60.0` | CA, CB, DA, DB | `0x300c3baa` | `0x0a6fe4e5` | `0x0a550261` | `0xb09d07a2` | 2,213,744 | reader grows, same partition map |
| `v1.8.66` | `1.8.66.0` | CA, CB, DA, DB, DC | `0xaead9c06` | `0xc66f4dda` | `0x0a550261` | `0xb09d07a2` | 2,220,304 | DC hardware revision added |
| `v1.8.68` | `1.8.68.0` | CA, CB, DA, DB, DC | `0xde4ad92d` | `0xc66f4dda` | `0x0a550261` | `0xb09d07a2` | 2,219,888 | same display as `v1.8.66` |
| `v1.8.77` | `1.8.77.0` | CA, CB, DA, DB, DC | `0xa1b158a4` | `0xc66f4dda` | `0x0a550261` | `0xb09d07a2` | 2,206,432 | same display as `v1.8.66/68` |
| `v1.8.91` | `1.8.91.0` | CA, CB, DA, DB, DC | `0x80504065` | `0xb6c32373` | `0x0a550261` | `0xb09d07a2` | 2,076,432 | anomalous shrink/stripped logging |
| `v1.8.100` | `1.8.100.0` | CA, CB, DA, DB, DC | `0x4b42cc10` | `0xb6c32373` | `0x0a550261` | `0xb09d07a2` | 2,216,192 | latest in folder, display same as `v1.8.91` |

## Manifest Findings

The S3 manifest is a small binary key/value structure. The parsed fields include
update version, UUID, user agreement flag, agreement URL, hardware revisions,
reader/display/boot/table CRCs, and boot/display metadata. Most S3 manifests are
`532` bytes. They grow to `534` bytes when `DC` hardware support is added and to
`535` bytes for `v1.8.100`.

Important manifest details:

- `user_agreement_changed` is `False` for every parsed update.
- `agreement_url` is consistently `https://dx365.world/`.
- S3 `esp32_version` and `bootloader_ver` are `0.0.0`; the F4 archive uses
  explicit values `esp32_version=2.1.7.49` and `sboot_version=0.1.28.0`.
- The F4 manifest is larger (`729` bytes) and references `esp32_table_enc.bin`.
- The unpacked `v1.8.16/manifest.bin` is only 6 bytes (`14 02 00 00 02 46`) and
  cannot describe the update; the original TAR manifest is valid.

## Reused Components

Reader application CRCs are unique per usable version. Other components are
reused:

- Display CRC `0xc66f4dda`: `v1.8.66`, `v1.8.68`, `v1.8.77`.
- Display CRC `0xb6c32373`: `v1.8.91`, `v1.8.100`.
- Bootloader CRC `0x1344bdde`: `v1.7.29`, `v1.7.43`.
- Bootloader CRC `0x2ada5931`: `v1.8.23`, `v1.8.25`.
- Bootloader CRC `0x0a550261`: `v1.8.37` through `v1.8.100`.
- Partition table CRC `0xfdf1a0a8`: `v1.7.29`, `v1.7.43`.
- Partition table CRC `0xb09d07a2`: `v1.8.23` through `v1.8.100`.

This means later updates mostly change the reader app. The display app is
unchanged across several reader releases.

## Partition Tables

The earliest S3 partition table (`v1.7.29`/`v1.7.43`) is a smaller map:

| Name | Offset | Size |
|---|---:|---:|
| `nvs` | `0x9000` | 16K |
| `otadata` | `0xd000` | 8K |
| `phy_init` | `0xf000` | 4K |
| `factory` | `0x10000` | 4M |
| `store` | `0x410000` | 3M |
| `coredump` | `0x710000` | 64K |
| `reserved` | `0x720000` | 128K |

From `v1.8.23` onward the table is stable and clearly assumes a 16 MB flash
layout:

| Name | Offset | Size |
|---|---:|---:|
| `nvs` | `0x9000` | 16K |
| `otadata` | `0xd000` | 8K |
| `phy_init` | `0xf000` | 4K |
| `factory` | `0x10000` | 5M |
| `store` | `0x510000` | 3M |
| `store1` | `0x810000` | 1M |
| `coredump` | `0x910000` | 64K |
| `reserved` | `0x920000` | 128K |

Clean-room implication: use a 16 MB ESP32-S3-WROOM module or redesign the flash
map deliberately. The original does not use A/B OTA app slots in this table;
updates appear to replace the factory app area and keep file/log storage in
SPIFFS-like partitions.

## Release Notes

The S3 release notes are not version-specific. The same SHA-256 hash is used by
all S3 TAR archives checked:

`1c3c2a901f0d18a0582b5c967d7d333fa9813d3da987f110cf891a8b61a02af5`

The content claims release `1.5.0` dated `29.03.2021`, even for newer
`1.8.x` firmware. The F4 archive has a different release-note hash, but it is
also a generic note. Release notes are therefore not reliable for reconstructing
actual firmware changes.

## ESP Image Evidence

`esptool image_info` on the latest raw images confirms:

- Reader app project: `DXREADER-ESP32`.
- Reader app version: `1.8.100`.
- Reader compile time: `Feb 19 2026 11:25:04`.
- Display app project: `dx365-reader-display`.
- Display internal app version on latest package: `1.8.4`.
- Display compile time on latest package: `Jan 25 2026 21:55:50`.
- Latest bootloader compile time: `Jun 27 2025 11:48:22`.
- ESP-IDF strings show `v5.5.1-dirty` for latest reader/display apps and
  `v5.4.1-dirty` for the latest bootloader.
- ESP32-S3 image headers report 16 MB flash, DIO mode, 80 MHz flash frequency.
- Latest reader and display images report `Secure version: 0`.

The update files are plaintext/zlib-compressed images. No live eFuse state was
checked, so the files alone do not prove the security state of an actual
device. They do show that the S3 update payloads in this folder are readable and
not encrypted like the old F4 package.

## Reader Firmware Feature Evidence

String analysis of the reader image gives a clear functional map:

- Camera driver evidence points to `OV9281`, not `OV2686` or `SHWX01`.
- The app contains DataMatrix/libdmtx evidence.
- Later builds contain 1D barcode/ZXing evidence, including `ODRowReader` and
  `PatternMatchVariance` from `v1.8.91` onward.
- MQTT/AWS OTA evidence is present, including job topic, data stream, publish,
  subscribe, unsubscribe, and status handling strings.
- Protobuf command classes cover version, file system, system, LED, battery,
  image read, RTC, LFT info, concentration, ROI/line calculation, PR state, DC
  config, user settings, file-by-type, microarray concentration, immediate
  settings, kinetic LFT, session, and ESP commands.
- The reader reaches `service.dx365.world` for calibration-related traffic.
- USB/TinyUSB evidence is present.

Reader string summary:

| Version | String lines | String bytes | MQTT hits | DataMatrix/barcode hits | OD hits | Pattern hits | Protobuf classes |
|---|---:|---:|---:|---:|---:|---:|---:|
| `v1.7.29` | 8,846 | 265,582 | 1 | 6 | 3 | 0 | 120 |
| `v1.7.43` | 8,533 | 228,927 | 1 | 6 | 3 | 0 | 120 |
| `v1.8.17` | 10,054 | 292,107 | 5 | 6 | 3 | 0 | 126 |
| `v1.8.23` | 10,111 | 293,916 | 5 | 6 | 3 | 0 | 126 |
| `v1.8.25` | 10,129 | 294,309 | 5 | 6 | 3 | 0 | 126 |
| `v1.8.37` | 10,176 | 295,891 | 5 | 6 | 3 | 0 | 126 |
| `v1.8.60` | 10,257 | 302,335 | 5 | 6 | 3 | 0 | 126 |
| `v1.8.66` | 10,343 | 304,227 | 5 | 6 | 3 | 0 | 126 |
| `v1.8.68` | 10,346 | 304,244 | 5 | 6 | 3 | 0 | 126 |
| `v1.8.77` | 10,133 | 292,871 | 5 | 6 | 3 | 0 | 126 |
| `v1.8.91` | 8,482 | 228,507 | 5 | 8 | 4 | 2 | 126 |
| `v1.8.100` | 10,415 | 307,655 | 5 | 8 | 4 | 2 | 126 |

`v1.8.91` is unusual: the raw app shrinks strongly and the visible strings drop
by about 1,600 lines versus nearby builds, but feature indicators remain. This
looks like a stripped or reduced-log build. `v1.8.100` restores much of the
visible logging while keeping the same display binary as `v1.8.91`.

## Clean-Room Firmware Implications

These files are useful as requirements evidence, not as code to copy.

For our dual ESP32-S3 clone, the important requirements are:

- Use ESP32-S3-WROOM modules with 16 MB flash if we want a similar storage
  budget.
- Keep reader and display firmware separate.
- Implement a reader-centered command API for camera, LED, battery, RTC, file
  storage, cartridge/LFT metadata, concentration, calibration, user settings,
  session, and system state.
- Treat `OV9281` as the strongest firmware-side camera clue; still verify the
  physical module by sensor ID before locking the PCB.
- Include DataMatrix and 1D barcode decoding in the reader firmware or host
  toolchain.
- Design a signed OTA path for the clone instead of reusing the original update
  package format.
- Preserve local storage for logs, measurements, configuration, and crash
  dumps.
- Do not depend on original release notes; use binary/manifest diffs and real
  hardware tests.

The folder is strong enough to define the architecture and feature backlog. It
is not enough by itself to guarantee a production-ready firmware, because the
remaining blockers are physical: camera pinout/sensor ID, display/touch init,
LED driver channels, charger/fuel-gauge registers, NFC transport, optics, and
calibration constants measured on our own hardware.
