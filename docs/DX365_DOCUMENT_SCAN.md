# DX365 Document Scan For Clean-Room Clone

Date: 2026-05-28

This is a working index of the DX365_KOMPLETT material that is useful for a
clean-room dual ESP32-S3-WROOM successor. It records engineering conclusions
and verification gaps. It must not be treated as permission to copy proprietary
firmware, artwork, brands, cloud endpoints, or private protocol wire formats.

## Highest-Value Documents

| Area | Local source | Why it matters |
|---|---|---|
| Overview | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/00_START_HIER/ENGINEER_BRIEFING.md` | Confirms dual-ESP architecture, high-level firmware modules, BOM leads. |
| BOM | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/00_START_HIER/BOM_und_LIEFERANTEN.md` | Summarizes mechanical, electronic, battery, display, camera, and supplier data. |
| Purchase BOM | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/05_IGLOO_BOM_LIEFERANTEN/Copy of Purchase.xlsx` | Confirms practical component IDs and quantities. |
| Software architecture | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/08_IGLOO_PRODUCTION/annex_2_2_vertragsanlage/Igloo Reader Pro - general documents/Dx365 Software and Algoritmes Description (1).docx` | Confirms main firmware plus display firmware, UART between them, USB/BLE host APIs, camera/LED/power/NFC responsibilities. |
| Firmware analysis | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/02_IGLOO_FIRMWARE_ANALYSE/berichte/ANALYSE_BERICHT.txt` | Confirms ESP32-S3 target, ESP-IDF, partition style, driver classes, BQ24296, OV9281 symbols, UART/protobuf architecture. |
| Firmware deep analysis | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/02_IGLOO_FIRMWARE_ANALYSE/berichte/DEEP_ANALYSIS_REPORT.md` | Adds hardware inference: OV9281, NFC over UART, battery manager, LED effects. |
| Display datasheet | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/08_IGLOO_PRODUCTION/annex_2_2_vertragsanlage/X Assembly components spec/17. QT021WVC02-DISPLAY/1_QT021WQI-B40+TP).pdf` | 2.1 inch round 480x480 ST7701S TFT, 40-pin 0.5 mm, 3SPI+18RGB, touch pins. |
| Display alternative | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/05_IGLOO_BOM_LIEFERANTEN/lieferanten_zertifikate/Technikal Zertifaction 2/DISPLAY/Display lilygo ER-TFT021_Datasheet.pdf` | EastRising ER-TFT021-1 appears electrically similar: 480x480, ST7701S, 3SPI+18RGB, capacitive touch option. |
| Camera drawing | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/05_IGLOO_BOM_LIEFERANTEN/lieferanten_zertifikate/Supertek Camera/Supertek camera module/SHWX01-Model 20220113.pdf` | Shows Supertek camera drawing with OV2686-family markings and voltage clues. |
| Product spec | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/05_IGLOO_BOM_LIEFERANTEN/lieferanten_zertifikate/Product_Specification.pdf` | Older system-level spec; useful but conflicts with later S3/BOM data in places. |
| PCB drawings | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/04_IGLOO_HARDWARE/PCB_drawings/` | Mechanical/fabrication drawings for main display PCBA, bottom PCBA, flex PCB. Not full schematics. |
| Assembly | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/06_IGLOO_ASSEMBLY_VIDEOS/DX365 Reader Assembly Instruction.pdf` | Shows assembly order, camera-board handling, battery fixation, display-to-main-PCB step. |
| QC | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/08_IGLOO_PRODUCTION/annex_2_2_vertragsanlage/Igloo Reader Pro - general documents/Assembly and QC instructions/DXD-DV-100-00-Device QC-INSTRUCTION.pdf` | Defines useful factory test sequence: firmware load, calibration adapters, LED ring check, display/touch check. |
| Color chart | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/04_IGLOO_HARDWARE/color_chart_plates/LEFT_text.txt` and `RIGHT_text.txt` | Gives calibration plate geometry and color strip order; useful for our own calibration target design. |
| Existing Phoenix | `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/11_PHOENIX_EIGENES_NACHFOLGER_PROJEKT/` | Contains successor app/firmware ideas; treat as design inspiration, not drop-in production code. |

