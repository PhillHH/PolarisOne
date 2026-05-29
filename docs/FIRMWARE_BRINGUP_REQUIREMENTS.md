# Firmware Bring-Up Requirements From DX365 Folder

Date: 2026-05-28

This is the firmware-focused extraction from the DX365_KOMPLETT folder. It turns
the documents, videos, app source, color chart files, and clinical measurement
artifacts into implementation requirements for the clean-room two-ESP32-S3
clone.

## Folder Index

The complete tree was indexed by extension. Firmware-relevant inventory:

- `1071` TypeScript files and `616` TSX files in Dx Care/Dx Studio sources.
- `689` PDFs, `39` DOCX, `57` XLSX, and `151` CSV files across engineering,
  production, BOM, QC, and clinical data.
- `78` BIN files and `15` TAR files; useful for version inventory, not copied
  into this clean-room firmware.
- `47` MP4/MOV videos, including duplicated assembly/QC video sets.
- `300` BMP, `63` JPG, `42` PNG, and `51` RAW files, mostly measurement and
  production evidence.

## Assembly And QC Video Evidence

Primary video set under
`/Users/adrianozuccala/Desktop/DX365_KOMPLETT/06_IGLOO_ASSEMBLY_VIDEOS`:

| Video | Duration | Resolution | Firmware implication |
|---|---:|---:|---|
| `Step1-3.mp4` | 39.57 s | 720x1280 | early mechanical assembly order |
| `Step4-6.mp4` | 33.54 s | 720x1280 | subassembly handling |
| `Step7-8.mp4` | 55.36 s | 720x1280 | camera/display handling checkpoints |
| `Step8-2.mp4` | 148.29 s | 720x1280 | longer optical/mechanical alignment step |
| `Step9-12.mp4` | 125.61 s | 720x1280 | internal cabling and module fit checks |
| `Step13-22.mp4` | 107.45 s | 720x1280 | main body assembly sequence |
| `Step23-24!.mp4` | 27.31 s | 720x1280 | late assembly checkpoint |
| `Step25-26.mp4` | 37.13 s | 720x1280 | final internal assembly |
| `Step27-31.mp4` | 131.27 s | 720x1280 | enclosure/final integration |
| `Step32-34.mp4` | 50.73 s | 720x1280 | final assembly validation |
| `Stept35-37.mp4` | 106.82 s | 720x1280 | final finishing and inspection |
| `Reader QC procedure.mov` | 267.80 s | 2058x1156 | factory firmware/QC/calibration workflow |

Firmware requirement: provide an explicit factory mode with self-test, LED
test, display/touch check, camera capture check, battery check, and calibration
state logging.

Detailed frame-level notes are in
`/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/docs/VIDEO_REVIEW.md`.
The most important added requirements from the videos are barcode/session
storage for bottom/top/camera PCBs, firmware upload status, white and coloured
adapter calibration, status-ring white test, USB-C flip test, upper-button test,
reset-button/boot-reason test, and final reader pass/fail logging.

## Color Chart And Calibration

Color chart drawing text is available in:

- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/04_IGLOO_HARDWARE/color_chart_plates/LEFT_text.txt`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/04_IGLOO_HARDWARE/color_chart_plates/RIGHT_text.txt`

Observed reference color sequence:

| Area | HEX |
|---:|---|
| 0 | `#000000` |
| 1 | `#FFFFFF` |
| 2 | `#755E05` |
| 3 | `#FF00FF` |
| 4 | `#FFFF00` |
| 5 | `#000000` |
| 6 | `#FFFFFF` |
| 7 | `#0000FF` |
| 8 | `#00FF00` |
| 9 | `#FF0000` |
| 10 | `#FFFFFF` |

Important inconsistency: the drawing text says "10 color strips" while the area
list runs from `0` to `10`. The clinical measurement CSV files consistently
contain `10` measured rectangles. Firmware must support a profile value for the
expected patch count rather than hard-code assumptions into the image pipeline.

