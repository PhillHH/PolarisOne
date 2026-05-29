# DX Care Reader Flow Review

Date: 2026-05-29

Clean-room note: this review records observed behavior and data contracts from
the Dx Care application. It does not copy proprietary source into Phoenix.

## Why Dx Care Matters

Dx Studio is mainly the assay/calibration authoring side. Dx Care is closer to
the real reader workflow: it configures devices, reads cartridges, resolves
missing calibration metadata, starts measurements, downloads logs, and manages
Wi-Fi. For Phoenix firmware, Care is therefore the strongest host-side evidence
for the reader service API.

## Reader-Near Functions Observed

Device settings:
- Auto firmware update flag.
- Wi-Fi enabled flag.
- Base indication color.
- Device display name.
- Advanced/extended log confirmation flag.
- QC date through the QC settings read path.

Reset and clear:
- Reset command `1`: reset all device settings.
- Reset command `2`: reset network settings.
- Cartridge metadata storage clear: clear cached LFT/cartridge metadata from
  the reader.

Wi-Fi:
- Read current state, SSID/IP/RSSI/channel and credential presence.
- Set credentials.
- Connect, disconnect, clear credentials.
- Enable scanning and receive scan result events.

Logs:
- Manual log bundle downloads device logs and application logs without removing
  reader logs.
- Background daemon checks every two minutes and downloads reader logs with
  removal enabled, then queues cloud upload when S3 configuration is present.

Cartridge NFC/storage:
- Care first calls the NFC read path with coordinate calibration.
- If the cartridge already contains full metadata, Care processes it directly.
- If NFC contains only an identifier, Care downloads calibration metadata from
  the cloud, decodes the base64 binary, stores that binary on the reader, and
  retries NFC read until full metadata is available.
- Error handling distinguishes unsupported metadata version, NFC read timeout,
  and invalid concentration response size.

Measurement:
- Clinic measurement calls concentration after cartridge metadata is checked and
  incubation time has elapsed, or immediately in instant mode.
- Progress is subscribed every 100 ms while concentration is running.
- Result ordering is controls first per strip, then assays per strip.
- A measurement fails if the result count is not
  `control_marker_count + assay_count`, if controls are invalid, or if test
  marker results are missing.

Metadata export details:
- Multi-calibration cartridges can produce one assay entry per calibration
  study/temperature.
- Calibration study coefficients override global assay coefficients.
- The assay `expiration` byte is reused by the observed export path to carry
  calibration temperature.
- Cartridge type and detection type are packed into one byte:
  cartridge family in bits 3..4 and detection family in bits 0..2.

## Phoenix Comparison

Already present in Phoenix:
- Public `phx_*` protocol names for settings, Wi-Fi, logs, reset, NFC read/write,
  cartridge storage and concentration.
- Wi-Fi manager skeleton with persisted credentials and status reporting.
- Settings NVS store with defaults.
- Audit log export path.
- Cartridge metadata V4 codec with CRC validation.
- Measurement/concentration modules including colorimetric, dry chemistry,
  microfluidic and fluorescence-related paths.

Firmware gaps closed:
- `phx_cartridge_store_binary` and `phx_cartridge_nfc_write` now accept
  Care-style `binaryMetadata` byte arrays or base64 payloads.
- The binary is validated through the Phoenix V4 cartridge codec before storage.
- NFC read now reports tag presence, decoded metadata summary, byte counts and
  decode status instead of only a codec self-test stub.
- `phx_cartridge_clear_storage` clears the mock cartridge metadata store and
  resets cartridge mount state.
- Host console input was enlarged so Care-style byte arrays can fit in one JSON
  request during bring-up.
- C-132 adds a clean compatibility map for the observed Care legacy errors:
  unsupported cartridge metadata version, NFC timeout, unreadable cartridge
  data, expired cartridge, cartridge mismatch, and missing control line now map
  to stable Phoenix `error.code` values while optional `error.compat` metadata
  preserves the legacy number/alias for host adapters.

Remaining gaps before a comparable reader workflow:
- Add host-side cloud calibration cache policy for identifier-only cartridges.
- Exercise concentration result ordering against generated multi-strip metadata.
- Replace the mock NFC backend with the selected frontend chip driver and real
  tag capacity limits.
- Validate dry chemistry, microfluidic and fluorescence pipelines with bench
  data before any clinical claim.