## Engineering Conclusions

### Controller Split

- Use two ESP32-S3-WROOM modules.
- Reader ESP owns camera, illumination, power, cartridge/NFC, calibration,
  result calculation, storage, USB host link, and the command authority.
- Display ESP owns local UI, display/touch, prompts, error display, and
  measurement workflow presentation.
- A UART link between Reader and Display is confirmed by the source documents
  as the correct architectural direction.

### Display Candidate

- Candidate: QT021WVC02-B1323A or EastRising ER-TFT021-1.
- Panel: 2.1 inch round TFT, 480 x 480.
- Driver: ST7701S.
- Interface: 3-wire SPI control plus 18-bit RGB data.
- Connector: 40-pin, 0.5 mm pitch.
- Backlight: LED string, approximately 80 mA at around 3.2 V in the ER-TFT021
  datasheet.
- Touch: documents are inconsistent. The pinout exposes TP_INT, TP_SDA,
  TP_SCL, TP_RESET, and TP_VCI, while one module summary says "without touch".
  Prototype should route the touch pins and make touch optional.

### Camera Candidate

There is a real documentation conflict:

- BOM/drawing path points to Supertek SHWX01-style camera module.
- The camera drawing includes OV2686-family markings, 1600 x 1200 resolution,
  2.8 V plus 1.8 V rails, and an optical length note around 3.7 cm.
- Firmware strings and class names identify OV9281Driver and OV9281Config.

Clean-room decision: design the first reader PCB with a camera mezzanine/FPC
adapter so OV9281 and OV2686/OV2640-style DVP modules can be evaluated before
committing to one sensor.

### Battery And Charger

- Current BOM points to a 3.7 V 2600 mAh 18650 pack with PCM/NTC.
- Older product specification mentions 2000 mAh EEMB pack.
- Firmware symbols point to TI BQ24296-family battery charger management.

Clean-room decision: use a standard protected 18650 pack with NTC and a
BQ24296/BQ24297-style charger/fuel-management path, but verify the exact
charger schematic independently.

### Illumination

- System documents mention green, red, and UV illumination.
- Firmware analysis includes separate camera LED and case LED concepts.
- Product/QC docs require white LED ring visual check.

Clean-room decision: split LEDs into two systems:

- Case/status ring: addressable RGB LEDs or RGB LED driver.
- Measurement illumination: separately switched/PWM white, red/green, and UV or
  violet channels with fixed current drivers and camera-sync timing.

### NFC / Cartridge Metadata

- Firmware analysis points to NFC support over UART.
- System docs describe cartridge/test metadata read from inserted lateral flow
  assay media.

Clean-room decision: include an optional UART/I2C NFC module footprint, but keep
the first prototype able to run with JSON/CBOR metadata over USB until NFC is
validated.

### PCB Availability

The scan found PDF drawings for PCB shape/fabrication, but no native KiCad,
Altium, Eagle, ODB++, IPC356, drill, or Gerber files by extension in the
DX365_KOMPLETT tree. The PCB PDFs are useful for board outlines and mechanical
constraints, not enough to manufacture an electrical clone directly.

## Prototype Hardware Direction

Use this for the first clean-room board:

- Reader ESP32-S3-WROOM-1-N8R8 or equivalent with PSRAM.
- Display ESP32-S3-WROOM-1-N8R8 or equivalent with PSRAM.
- ST7701S round 480x480 RGB display with optional capacitive touch.
- Camera mezzanine supporting at least one OV9281 module and one OV2686/OV2640
  DVP module.
- BQ24296/BQ24297-style charger with protected 18650 pack and NTC.
- Addressable RGB status ring.
- Dedicated constant-current measurement LEDs.
- Optional NFC reader footprint.
- USB-C for flashing, charging, and host commands.

## Immediate Firmware Work Items

1. Keep current Reader-to-Display UART bring-up protocol for early testing.
2. Add a display abstraction with ST7701S 3SPI+18RGB as the first backend.
3. Add a camera abstraction with sensor-ID probing and interchangeable drivers.
4. Add LED timing abstraction independent from case/status LEDs.
5. Add battery charger abstraction for BQ24296/BQ24297-like I2C devices.
6. Add a calibration target model using our own color target asset.

