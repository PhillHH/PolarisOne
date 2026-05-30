# Polaris One — Hardware Specification

**Status:** Skeleton — pinout values must be confirmed by PCB designer.
**Owner:** Phoenix engineering.
**Date:** 2026-05-29.

## 1. System Overview

Polaris One is a battery-powered IVD instrument built around two
Espressif ESP32-S3-WROOM-1 modules:

- **Reader MCU** — orchestrates measurement, NFC, battery, cloud.
- **Display MCU** — drives the touch screen + UI render loop.

Inter-MCU UART link, USB-C host, single shared battery, separate
optical and digital domains.

## 2. Confirmed Components (from public documentation)

| Function | Part | Datasheet rev | Confirmed | Source |
|---|---|---|---|---|
| Reader MCU | ESP32-S3-WROOM-1-N16R8 | 1.4 | yes | Espressif |
| Display MCU | ESP32-S3-WROOM-1-N16R8 | 1.4 | yes | Espressif |
| Camera sensor | OmniVision OV9281 | 2.04 | TBD (A-02) | OmniVision |
| Display panel | Sitronix ST7701S 480×480 round IPS | 1.4 | TBD (A-01) | Sitronix |
| Touch controller | **Goodix GT911** (FT6336U fallback) | various | recommended | FocalTech / Goodix |
| NFC frontend | **ST ST25R3916** (PN5180 alt) | various | recommended (A-03) | NXP / ST |
| Battery charger | TI BQ24296M | SLUSBP4F | recommended | TI |
| Fuel gauge | **MAXIM MAX17048** (BQ27Z561 upgrade) | various | recommended | TI / Maxim |
| Status RGB ring | **WS2812B-2020** (× 12; SK6812 alt) | 2020-09 | recommended | Worldsemi |
| USB transceiver | ESP32-S3 native USB-CDC | — | yes | Espressif |
| Power switch | LDO 3v3 + load switch | — | TBD | — |

## 3. Pinout Placeholder

> **Authoritative pin-map: see `docs/HARDWARE_DECISION_BRIEF.md` §5/§6.**
> The tables below are the corrected summary. Dev placeholders live in
> `firmware/*/main/phx_board_config.h`; the PCB designer overwrites them
> with the validated board pinout before production builds.

**ESP32-S3 GPIO constraints (binding):**
- Valid GPIO are **0–21 and 26–48** only. There is **no GPIO 22–25 and no
  GPIO 49/50** — earlier revisions of this table used non-existent pins.
- In-package SPI flash uses **GPIO 26–32**. **Octal** PSRAM (`…R8`
  modules) additionally uses **GPIO 33–37**.
- Therefore the **display board uses a QUAD-PSRAM module** (frees GPIO
  33–37 for the RGB bus) and drives the panel as **RGB565 (16-bit)**.
  The reader board may keep an **octal-PSRAM** module (only ~13 DVP pins).

### Reader ESP32-S3 (WROOM-1-N16R8, octal PSRAM — GPIO 26–37 reserved)

| Function | GPIO | Notes |
|---|---|---|
| Display UART TX / RX | 17 / 18 | to/from Display ESP |
| USB-CDC D− / D+ | 19 / 20 | native USB to host |
| Camera SCCB SDA / SCL | 8 / 9 | sensor I2C |
| Camera XCLK | 21 | LEDC ~24 MHz |
| Camera PCLK | 16 | LCD_CAM |
| Camera VSYNC / HREF | 15 / 7 | LCD_CAM |
| Camera D0..D7 | 1,2,3,4,5,6,10,11 | 8-bit DVP |
| Peripheral I2C SDA / SCL | 12 / 13 | charger + fuel gauge + NFC (I2C mode) |
| NFC IRQ | 14 | ST25R3916 |
| NFC SPI SCK/MOSI/MISO/CS | 38,39,40,41 | preferred over I2C |
| Status RGB ring (WS2812) | 42 | RMT-driven, 12 px |
| Illumination PWM ×5 | 43,44,45,46,47 | each into a constant-current driver |
| Cartridge insert switch | 48 | debounced |
| User button | 0 | strapping pin, input only |
| Onboard status LED | 2 | factory test |

> **A15 / C-134 update (authoritative in `phx_board_config.h` +
> `BOARD_CONFIG_REVIEW.md`):** GPIO 2 is the camera DVP **data line D1**, so it
> is **not** the status LED. The five measurement-illumination channels move to
> a **PCA9685 I2C LED driver** (frees GPIO 43–47); the reader status LED moves
> to **GPIO 47**. The "Illumination PWM ×5 / status LED on 2" rows above are the
> legacy dev-board layout, kept for reference.

### Display ESP32-S3 (WROOM-1 **QUAD PSRAM** — GPIO 26–32 reserved, 33–37 free)

| Function | GPIO | Notes |
|---|---|---|
| Reader UART TX / RX | 17 / 18 | to/from Reader ESP |
| ST7701S SPI CS / SCK / SDA | 10 / 12 / 11 | 3-wire init only |
| ST7701S RESET | 14 | active low |
| Backlight PWM | 13 | LEDC |
| RGB565 R0..R4 | 1,2,3,4,5 | red (5) |
| RGB565 G0..G5 | 6,7,8,9,33,34 | green (6) — uses freed 33/34 |
| RGB565 B0..B4 | 35,36,37,38,39 | blue (5) — uses freed 35–37 |
| RGB PCLK | 40 | LCD_CAM RGB clock |
| RGB DE | 41 | data enable |
| RGB HSYNC / VSYNC | 42 / 21 | timing |
| Touch I2C SDA / SCL | 47 / 48 | GT911 / FT6336U |
| Touch INT / RST | 45 / 46 | strapping pins, OK for INT/RST |
| Onboard status LED | 2 | factory test |

