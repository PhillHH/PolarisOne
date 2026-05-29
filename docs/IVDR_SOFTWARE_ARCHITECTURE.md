# Phoenix IVD Reader — Software Architecture Specification

**Standard:** IEC 62304:2006 + Amd.1:2015 §5.3.
**Status:** Template / skeleton.
**Linked documents:** `IVDR_SOFTWARE_LIFECYCLE.md`, `IVDR_RISK_FILE.md`.

## 1. System Overview

```
┌───────────────────────┐         ┌────────────────────────┐
│   Host (PC / phone)   │         │   Cloud (MQTT broker)  │
│   USB JSON envelope   │         │  Topic phx/<id>/...    │
└─────────┬─────────────┘         └────────────┬───────────┘
          │ USB-CDC                            │ mqtts
          ▼                                    ▼
┌──────────────────────────────────────────────────────────┐
│   Reader ESP32-S3                                        │
│   - protocol envelope (req/res/event)                    │
│   - SELFTEST                                             │
│   - measurement pipeline (ROI + peaks + 5PL)             │
│   - calibration / settings / audit NVS                   │
│   - OTA state machine                                    │
│   - NFC + cartridge mount                                │
│   - LED engine + measurement-LED illumination            │
│   - WiFi + cloud (MQTT)                                  │
└──────────┬──────────────────────────┬────────────────────┘
           │ UART 115200               │ DVP                  ┌──────────┐
           │ (state + OTA stream)      ▼                      │ Cartridge│
           ▼                ┌───────────────────┐             │ NFC tag  │
┌──────────────────────────┐│   OV9281 Camera   │◀───SCCB     │ NTAG21x  │
│  Display ESP32-S3        ││   1280x800 mono   │             └──────────┘
│  - UI render             │└───────────────────┘
│  - state machine         │
│  - OTA receiver          │
│  - ST7701S RGB18 pump    │◀───────HSYNC/VSYNC/DE/PCLK──┐
└──────────────────────────┘                            │
                                                ┌──────────────┐
                                                │ ST7701S      │
                                                │ 480x480 IPS  │
                                                └──────────────┘
```

## 2. Software Items per IEC 62304

The system decomposes into the following Software Items. Class = IEC
62304 safety class (A/B/C).

### 2.1 Reader firmware (Software System)

| Item | Class | Module |
|---|---|---|
| Protocol envelope | B | `phx_envelope` |
| Measurement pipeline (ROI/peaks/5PL) | **C** | `phx_measurement`, `phx_concentration` |
| Kinetic LFT | C | `phx_kinetic` |
| Time-resolved fluorescence | C | `phx_trf` |
| Dry chemistry | C | `phx_dry_chem` |
| Color chart calibration | C | `phx_color_chart` |
| Calibration NVS | C | `phx_calibration_store` |
| Cartridge metadata codec | C | `phx_cartridge_metadata` |
| Cartridge auto-mount | C | `phx_cartridge` |
| OTA state machine | B | `phx_ota` |
| OTA backend (ESP-IDF) | B | `phx_ota_backend_idf` |
| Signature verification | C | `phx_sig_verify` |
| Audit log | B | `phx_audit_log` |
| RTC | B | `phx_rtc` |
| Settings NVS | A | `phx_settings_store` |
| LED engine | A | `phx_led` |
| Camera driver | B | `phx_camera`, `phx_camera_lcdcam` |
| Battery driver | B | `phx_battery` |
| NFC driver | B | `phx_nfc` |
| WiFi manager | A | `phx_wifi` |
| Cloud MQTT | A | `phx_cloud` |
| BLE provisioning | A | `phx_ble_provision` |
| Progress streaming | A | `phx_progress` |
| Logs export | A | `phx_logs_export` |
| Boot aggregator | A | `phx_boot` |
| SELFTEST handler | B | `reader_main.c` |
| Assay catalog | B | `phx_assay_catalog` |

### 2.2 Display firmware (Software System)

| Item | Class | Module |
|---|---|---|
| Display driver | B | `phx_display`, `phx_display_lcdcam` |
| UI render | B | `phx_ui` |
| Display OTA receiver | B | `phx_display_ota` |
| State machine | B | `display_main.c` |
| Envelope (shared) | B | `phoenix_envelope` |

## 3. Segregation of Software Items by Safety Class

Class C items (measurement, calibration, signature) are isolated:
- Calibration data is read-only after boot until an explicit
  `CALIBRATE` command runs to completion, at which point it is
  re-validated and persisted via CRC32.
- Measurement results depend exclusively on Class C modules; UI
  rendering (Class B) and connectivity (Class A) cannot influence
  the result value.
- Signature verification gates writes to OTA partitions; partition
  writes cannot occur without a Class C verification call returning
  ESP_OK.

## 4. Interface Specifications

All interfaces are typed C headers under `firmware/*/main/*/phx_*.h`.
Each interface defines:
- Input types + ranges
- Output types + ranges
- Error enum
- Backend hook (where applicable)

Inter-MCU communication uses the shared UART protocol defined in
`firmware/shared_protocol/phoenix_protocol.h`. Host-USB communication
uses the JSON envelope defined in `firmware/shared_protocol/phoenix_envelope.h`
and the dotted-name registry in `phoenix_protocol.h`.

## 5. SOUP Inventory

| SOUP | Version | License | Purpose | Safety class |
|---|---|---|---|---|
| ESP-IDF | 5.1+ | Apache 2.0 | Hardware abstraction | B/C (depends on item) |
| FreeRTOS | bundled with IDF | MIT | RTOS | B |
| mbedTLS | bundled with IDF | Apache 2.0 | Crypto, SHA, ECDSA | C |
| NimBLE | bundled with IDF | Apache 2.0 | BLE | A |
| esp_mqtt | bundled with IDF | Apache 2.0 | MQTT | A |
| esp_wifi | bundled with IDF | proprietary | WiFi | A |
| LCD_CAM (esp_lcd_*) | bundled with IDF | Apache 2.0 | Display + camera HW | B |
| pyserial | 3.x | BSD | Host bring-up | A (not on device) |

Full BOM with versions and CVE status: see `SBOM.md`.

## 6. Software Architecture Verification

| Requirement | Verification artefact |
|---|---|
| Modules isolated | Header analysis + grep evidence |
| Class C items have own NVS namespaces | `phx_calibration_store_*`, `phx_audit_log` |
| Interfaces are typed | C compiler enforcement |
| Backend hooks are pluggable | `*_set_backend` pattern documented |
| Build is reproducible | ESP-IDF lockfile + git commit hash |
| Tests cover Class C | `tests/host/test_concentration.c`, `test_measurement_extensions.c` |

## 7. Open items

- [ ] Formal traceability matrix (requirement ↔ item ↔ test)
- [ ] CVE scan of SOUP at each release
- [ ] Decomposition diagram in formal UML