Clinical color chart CSV extraction:

- `148` files found in the dengue LFT example project.
- Header is always `x,y,w,h,r,g,b`.
- Every file has `10` data rows.
- Observed coordinate/value ranges:
  `x=19456..43021`, `y=4100..61952`, `w=10240..10241`, `h=10240..10752`,
  `r=0..39`, `g=4..30`, `b=7..62`.

Firmware requirement: store calibration as geometry plus a 3x3 color correction
matrix, and persist the raw measured chart values for later audit/debug.

Clone implementation status: `phx_chart_extract_means()` extracts RGB888 patch
means and keeps each patch's expected reference RGB; `phx_chart_solve_matrix()`
solves the 3x3 least-squares correction matrix from those measured/reference
triples; `phx_chart_calibrate()` performs extract-plus-solve through the same
path. Host coverage in `tests/host/test_color_chart.c` checks direct solving,
image extraction, singular-chart rejection, and matrix application.

## Measurement Pipeline

The app sources show this host/device contract:

1. Read or inject cartridge metadata.
2. Convert ROI and marker coordinates from millimeters to pixels using
   calibration `xBias`, `yBias`, and `scaleFactor`.
3. Capture calibrated crop and raw crop.
4. Save `color_chart_info.csv` beside the measurement images.
5. Extract control and test marker intensities.
6. Calculate concentration using cutoff or 5PL algorithms.
7. Return concentrations in control-marker-first, test-marker-after order.
8. Fail measurement if control markers are absent, invalid, or mismatched.

Firmware requirement: split the implementation into reusable modules:

- `camera`: sensor probe, frame capture, exposure/gain control.
- `illumination`: white/red/green/UV timing and PWM/current control.
- `calibration`: chart ROI detection, `xBias/yBias/scaleFactor`, color matrix.
- `metadata`: cartridge schema, NFC storage, USB fallback.
- `analysis`: ROI crop, marker projection, signal extraction, 5PL/cutoff.
- `power`: charger/fuel-gauge state and battery safety checks.
- `factory`: self-test, progress reporting, logs, and failure codes.

## Current Clone Status

Implemented now:

- Dual ESP32-S3 build projects for reader and display firmware.
- UART line protocol between Reader ESP and Display ESP.
- Host USB serial bring-up tool.
- Protocol version `0.3.0`.
- Commands: `HELLO`, `HELP`, `STATUS`, `SELFTEST`, `BATTERY`, `CALIBRATE`,
  `CAPTURE`, `MEASURE`, `NFC_READ`, `LED_TEST`, `PING_DISPLAY`,
  `DISPLAY_IDLE`, `DISPLAY_BUSY`.
- Host JSON envelope also exposes bring-up / QC methods for factory test
  start/status/abort, assay catalog list/get, cartridge mount status, real RTC
  read/write, logs download, WiFi management, and signed OTA upload/apply.
- Reader firmware emits structured JSON events.
- Display firmware tracks states: boot, idle, busy, calibrating, capturing,
  measuring, done, error, and LED test.
- Calibration uses deterministic factory defaults until real chart frames are
  captured.
- Measurement has a synthetic-frame path wired through the real ROI/profile/
  baseline/peak pipeline, ready for real camera frames.
- Cartridge metadata binary codec is implemented with CRC16/XMODEM validation;
  physical NFC read/write remains blocked until the NFC frontend is selected.

Required next hardware work:

- Confirm camera model by reading sensor ID on the real board or mezzanine.
- Confirm ST7701S panel pin mapping and touch controller presence.
- Measure LED channels and map GPIO/PWM/current-driver controls.
- Confirm battery charger/fuel-gauge registers.
- Confirm NFC module and transport.
- Capture first real calibration chart frame and replace stub values with
  measured `xBias`, `yBias`, `scaleFactor`, and color matrix.

## Driver Bring-Up Inventory (2026-05-28, Claude autonomous session)

