# Dual ESP32-S3 Reader Architecture

## System Split

```mermaid
flowchart LR
  Host["Desktop / factory host"] <-->|USB CDC serial| Reader["Reader ESP32-S3-WROOM"]
  Reader <-->|UART line protocol| Display["Display ESP32-S3-WROOM"]
  Reader --> Camera["Camera module"]
  Reader --> Illumination["LED illumination"]
  Reader --> Power["Battery charger / gauge"]
  Reader --> Storage["NVS / SPI flash data"]
  Display --> TFT["Round TFT"]
  Display --> Touch["Touch controller"]
```

## Reader ESP Responsibilities

- Owns measurement workflow.
- Captures images.
- Controls illumination.
- Computes basic ROI and signal extraction.
- Stores calibration and cartridge metadata.
- Talks to host over USB serial.
- Sends status/UI commands to Display ESP.

## Display ESP Responsibilities

- Owns local UI.
- Renders status, progress, errors, and prompts.
- Sends user input events back to Reader ESP.
- Remains replaceable: first prototypes can run headless.

## Bring-Up Milestones

1. Flash both ESP32-S3 modules and verify serial logs.
2. Connect Reader TX/RX to Display RX/TX and verify `PING_DISPLAY`.
3. Add display driver and show status text.
4. Add camera driver and capture a frame.
5. Add illumination timing and raw image export.
6. Add ROI extraction and calibration-card correction.
7. Add assay metadata schema and result computation.
8. Add secure OTA and signed audit logs.

## Protocol Choice

The starter uses newline-delimited ASCII commands for bring-up. This is not the
final production protocol. Once pins and hardware are stable, replace it with a
versioned binary or CBOR/Protobuf protocol with CRC and signatures.

