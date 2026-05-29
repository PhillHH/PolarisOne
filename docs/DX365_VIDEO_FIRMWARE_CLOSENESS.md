# DX365 Video To Phoenix Firmware Closeness

Date: 2026-05-29

This is a clean-room comparison between the local DX365 video evidence and the
current Phoenix dual-ESP32-S3 firmware.

## Inputs Checked

- Current scan found 51 video files in `DX365_KOMPLETT`.
- SHA-256 dedupe found 17 unique video payloads.
- Main engineering set: assembly videos `Step1-3` through `Step35-37`,
  `Reader QC procedure.mov`, the hardware QC WhatsApp video, old assembly
  video, marketing video, and IVDR/Zoom video.
- Existing extracted frames/contact sheets live under
  `analysis/video_review/`.

## What The Videos Prove About DX365

The videos show that DX365 is not just firmware. It is a tightly coupled
optical/mechanical reader:

- Two ESP32-S3-class boards: reader/control side and display/top side.
- Round display module with late-stage flex connection.
- 18650 Li-ion pack, visible as a cylindrical cell in the inner assembly.
- Optical chamber with camera aperture and multiple large measurement LEDs.
- Manual adhesive, reflective, and baffle placement around the optical path.
- Factory QC uses barcode/session steps, firmware upload, white adapter,
  color adapter, LED-white check, USB-C flip/reconnect check, upper button,
  reset button, and final reader check.
- QC plots show camera/color-field calibration with geometric point arrays and
  R-squared style quality output.

## Current Phoenix Firmware Match

| DX365 video requirement | Phoenix status | Closeness |
|---|---|---:|
| Two ESP32-S3 architecture | Reader + display projects build | High |
| Reader/display UART coordination | Implemented | High |
| Status/display UI states | Implemented skeleton + display build | Medium |
| Round display + touch | ST7701S/FT6x36/GT911 skeletons + touch router | Medium |
| Optical chamber camera path | OV9281 SCCB + LCD_CAM skeletons | Medium-low until real frame capture |
| Measurement LED / status ring split | LED engine + measurement LED API exist | Medium-low; real GPIO/current driver not wired |
| Color chart calibration | Solver + store implemented | Medium; current runtime calibration still uses factory defaults/stubs |
| LFT measurement algorithm | ROI/baseline/peak/5PL pipeline implemented | Medium; runtime still uses synthetic image for MEASURE |
| Dry chemistry / TRF / kinetic / microarray | Analysis modules implemented + host tests | Medium; not yet driven by real cartridge workflow |
| Cartridge metadata | V4 codec + CRC implemented | Medium-high |
| Physical NFC read/write | NFC abstraction/mock only | Low until NFC chip selected |
| Battery/charger | BQ24296-style driver skeleton | Low-medium until board I2C tested |
| Factory QC sequence | 12-step state machine exists | Medium-low; several hardware steps intentionally SKIP today |
| Barcode session tracking | Documented need; not fully wired | Low |
| USB-C flip test | Documented need; not fully wired | Low |
| Button/reset tests | Factory TODO/skeleton level | Low-medium |
| OTA/update path | Strong architecture, manifest/signature/upload path | Medium-high; needs hardware transfer test |
| Audit/QMS evidence | Strong docs + audit log foundation | Medium-high |

## Build Verification Snapshot

- Reader ESP-IDF build passes:
  `phoenix_reader_esp32s3.bin` size `0x5e140`, about 63% free.
- Display ESP-IDF build passes:
  `phoenix_display_esp32s3.bin` size `0x480e0`, about 72% free.

## Important Gaps

1. Real image capture is not yet the normal measurement path. `MEASURE` still
   uses a synthetic grayscale frame before calling the real analysis pipeline.
2. Runtime calibration still performs a stub/adapter sequence and then stores
   factory defaults. The solver exists, but the firmware must capture and solve
   a real adapter frame on the final optical stack.
3. The LED ring backend helper exists, but the reader board config currently
   keeps `PHX_READER_STATUS_RING_DATA_GPIO` negative, so the dummy backend stays
   active unless real GPIO is configured.
4. The factory/QC state machine exists, but barcode/session storage, USB-C flip,
   upper-button, reset-button, and measured-value limits are not yet production
   complete.
5. Final hardware decisions remain open for display pinout, camera module, NFC,
   touch, LED driver/current control, and charger/fuel gauge wiring.
6. Some newer command handlers are compiled but still need final host envelope
   routing before a desktop QC tool can call every new factory/log/assay command.

## Closeness Estimate

Technical software architecture: about 65-75% close to a DX365-like firmware.

Board bring-up on real two-ESP32 hardware: about 35-45% close, because the
firmware builds and has driver skeletons, but the real buses, GPIOs, sensor
frames, display pump, NFC frontend, LEDs, and battery charger still need live
hardware testing.

Factory/QC equivalence from videos: about 45-55% close. The flow is understood
and partly implemented, but not yet a finished operator tool with barcode
tracking, adapter measurements, USB/button/reset checks, and pass/fail limits.

Clinical/measurement equivalence: not yet claimable. The math modules are in
place, including 5PL and multiple assay families, but clinical equivalence needs
real optics, real cartridges, real calibration data, and independent validation.

## Bottom Line

Phoenix is now a credible bring-up firmware, not a finished DX365-equivalent
medical product firmware. It is close enough to flash and start hardware
bring-up on two ESP32-S3 boards, but the next decisive step is real sensor and
QC adapter data from the assembled optical/mechanical unit.