## 4. Power Budget

| Subsystem | Typical | Peak |
|---|---|---|
| Reader MCU active | 80 mA | 300 mA |
| Display MCU active | 80 mA | 250 mA |
| Display backlight (full) | 150 mA | 200 mA |
| Status ring (12 LEDs full white) | 200 mA | 720 mA |
| Camera streaming | 60 mA | 120 mA |
| Measurement LEDs (one channel max) | 20 mA | 200 mA |
| Heated cartridge channel (optional) | TBD | TBD |
| NFC field on (PN5180) | 80 mA | 250 mA |
| WiFi TX | — | 350 mA |
| **Total typical** | ~700 mA @ 3.7 V | |
| **Battery target** | 3000 mAh single-cell Li-ion | ≥ 4 h continuous measurement |

## 5. Mechanical / Enclosure

To be defined per A-01 panel choice. Constraints:

- Cartridge slot with mechanical latch.
- Optional heated cartridge channel: heat the adapter/reaction zone only, not
  the whole device interior. Thermal isolation from the battery, camera and
  display is mandatory.
- USB-C side port.
- Status ring visible through clear annular bezel.
- Side button: power / wake / context.
- IP rating target: IPX0 (laboratory; not splash-rated).
- Operating temperature: 5–35 °C.
- Storage temperature: −10 to +50 °C.

## 6. Optical Path

- Camera-to-cartridge distance: TBD (defines focus).
- LED illumination: white + red + green + blue + UV (5 channels).
- Optical baffles between LEDs and camera path to avoid stray light.
- Replaceable color-chart adapter for calibration.
- Optional heated adapter/chamber target: 40 °C controlled at the cartridge
  channel. Requires a chamber NTC and a second safety NTC near the
  electronics/battery zone; firmware policy is `phx_thermal_chamber` (C-144)
  driven by `phx_thermal_runtime` (C-145) through an injectable
  `phx_heater_backend` seam. The board exposes safe-off placeholders in
  `phx_board_config.h` that the PCB designer MUST finalise before fitting the
  heater (values below are unassigned, NOT a netlist):
  - `PHX_BOARD_HAS_THERMAL_CHAMBER` — `0` (feature compiled out by default)
  - `PHX_BOARD_HEATER_PWM_GPIO` — `-1` (heater MOSFET/PTC gate, LEDC PWM)
  - `PHX_BOARD_THERMAL_CHAMBER_ADC_CHANNEL` — `-1` (chamber NTC)
  - `PHX_BOARD_THERMAL_SAFETY_ADC_CHANNEL` — `-1` (electronics/battery-zone NTC)
  - `PHX_BOARD_HEATER_PWM_FREQ_HZ` — `1000`
  The heater stays OFF until the feature flag is set, a real backend is
  registered, and BOTH NTCs read valid; any missing/over-temperature sensor
  latches a fault and forces duty 0 (fail-closed). See
  `docs/HARDWARE_BRINGUP_GUIDE.md` §3a for the bring-up checklist.

## 7. Safety Compliance Targets

- **IEC 60601-1** general safety (lab/POC environment).
- **IEC 60601-1-2** EMC.
- **IEC 60601-1-12** if used in transport/EMS context (TBD).
- **CE / IVDR** Annex I, GSPR.
- **RoHS 3** / **REACH** material compliance.

## 8. BOM Volumes

Volume tier estimates (independent of vendor selection):

| Volume | Per-unit landed cost target |
|---|---|
| 100 (engineering) | EUR 800 |
| 1 000 (pilot) | EUR 500 |
| 10 000 (production) | EUR 280 |

## 9. Open Hardware Items

Decisions recommended in `docs/HARDWARE_DECISION_BRIEF.md` (§1–§3, §10);
remaining items need physical parts / layout.

- [~] A-01 display — **ST7701S 480×480 round, RGB565** recommended (brief §1); confirm supplier + FPC pinout
- [~] A-02 camera — **OV9281 DVP** recommended (brief §2); confirm module + DVP voltage level
- [~] A-03 NFC — **ST25R3916** recommended (brief §3); confirm cartridge tag chemistry
- [x] Touch supplier — **GT911** (FT6336U fallback), auto-detected by `phx_touch` (brief §10.5)
- [x] Fuel gauge IC — **MAX17048** for v1 (brief §10.2)
- [x] LED driver topology — **per-channel constant-current + LEDC PWM dimming** (brief §10.3)
- [x] Charger — **BQ24296M** (brief §10.1)
- [x] Status ring — **WS2812B-2020 ×12** (brief §10.4)
- [x] USB / power tree — USB-C sink + BQ24296 path + 3V3 buck + load switch (brief §10.6)
- [~] Heated cartridge channel — firmware policy (C-144) + runtime/backend seam
      + SELFTEST module + board-config placeholders done (C-145); needs heater
      foil/PTC, MOSFET/PWM driver, chamber NTC, safety NTC, final GPIO/ADC
      assignment in `phx_board_config.h`, real `phx_heater_backend`, thermal
      bench validation
- [ ] PCB layer count + manufacturer
- [ ] Final enclosure CAD
- [ ] EMC pre-scan results

Legend: [x] decided · [~] recommended, awaiting physical confirmation · [ ] open
