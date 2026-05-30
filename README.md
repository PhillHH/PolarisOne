# Polaris One — Clean-Room Reader Firmware

**Product name:** Polaris One (the IVD reader instrument). **Firmware/API
namespace:** `phx_*` / `phoenix_*` (internal identifiers, intentionally kept).
Legacy names (DX365, Igloo, Dx Studio, Dx Care, Goodcare) appear in this repo
**only as external source / comparison / import-format references** — never as
the product name. See `docs/PRODUCT_NAMING_POLICY.md`.

Polaris One is a clean-room successor to the legacy DX365 / Igloo Reader, built
as a new dual-ESP32-S3-WROOM reader.

It is intentionally not a copy of any proprietary firmware, app, cloud API,
branding, or protocol. The goal is a functional successor architecture that
can be developed, tested, and certified under its own product identity
(**Polaris One**).

## What Is Included

- `firmware/reader_esp32s3`: Reader/controller ESP32-S3 firmware skeleton.
- `firmware/display_esp32s3`: Display/UI ESP32-S3 firmware skeleton.
- `firmware/shared_protocol`: Tiny shared line protocol constants.
- `firmware/reader_esp32s3/main/metadata`: Cartridge metadata binary codec
  with CRC16/XMODEM validation, ready for NFC or USB fallback storage.
- `host_tools/phoenix_host.py`: USB serial host tool for bring-up tests.
- `host_tools/phoenix_report.py`: result report tool — QR (patient-data-free
  token), PDF download, and network/WiFi printing (raw TCP 9100). Example:
  `python3 host_tools/phoenix_report.py --result run.json --pdf report.pdf --print 192.168.1.50`
  (QR needs `pip install segno`; PDF needs `reportlab`).
- `docs/ARCHITECTURE.md`: System architecture and build path.
- `docs/CLEAN_ROOM_RULES.md`: IP and compliance guardrails.
- `docs/CE_VALIDATION_REVIEW.md`: CE/RED/EMC/safety/software validation review
  of the original Igloo CE release folder.
- `docs/CALIBRATION_SPEC.md`: Clean-room calibration geometry, color chart,
  ROI, marker, and measurement setup requirements.
- `docs/CARTRIDGE_METADATA_SPEC.md`: Clean-room cartridge/NFC metadata schema
  and binary packing requirements.
- `docs/DX365_DOCUMENT_SCAN.md`: Useful DX365 documents and clean-room
  engineering conclusions.
- `docs/DEVICE_API_RECONSTRUCTION.md`: Dx Studio/Dx Care device API shape and
  clean-room command mapping.
- `docs/FIRMWARE_BRINGUP_REQUIREMENTS.md`: Firmware requirements extracted from
  videos, color chart files, QC flow, app source, and clinical data.
- `docs/FIRMWARE_UPDATE_REVIEW.md`: Exact review of the DX365 firmware update
  folders, TAR archives, manifests, CRCs, partition maps, and string evidence.
- `docs/LED_EFFECT_SPEC.md`: Status-ring and measurement-illumination behavior
  for clean-room LED firmware.
- `docs/OTA_FLOW_SPEC.md`: Clean-room firmware update state machine and signed
  package requirements.
- `docs/PART_CERTIFICATE_REVIEW.md`: Supplier certificate and component
  compliance review for the current BOM evidence.
- `docs/PROTOCOL_CONTRACT.md`: Method/event contract for host, reader, and
  display firmware integration.
- `docs/VIDEO_REVIEW.md`: Frame-level assembly/QC video review and factory-mode
  backlog.
- `hardware/PINMAP_TODO.md`: Pinout decisions still required before PCB spin.

## Intended Hardware

- 2x ESP32-S3-WROOM modules.
- Reader ESP: camera, LEDs/illumination, power/battery sensing, USB host link.
- Display ESP: round TFT/touch UI, status LEDs/haptics if desired.
- UART link between Reader ESP and Display ESP.

Best current component direction from the document scan:

- Display: ST7701S 2.1 inch round 480x480 panel, 3SPI + 18-bit RGB,
  40-pin 0.5 mm FPC, optional capacitive touch.
- Camera: unresolved between OV9281 and Supertek/OV2686-family documents; use a
  camera mezzanine until physical hardware confirms the sensor.
- Battery/charger: protected 18650 pack with NTC and BQ24296/BQ24297-style
  charger path.
- Illumination: separate case/status LEDs and measurement LEDs.

## Build

Install ESP-IDF, then build each firmware independently:

```sh
cd firmware/reader_esp32s3
idf.py set-target esp32s3
idf.py build

cd ../display_esp32s3
idf.py set-target esp32s3
idf.py build
```

Flash examples:

```sh
idf.py -p /dev/cu.usbserial-READER flash monitor
idf.py -p /dev/cu.usbserial-DISPLAY flash monitor
```

Host test:

```sh
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER status
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER selftest
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER calibrate
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER capture
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER measure
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER battery
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER nfc-read
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER led-test
```

The host tool also accepts transitional `phx_*` command aliases, for example:

```sh
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER phx_device_status
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER phx_measurement_run
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER phx_battery_read
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER phx_led_indication
```

Envelope-mode host test:

```sh
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER --envelope phx_device_status
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER --envelope phx_measurement_run
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER --envelope phx_cartridge_nfc_read
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER envelope --method phx_settings_read --params-json '{"keys":["locale"]}'
python3 host_tools/phoenix_host.py --port /dev/cu.usbserial-READER envelope --method phx_settings_write --params-json '{"locale":"de-DE","timezone":"Europe/Berlin","wifiEnabled":true}'
```

Host tests — run **all** suites with one command (same script CI uses):

```sh
bash tests/host/run_all.sh
```

It compiles and runs every host-test suite and prints a pass/fail
summary (exit 0 = all green). Set `CC=clang` to match CI exactly. The
individual `cc …` invocations for a single suite still work if you want
to iterate on one module, but `run_all.sh` is the source of truth.

## Next Engineering Inputs Needed

1. Exact camera module pinout and sensor model.
2. Display controller and touch controller model.
3. Battery charger / fuel gauge part numbers.
4. UART pins between the two ESP32-S3 modules.
5. Illumination LED channels and driver topology.
6. Required enclosure constraints and optical path dimensions.

See `docs/DX365_DOCUMENT_SCAN.md` before selecting final parts or routing the
first PCB.
