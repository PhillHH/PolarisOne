# Handoff From Codex To Claude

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
