# Phoenix Reader — Open-Source License Attribution

This document collects the license terms of all open-source software
incorporated into the Phoenix Reader firmware build. It is the
attribution required by the included licenses (Apache-2.0 §4(d),
MIT, BSD-3-Clause, etc.) and complements the structured SBOM in
`docs/SBOM.md`.

For build-time and CI tooling that does not ship inside the firmware
binary, see the relevant project README and license file.

---

## 1. First-party (Phoenix-owned)

All files under:

- `firmware/reader_esp32s3/`
- `firmware/display_esp32s3/`
- `firmware/shared_protocol/`
- `host_tools/`
- `tools/`
- `tests/`
- `docs/`

are Phoenix proprietary. Copyright © 2026 Polaris Diagnostics Europe
GmbH. All rights reserved. Distribution is governed by separate
commercial agreement.

---

## 2. Bundled SOUP — runtime device firmware

### 2.1 ESP-IDF framework

**License:** Apache-2.0
**Copyright:** © Espressif Systems (Shanghai) Co., Ltd. and contributors.

Includes ESP-IDF core, esp_event, esp_netif, app_update, esp_partition,
esp_timer, nvs_flash, driver, esp_lcd, esp_lcd_cam, mqtt, and
esp_wifi (subject to Espressif's binary distribution EULA for the
WiFi PHY/MAC blobs).

Full Apache-2.0 license:
http://www.apache.org/licenses/LICENSE-2.0

### 2.2 FreeRTOS (bundled with ESP-IDF)

**License:** MIT
**Copyright:** © Amazon Web Services, Inc.

Full MIT license: https://opensource.org/license/mit/

### 2.3 mbedTLS

**License:** Apache-2.0
**Copyright:** © Trusted Firmware contributors.

Phoenix uses:
- SHA-256 (`mbedtls/sha256.h`) for OTA component integrity
- ECDSA-P256 (`mbedtls/ecdsa.h`, `mbedtls/ecp.h`) for OTA manifest
  signature verification
- TLS 1.2/1.3 for cloud transport

### 2.4 LwIP (bundled with ESP-IDF)

**License:** BSD-3-Clause
**Copyright:** © Adam Dunkels and contributors.

### 2.5 NimBLE host (bundled with ESP-IDF)

**License:** Apache-2.0
**Copyright:** © Apache Mynewt project.

### 2.6 esp_mqtt client

**License:** Apache-2.0
**Copyright:** © Espressif.

---

## 3. Host tools

### 3.1 Python

**License:** Python Software Foundation License v2
**Copyright:** © Python Software Foundation.

### 3.2 pyserial

**License:** BSD-3-Clause
**Copyright:** © Chris Liechti.

### 3.3 cryptography (Python package)

**License:** Apache-2.0 / BSD-3-Clause (dual)
**Copyright:** © Individual contributors.

Used by `host_tools/phoenix_ota_tool.py` for ECDSA-P256 signing.

---

## 4. CI tooling (not on device)

### 4.1 GitHub Actions runner images

**License:** MIT
**Copyright:** © GitHub, Inc.

### 4.2 espressif/idf:v5.1.2 container image

**License:** Apache-2.0 (per ESP-IDF)
**Copyright:** © Espressif.

### 4.3 syft (SBOM generator)

**License:** Apache-2.0
**Copyright:** © Anchore, Inc.

---

## 5. Documentation references (no license obligation)

The following are cited as **public reference sources** in code
docstrings but no code or data is copied:

- OmniVision OV9281 datasheet rev 2.04 (sensor register map)
- TI BQ24296M datasheet SLUSBP4F (charger register map)
- Sitronix ST7701S datasheet rev 1.4 (display init sequence)
- Worldsemi WS2812B datasheet 2020-09 (LED timing)
- FocalTech FT6336U datasheet (touch register map)
- Goodix GT911 datasheet (touch register map)
- Espressif ESP32-S3 TRM (LCD_CAM peripheral)
- IETF RFC 8032 (EdDSA) — not yet implemented
- FIPS 186-4 (ECDSA)
- LOINC database (assay nomenclature)
- ICH Q1A / Q1B (stability methodology)
- CLSI EP05, EP06, EP07, EP09, EP17, EP25, EP28 (clinical performance)
- ISO 14971, IEC 62304, IEC 62366, IEC 60601-1-2, IEC 81001-5-1
- EU Regulation 2017/746 (IVDR)
- EU Regulation 2016/679 (GDPR)

These are normative reference sources whose use is allowed by the
publishing organisations (regulatory bodies, standards organisations,
chip vendors). No license attribution is required for the code that
implements behaviors from public datasheets and standards.

---

## 6. Compatibility statement

All bundled OSS components are either Apache-2.0, MIT, BSD-3-Clause,
PSF License, or Espressif's binary-distribution EULA. These licenses
are **compatible** with the Phoenix proprietary distribution model:

- They permit redistribution in object form.
- They do not impose copyleft on Phoenix-authored code.
- Phoenix attributes them as required by their license terms in this
  document and in the IFU §"Notices".

---

## 7. License inquiries

For open-source license inquiries:
- Email: legal@polaris-diagnostics.eu (TBD)
- Postal: Polaris Diagnostics Europe GmbH (address TBD)

For Phoenix proprietary code licensing inquiries:
- Email: contact@polaris-diagnostics.eu (TBD)

---

## 8. Revision history

| Date | Revision | Change |
|---|---|---|
| 2026-05-29 | 1.0 | Initial license attribution document |
