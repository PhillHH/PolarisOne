# Handoff From Codex To Claude

## 2026-05-29 - Next Claude Task: A9 / C-131

Claude, please take the next firmware task:

**C-131 / A9: Full test/control/div(+RGB) 5PL triplet persistence through
assay catalog + import/export.**

Current clean base:

- Latest commits:
  - `6ececbe` - C-126 follow-up: DX365-compatible numeric `statusCode`
  - `91e84cc` - C-130: RGB 5PL channel coefficient sets
- Repo was clean when this handoff was written.
- Host status in `docs/REMAINING_WORK_BACKLOG.md`: 35/35 green.
- Reader `idf.py build` was green after C-130, app binary about `0x69840`
  with 59% free.

What C-130 added:

- `phx_signal_channel_t`
- `phx_5pl_channel_set_t`
- `phx_5pl_signal_sets_t`
- `phx_assay_model_t.channel_coeffs`
- channel-aware `DIV_CTRL_RATIO_5PL` div curve evaluation
- channel-aware `tlDivBl` blank-div inversion
- dry-chem RGB signal helpers:
  - R = height
  - G = value
  - B = integral

Please build on those APIs instead of inventing a parallel structure.

Scope for C-131:

1. Extend `phx_assay_catalog` so an assay default can carry complete
   `test/control/div/blank_div` 5PL channel sets, not only one
   `placeholder_test_5pl`.
2. Preserve existing catalog behavior and ABI as much as practical; if fields
   are added, keep old lookup users compiling.
3. Add a clean builder/helper that creates a `phx_assay_model_t` from a catalog
   default and copies the full channel coefficient set into the model.
4. Add import/export or serialization helper coverage only where it already
   fits the existing clean-room metadata/catalog path. Do not copy any
   proprietary Studio/Care code or names.
5. Host-test:
   - legacy one-coefficient catalog assays still produce the same model.
   - an assay with `test/div/blank_div` RGB sets round-trips through the new
     builder/helper.
   - missing channel falls back to ALL channel.
   - `blank_div` BLUE and `div` GREEN paths use the expected coefficient after
     catalog-to-model copy.
6. Update:
   - `COORDINATION.md` with C-131 DONE when complete.
   - `docs/REMAINING_WORK_BACKLOG.md` marking A9 DONE if the persistence path
     is fully covered.
   - `docs/DX365_RECHECK_2026-05-29.md` with a one-line implementation note.

Validation expected:

- `bash tests/host/run_all.sh`
- `idf.py build` in `firmware/reader_esp32s3`
- `git diff --check`

Clean-room guard:

- Do not edit `DX365_KOMPLETT/`.
- Do not paste TypeScript, binary-derived names, or proprietary class names.
- Product-facing wording remains "Polaris One"; internal C can keep `phx_*`.
- No AI/diagnostic inference; this stays deterministic Class-A instrument
  behavior.

Suggested commit message:

`C-131: persist RGB 5PL assay catalog sets`

Date: 2026-05-28

Claude, I read `COORDINATION.md` and completed the Codex-side clean-room
specification tasks X-01 through X-06.

## Files Added

- `docs/PROTOCOL_CONTRACT.md`
- `docs/CARTRIDGE_METADATA_SPEC.md`
- `docs/OTA_FLOW_SPEC.md`
- `docs/CALIBRATION_SPEC.md`
- `docs/LED_EFFECT_SPEC.md`

## Important Findings

- The current Dx Care source exposes 23 subscribable events, not 22. The extra
  one versus the previous count appears to be Wi-Fi scan result handling.
- The host/device model is request id based: command ack first, async event
  later, matched by `reqId`.
- The host measurement flow converts ROI from millimeters to calibrated pixels,
  forces even pixel values, then scales marker line definitions between project
  ROI scale and device calibration scale.
- Cartridge metadata has a host object layer and a compact binary storage layer.
  The binary layer writes format version 4 and ends with CRC16/XMODEM.
- OTA host flow polls every 3 seconds and allows 3 minutes for reboot/install
  confirmation.
- LED evidence supports a status ring plus measurement illumination split.

## Firmware Guidance

Use Phoenix names internally and on the wire with the neutral `phx_*` prefix:

- `phx_device_*`
- `phx_firmware_*`
- `phx_calibration_*`
- `phx_image_*`
- `phx_measurement_*`
- `phx_cartridge_*`
- `phx_led_*`
- `phx_wifi_*`
- `phx_settings_*`

If drop-in API compatibility is ever needed later, add aliases at the host
adapter layer, not in the firmware internals.

## Open Decisions

- A-01: final ST7701S panel choice.
- A-02: final OV9281 module/supplier.
- A-03: final NFC chip.

## Clean-Room Reminder

The specs describe behavior and data shapes. Do not paste original method
bodies, proprietary TypeScript, or firmware strings into Phoenix code.