All clean-room drivers below are compiled into the reader/display builds and
exercised by `SELFTEST`. Each is hardware-independent: when the real board
arrives, only the pin numbers in `app_main()` and the backend hooks need
changing.

| Module | Files | Status | Wiring needed |
|---|---|---|---|
| Phoenix protocol + envelope | `firmware/shared_protocol/phoenix_protocol.h`, `phoenix_envelope.{h,c}` | DONE | none |
| Measurement pipeline | `firmware/reader_esp32s3/main/measurement/phx_measurement.{h,c}` | DONE | feed real OV9281 frame via `phx_image_t` |
| LED engine (priority/effects) | `firmware/reader_esp32s3/main/drivers/phx_led.{h,c}` | DONE | none |
| WS2812 RMT backend | `firmware/reader_esp32s3/main/drivers/phx_led_ws2812.{h,c}` | DONE | confirm data GPIO + ring length, replace `led_dummy_backend` with `phx_led_ws2812_apply` |
| OV9281 camera (SCCB + init) | `firmware/reader_esp32s3/main/drivers/phx_camera.{h,c}` | DONE | confirm SCCB SDA/SCL GPIO, XCLK source, write `capture` backend over LCD_CAM/DVP |
| BQ24296 battery | `firmware/reader_esp32s3/main/drivers/phx_battery.{h,c}` | DONE | confirm I2C bus + GPIOs, optionally wire `/INT` |
| NFC abstraction + mock | `firmware/reader_esp32s3/main/drivers/phx_nfc.{h,c}` | DONE (mock) | replace mock with PN5180 or ST25R3916 transport once A-03 picks |
| Cartridge metadata V4 codec | `firmware/reader_esp32s3/main/metadata/phx_cartridge_metadata.{h,c}` | DONE | none |
| OTA state machine + ESP-IDF backend | `firmware/reader_esp32s3/main/ota/phx_ota.{h,c}`, `phx_ota_backend_idf.{h,c}` | DONE | configure production P-256 public key, build package-signing tool, hardware-test Reader→Display OTA |
| Display OTA receiver | `firmware/display_esp32s3/main/ota/phx_display_ota.{h,c}` | DONE | test Reader→Display OTA on two boards over UART |
| ST7701S display | `firmware/display_esp32s3/main/drivers/phx_display.{h,c}` | DONE | confirm SPI/RGB GPIOs, write LCD_CAM `pump` backend |
| UI render | `firmware/display_esp32s3/main/ui/phx_ui.{h,c}` | DONE | replace placeholder palette+spinner with real screens after first hardware light-up |
| Self-test | `firmware/reader_esp32s3/main/reader_main.c` (`SELFTEST` handler) | DONE | none — already probes every module |

### What `SELFTEST` reports per module

The reader's `SELFTEST` returns a JSON object with one entry per driver. Each
entry has `built` (always `true` for compiled modules), and where applicable
`chip`/`frontend`, `probed` (bool — did the driver successfully exchange data
with hardware?), and `error` (ESP-IDF error code). On a bare board with no
peripherals wired, modules report `built:true, probed:false, error:<code>`.
That is the expected bring-up state and tells the technician which buses are
not responding.

### Module-to-A-question dependency

- `phx_display` still uses placeholder GPIOs in `display_main.c`. A-01 picks
  the final panel and pinout.
- `phx_camera` initialization will return `ESP_ERR_NOT_FOUND` until A-02
  confirms the sensor and a real SCCB transport runs. The driver works with
  any chip that responds at the OV9281 SCCB address; supplier only matters
  for firmware-tuned register tweaks beyond the default init list.
- `phx_nfc` uses the mock backend until A-03 picks PN5180 or ST25R3916. The
  cartridge-metadata read/write path is fully exercised via the mock for
  bring-up validation today.
- `phx_wifi` initializes ESP-IDF station mode and persists credentials, but scan
  result and connection event callbacks still need real access-point testing.
