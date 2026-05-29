# OTA Flow Spec

Date: 2026-05-28

This spec describes the update behavior Phoenix should implement. It combines
the app-level update flow with the firmware-package review in
`docs/FIRMWARE_UPDATE_REVIEW.md`.

## Observed Host Flow

The host update manager uses this sequence:

1. On device connection, read device update status.
2. If no install is active, check the remote manifest for the hardware family.
3. If a newer version is available, show a notification or auto-download.
4. Download the update file to a temp path.
5. Subscribe to progress for a generated `reqId`.
6. Upload the update to the device with that `reqId`.
7. Apply the firmware immediately or mark it delayed.
8. Poll update status every `3000` ms.
9. Allow up to `180000` ms for reboot/install confirmation.
10. On success, read release notes and clear update state.

Observed host-side timers:

- update check interval: 1 hour.
- failed check retry: 10 minutes.
- skipped version duration: 24 hours.
- status polling: 3 seconds.
- reboot/install timeout: 3 minutes.

Observed update status values:

- `SUCCESS`
- `PROGRESS`
- `DELAYED`
- `FAIL`

Observed host UI states:

- `STARTED`
- `DOWNLOADING`
- `UPLOADING`
- `INSTALLING`
- `SUCCESS`
- `ERROR_DOWNLOADING_FILE`
- `ERROR_UPLOADING_FILE`
- `ERROR_GENERAL`

## Original Package Evidence

The S3 update TARs contain:

- reader app image.
- display app image.
- bootloader image.
- partition table.
- binary manifest.
- release notes.

The S3 payloads are zlib-compressed ESP32-S3 images. The latest reviewed images
report 16 MB flash, DIO mode, 80 MHz flash, and secure version 0. The original
partition table uses one factory app partition plus storage partitions, not a
normal ESP-IDF A/B OTA slot layout.

Phoenix should not reuse the original package format directly. Use a Phoenix
manifest and signed images.

## Phoenix State Machine

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Checking: device connected or periodic check
    Checking --> Idle: no newer version
    Checking --> Available: newer version
    Available --> Downloading: user or auto update
    Downloading --> Uploading: package downloaded
    Downloading --> Error: download failed
    Uploading --> Verifying: upload complete
    Uploading --> Error: upload failed
    Verifying --> ReadyToApply: signature and manifest valid
    Verifying --> Error: invalid package
    ReadyToApply --> Installing: apply now
    ReadyToApply --> Delayed: apply later
    Delayed --> Installing: trigger install
    Installing --> RebootWait: reboot requested
    RebootWait --> Success: version confirmed
    RebootWait --> Error: timeout or fail status
    Success --> Idle: cleanup
    Error --> Idle: acknowledged or reset
```

## Phoenix Package Manifest

Recommended manifest fields:

- `format`: Phoenix package format version.
- `product`: product id.
- `hardware`: supported hardware revisions.
- `version`: semantic firmware version.
- `min_version`: optional minimum version for upgrade.
- `created_at`: ISO timestamp.
- `reader`: image metadata.
- `display`: image metadata.
- `bootloader`: optional bootloader metadata.
- `partition_table`: optional partition metadata.
- `storage_migrations`: optional list.
- `release_notes`: hash or embedded locale map.
- `signature`: detached signature over all manifest fields except signature.

Implemented Phoenix signature profile:

- Digest preimage starts with ASCII magic `PHXOTAM1`.
- Numeric fields are little-endian; strings and SHA-256 fields are fixed-width
  exactly as represented in `phx_ota_manifest_t`.
- The digest is SHA-256 over the canonical manifest fields only; the detached
  signature is not included in the digest.
- Production authenticity uses ECDSA-P256/SHA-256.
- Public key format in firmware config: raw 64-byte `X||Y`.
- Signature format on the package: raw 64-byte `r||s`.
- `phx_ota_verify_manifest_signature()` exists so a signed build can verify the
  manifest before `begin_upload` starts any component writer.

Host tooling:

- `host_tools/phoenix_ota_tool.py make-manifest` creates Phoenix manifests from
  Reader/Display/bootloader/partition-table binaries and writes each image size
  plus SHA-256.
- `digest` prints the exact canonical SHA-256 digest that firmware verifies.
- `generate-key` creates a development ECDSA-P256 keypair and exports the raw
  X||Y public key bytes needed by firmware config.
- `sign` writes a raw r||s detached signature or embeds it into a signed
  manifest JSON object.
- `verify` validates a signed manifest against a raw X||Y key, key hex, or PEM
  public key.
- `emit-upload` converts a manifest plus component binaries into the JSON
  envelope stream accepted by `phx_firmware_upload`.

Runtime host envelope transport:

- `phx_firmware_status` reads the live `phx_ota` state machine owned by
  `phx_boot` and returns status, phase, progress, current version, and
  lastError.
- `phx_firmware_apply` accepts `mode:"delayed"` or `mode:"now"` and calls the
  OTA state machine. The ESP-IDF backend schedules `esp_restart()` briefly after
  a successful `now` apply so the JSON response can flush first.
- `phx_firmware_upload` accepts three JSON-line actions:
  - `begin`: flat manifest fields (`product`, `version`, `minVersion`,
    `readerSize`, `readerSha256`, etc.) plus optional raw r||s `signature` hex.
  - `chunk`: `component`, `offset`, and base64 `data`; firmware accepts up to
    512 raw bytes per chunk.
  - `finish`: optional `signature` hex, then SHA-256/component finalization.
- The reader host console line buffer is 1536 bytes. Current signed
  Reader+Display packages stay under that limit with the default 512-byte raw
  chunk size.

Per-image metadata:

- component name.
- target chip.
- flash offset.
- image size.
- SHA-256.
- secure version.
- compression.
- rollback policy.

## Device-Side Requirements

- Accept an upload only when battery and power state are safe.
- Store upload into a staging area before applying.
- Verify manifest signature before writing any app partition.
- Verify SHA-256 after every write.
- Keep an update journal with `reqId`, component, offset, bytes written, and
  result.
- Refuse downgrade unless explicitly allowed.
- Refuse wrong hardware revision.
- Refuse wrong product id.
- Expose progress as a fraction and current phase.
- Keep a recoverable boot path if a display update fails.

## Reader And Display Strategy

Phoenix uses two ESP32-S3 modules. The reader should own the update session and
coordinate display update over the reader-display link.

Recommended order:

1. Reader validates full package.
2. Reader sends display image to display ESP.
3. Display writes and verifies its staged image.
4. Reader writes its own staged image.
5. Reader requests display reboot into new firmware.
6. Reader reboots.
7. Host confirms both versions.

If the display update fails, reader firmware should stay operational and report
`display_update_failed`.

## Release Notes Policy

The original release notes in the reviewed S3 packages are generic and not
version-specific. Phoenix should generate release notes from its own build
metadata and never trust package text as proof of actual changes.