- `phx_ota_backend_idf` verifies manifest authenticity with
  ECDSA-P256/SHA-256 when `require_signature=true`. The raw public key is
  configured as X||Y and the detached signature is raw r||s. Production builds
  must set the public key and disable unsigned dev mode. The companion
  `phx_sig_verify` wrapper is compiled and supports registered uncompressed
  P-256 public keys plus raw r||s signatures over SHA-256(message).
- Reader OTA signature policy is centralized in `phx_board_config.h`:
  `PHX_READER_OTA_REQUIRE_SIGNATURE` and
  `PHX_READER_OTA_PUBLIC_KEY_P256_BYTES`. `phx_boot.c` passes those settings to
  the ESP-IDF OTA backend at startup.
- Host-side OTA packaging is available in `host_tools/phoenix_ota_tool.py`.
  It creates Phoenix manifests from built binaries, computes the firmware's
  canonical manifest digest, generates development P-256 keys, signs raw r||s,
  and verifies signed manifests before upload testing.
- The host JSON envelope now reports real OTA runtime state through
  `phx_firmware_status` and routes `phx_firmware_apply` into `phx_ota_apply()`.
  `phx_firmware_upload` supports bounded JSON-line upload actions:
  `begin` carries flat manifest fields, `chunk` carries up to 512 raw bytes as
  base64, and `finish` verifies and closes the upload. The reader console line
  buffer is 1536 bytes; the current signed Reader+Display package emits 1332
  upload lines with max line length 825 bytes.
- Measurement coverage now includes lateral-flow colorimetric immunoassay,
  kinetic LFT, time-resolved fluorescence, dry chemistry, and microfluidic /
  microarray spot-field analysis. `phx_microarray` uses circular foreground
  means, local background rings, control-spot normalization, and optional 5PL
  quantification per spot.

### Build expectations

Reader and display firmware both build with ESP-IDF v5.x. The optional
`__has_include` guards in `phx_camera.c`, `phx_battery.c`,
`phx_led_ws2812.c`, and `phx_display.c` mean each module degrades to a
no-op shim if the corresponding IDF driver header is missing, so the
modules remain testable host-side.

Current validation snapshot:

- Reader firmware full build passes: `phoenix_reader_esp32s3.bin` size
  `0x60650`, about 62% free.
- Display firmware full build passes: `phoenix_display_esp32s3.bin` size
  `0x480e0`, about 72% free.
- Host codec, concentration, color-chart, measurement-extension
  (kinetic/TRF/dry-chemistry/microarray), and OTA state tests pass. Host OTA
  tool tests pass.

## Module Integration Status (phx_boot aggregator)

A `grep` for `phx_*` calls in `reader_main.c` showed ~13 modules
compiling but never called at runtime. `firmware/reader_esp32s3/main/phx_boot.{h,c}`
groups them into one `phx_boot_init()` call: RTC, audit log + BOOT
event, progress emitter on stdout, cartridge poll FSM, WiFi (then
either `phx_wifi_connect` if creds present or BLE provisioning), cloud
MQTT (if a broker is configured), and the OTA backend bound to a
state machine. `phx_boot_periodic_tick(now_ms)` drives the cartridge
poll and the OTA timeout from any 10 Hz task. The aggregator is
now called by `reader_main` immediately after NVS init. `reader_main`
keeps the calibration store load, NFC mock install, LED engine, display UART,
and host envelope handlers local, while `phx_boot` owns boot audit init,
WiFi/BLE/cloud startup decisions, RTC anchor load, cartridge polling setup,
progress emitter setup, and OTA state-machine creation.

Build expectation: the unconditional `REQUIRES` list is now
`driver esp_timer nvs_flash app_update esp_partition mbedtls
esp_event esp_netif`. `mqtt`, `bt`, and `esp_wifi` are auto-detected
via `__has_include` so the build stays green even when those
components are disabled in `sdkconfig`.
