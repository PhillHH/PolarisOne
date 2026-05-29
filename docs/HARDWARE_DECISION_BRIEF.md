# Polaris One — Hardware Decision Brief (A-01 / A-02 / A-03)

**Document id:** PO-HW-DECISION-001
**Date:** 2026-05-29
**Author:** Claude (firmware/embedded)
**Status:** Recommendation for Adriano sign-off
**Scope:** Final component recommendations for the three open hardware
blockers (display, camera, NFC), a corrected pin-map proposal for both
ESP32-S3 boards, and the on-bench bring-up/measurement checklist.

> Clean-room note: these are original engineering recommendations derived
> from public component datasheets and the existing Polaris One firmware
> assumptions. No data was taken from `DX365_KOMPLETT/`. Final numbers
> must be confirmed against the chosen modules' own datasheets before PCB
> layout.

---

## 0. Decision summary

| Blocker | Decision | Recommendation | Confidence | Why |
|---|---|---|---|---|
| **A-01 Display** | ST7701S 2.1" 480×480 round IPS | **Confirm ST7701S**, drive **RGB565 (16-bit)**, not RGB666 | High | Panel class is settled; 16-bit is what the GPIO budget actually allows |
| **A-02 Camera** | OmniVision **OV9281** | **Confirm OV9281**, mono global-shutter, **DVP** via LCD_CAM | High | Global shutter + mono is the correct choice for line-intensity reads |
| **A-03 NFC** | PN5180 vs ST25R3916 | **ST25R3916** (PN5180 only if long-range ISO15693 is required) | Medium | Multi-protocol, lower power, smaller, fine for a fixed-slot cartridge |

The single most important finding in this brief is a **pin-budget
constraint** (Section 4) that the current `HARDWARE_SPECIFICATION.md`
pinout gets wrong. Read that before laying out the PCB.

---

## 1. A-01 — Display panel

### Recommendation: **ST7701S, 2.1" 480×480 round IPS, RGB565 + 3-wire SPI init**

**Rationale**
- The round 480×480 form factor and the ST7701S controller are already
  the firmware's working assumption (`phx_display`, `phx_display_lcdcam`,
  `phx_ui` render a 480×480 RGB framebuffer). Keeping it avoids a UI
  rewrite.
- ST7701S panels expose **two interfaces simultaneously**: a 3/4-wire SPI
  used only to push the init/config register sequence, and a parallel
  **RGB (DPI)** bus that streams pixels driven by the ESP32-S3 `LCD_CAM`
  peripheral in RGB mode.
- **Drive it as RGB565 (16-bit), not RGB666 (18-bit).** This is a
  deliberate downgrade forced by the GPIO budget (Section 4). The visual
  cost is negligible for the Polaris One UI (status text, result cards,
  icons, the new circular menu); the pin saving is decisive.

**Candidate modules** (verify FPC pinout against the actual part):
| Module | Notes |
|---|---|
| Shenzhen QT021WVC02 / ER-TFT021-1 (ST7701S, 480×480 round) | Matches the firmware assumption; widely available |
| Any 2.1" 480×480 round ST7701S IPS with 40-pin RGB FPC | Confirm RGB565 wiring and capacitive touch option |

**Touch:** keep the dual-target driver already written (`phx_touch`
auto-detects **FT6336U** and **GT911** over I2C). Recommend **GT911** for
a round panel (better multi-touch and edge handling); FT6336U is the
lower-cost fallback. Route I2C + INT + RST regardless of population.

**Alternative if ST7701S supply is a problem:** a 480×480 round panel on
the **GC9503 / ST7701** family with the same RGB interface — the firmware
RGB path is controller-agnostic; only the SPI init table changes.

---

## 2. A-02 — Camera sensor

### Recommendation: **OmniVision OV9281, DVP (8-bit) via LCD_CAM, SCCB control**

**Rationale**
- **Global shutter** is the right call for a lateral-flow reader: even a
  small mechanical settle or hand vibration during capture would smear a
  rolling-shutter frame and corrupt line-intensity integration. OV9281 is
  global shutter.
- **Monochrome** is an advantage, not a limitation, here: line intensity
  and ratio are the measured quantities; a mono sensor has no Bayer
  interpolation, so it gives a cleaner, higher-effective-resolution
  intensity map. Colour separation for the chart/assay is done with
  **switched LED illumination** (white/R/G/B/UV channels), not a colour
  sensor.
- **1280×800 @ 1 MP** is ample for a strip ROI and the 11-strip colour
  chart.
- **DVP interface**: drive via the reader's `LCD_CAM` peripheral in camera
  mode (`phx_camera_lcdcam` already targets this). MIPI-CSI is *not*
  available on ESP32-S3, so DVP is mandatory.

**Module guidance**
- Use an **OV9281 module that exposes the 8-bit DVP bus + SCCB + XCLK
  input** (not a USB-UVC module). Provide XCLK from the S3 via LEDC
  (~24 MHz). Confirm the module's voltage rails (1.8 V core / 2.8 V analog
  / DOVDD) and add level handling if the FPC is 1.8 V DVP.
- **Alternative** (per the existing parts review): the OV2686 / Supertek
  family — only if OV9281 global-shutter supply fails. Note this would be
  rolling shutter and would need a capture-timing/settle strategy in
  firmware.

**Illumination (couples to the camera decision):** 5 LED channels
(white, red ~625 nm, green ~560 nm, blue ~485 nm, UV/violet ~365 nm for
fluorescence/TRF). Drive each through a **constant-current LED driver**
gated by an S3 LEDC PWM — not raw GPIO — so intensity is repeatable
(critical for calibration stability).

---

## 3. A-03 — NFC frontend

### Recommendation: **ST ST25R3916** (PN5180 as the long-range alternative)

**Decision logic — confirm the cartridge tag type first.** The right chip
depends on what the consumable carries:

| If the cartridge tag is… | Best chip | Reason |
|---|---|---|
| ISO/IEC 14443A (NTAG/MIFARE) or NFC-V at short range | **ST25R3916** | Multi-protocol, low power, small, I2C **or** SPI |
| ISO/IEC 15693 (vicinity) needing real read range | PN5180 | Best-in-class ISO15693 range/sensitivity |

**Why ST25R3916 by default**
- Polaris One reads a tag in a **fixed cartridge slot at a few mm** — long
  read range is not needed, so PN5180's main advantage does not apply.
- ST25R3916 supports ISO14443A/B, ISO15693, FeliCa and NFC-V, so it covers
  whatever tag the consumable ends up using.
- Lower idle/field power (matters for the battery budget — see the power
  table; PN5180 field-on is ~250 mA peak), smaller footprint, simpler BOM.
- Interfaces over **SPI** (preferred) or I2C, both already abstracted by
  `phx_nfc` (chip-agnostic transport with a mock frontend).

**Action item:** confirm the tag chemistry on the physical cartridge. If
it is ISO15693 and the slot geometry pushes the antenna far from the tag,
switch the recommendation to **PN5180**. The firmware transport layer is
written to accept either.

---

## 4. CRITICAL cross-cutting constraint — ESP32-S3 flash/PSRAM pin budget

**This corrects two errors in the current `HARDWARE_SPECIFICATION.md`
pinout and is the most important content in this brief.**

ESP32-S3 GPIO facts:
- Valid GPIOs are **0–21 and 26–48**. There is **no GPIO 22–25, and no
  GPIO 49/50.** (The current spec lists `G3..G5 = 48..50` — GPIO 49/50 do
  not exist.)
- The in-package SPI flash uses **GPIO 26–32**.
- **Octal** PSRAM (the `…R8` modules, e.g. WROOM-1-**N16R8**) additionally
  uses **GPIO 33–37**. So on an N16R8, **GPIO 26–37 are all unavailable**.
- Strapping pins (0, 3, 45, 46), USB (19, 20) and UART0 (43, 44) are
  usable but with care.

Consequence for the **display** board: an 18-bit RGB panel needs ~22
pins (18 data + PCLK/DE/HSYNC/VSYNC) plus SPI-init (3) + RESET + backlight
+ touch (4) + UART (2). On an **N16R8 (octal PSRAM)** with GPIO 26–37
gone, **that does not fit.** The current spec's pinout silently assumes
those pins are free — they are not.

**Two ways to make the display board fit (recommended in order):**

1. **Use a QUAD-PSRAM module for the display board** (e.g. WROOM-1-N16R2 /
   any `…R2` quad-PSRAM part). Quad PSRAM shares the flash SPI pins
   (26–32) and **frees GPIO 33–37**. Combined with RGB565 (16-bit) this
   fits comfortably. The display only needs PSRAM for one 480×480×2 ≈
   **460 KB** framebuffer, so quad bandwidth is plenty.
2. If an octal-PSRAM module must be used, **RGB565 + reclaim USB pins
   (19/20)** on the display board (the display has no USB host role; only
   the reader exposes USB-CDC). This is tighter and leaves little margin.

The **reader** board can stay **N16R8 (octal PSRAM)**: it benefits from
PSRAM bandwidth for camera frames and only needs ~13 DVP pins, which fit
even with 26–37 reserved.

---

## 5. Proposed pin-map — Reader ESP32-S3 (WROOM-1-N16R8, octal PSRAM)

Reserved by module: GPIO 26–37 (flash + octal PSRAM) — **do not route.**

| Function | GPIO | Notes |
|---|---:|---|
| Display UART TX | 17 | to display RX (matches `phx_board_config.h`) |
| Display UART RX | 18 | from display TX |
| USB-CDC D− / D+ | 19 / 20 | native USB to host — keep free for USB |
| Camera SCCB SDA / SCL | 8 / 9 | sensor I2C (separate from peripheral I2C) |
| Camera XCLK | 21 | LEDC ~24 MHz to sensor |
| Camera PCLK | 16 | LCD_CAM input |
| Camera VSYNC / HREF | 15 / 7 | LCD_CAM |
| Camera D0..D7 | 1,2,3,4,5,6,10,11 | 8-bit DVP |
| Peripheral I2C SDA / SCL | 12 / 13 | battery charger + fuel gauge + NFC (if I2C) |
| NFC IRQ | 14 | ST25R3916 IRQ |
| NFC SPI (if SPI mode) | 38,39,40,41 | SCK/MOSI/MISO/CS — preferred over I2C |
| Status RGB ring (WS2812) | 42 | RMT-driven, 12 px |
| Illumination ×5 (W/R/G/B/UV) | **PCA9685 (I2C 12/13)** | **A15:** moved off GPIO 43–47 to a PCA9685 constant-current LED driver on the peripheral I2C bus → frees 43–47 and gives proper current control |
| Cartridge insert switch | 48 | debounce in firmware |
| User button | 0 | strapping pin — input only, external pull |
| Camera DVP D1 | 2 | part of D0..D7 above (priority over status LED) |
| Onboard status LED | **47** | factory test — **A15:** moved off GPIO 2 (now camera D1) onto a pin freed by the PCA9685 illumination move |

**A15 resolution (was "tight spot"):** the original draft put 5 illumination
channels on 43–47 (43/44 are UART0) **and** the status LED on GPIO 2 — but GPIO 2
is camera DVP D1. Resolved by driving the LEDs through an **I2C LED driver
(PCA9685)** on the peripheral I2C bus, reclaiming 43–47; the status LED takes
GPIO 47 and GPIO 2 stays the camera data line. See `BOARD_CONFIG_REVIEW.md` §3.

---

## 6. Proposed pin-map — Display ESP32-S3 (WROOM-1, **QUAD PSRAM**, RGB565)

Reserved by module: GPIO 26–32 (flash + quad PSRAM). GPIO 33–37 **free**.

| Function | GPIO | Notes |
|---|---:|---|
| Reader UART TX / RX | 17 / 18 | matches `phx_board_config.h` |
| ST7701S SPI CS / SCK / SDA | 10 / 12 / 11 | 3-wire init only (matches config) |
| ST7701S RESET | 14 | active low |
| Backlight PWM | 13 | LEDC into backlight boost driver |
| RGB565 R0..R4 (5) | 1,2,3,4,5 | red |
| RGB565 G0..G5 (6) | 6,7,8,9,33,34 | green (uses freed 33/34) |
| RGB565 B0..B4 (5) | 35,36,37,38,39 | blue (uses freed 35–37) |
| RGB PCLK | 40 | LCD_CAM RGB clock |
| RGB DE | 41 | data enable |
| RGB HSYNC / VSYNC | 42 / 21 | timing |
| Touch I2C SDA / SCL | 47 / 48 | GT911 / FT6336U |
| Touch INT / RST | 45 / 46 | strapping pins — OK as touch INT/RST |
| RGB565 R1 | 2 | part of R0..R4 above (priority over status LED) |
| Onboard status LED | **44** | factory test — **A15:** moved off GPIO 2 (now RGB565 R1); GPIO 44 is free (reader link uses UART1 17/18) |

This fits because quad PSRAM freed 33–37 and RGB565 needs only 16 data
lines. USB (19/20) and UART0 (43/44) remain free as margin / for logging.

> Both pin-maps are **proposals for the PCB designer to validate**, not a
> final netlist. The point is: the component decisions and the
> flash/PSRAM constraint are now correct; exact GPIO swaps are the layout
> engineer's call.

---

## 7. Corrections needed in existing docs

- `docs/HARDWARE_SPECIFICATION.md` §3 display pinout lists **GPIO 49/50**
  (do not exist) and assigns RGB data to **GPIO 33–37 region** without
  accounting for octal PSRAM. Update it to match Sections 5–6 here, or
  reference this brief.
- `hardware/PINMAP_TODO.md` should record the **quad-vs-octal PSRAM
  decision** as a hard prerequisite for the display board.
- Update §2 component table confidence once Adriano signs off A-01..A-03.

---

## 8. Bring-up risk & on-bench measurement checklist

What **must** be measured/verified on the first physical boards — these
cannot be settled in firmware alone:

**Display board**
- [ ] ST7701S init table renders a stable 480×480 image (no tearing) at
      the chosen RGB565 PCLK; sweep PCLK to find the stable window.
- [ ] Confirm quad-PSRAM module frees GPIO 33–37 as assumed; scope the
      RGB bus integrity.
- [ ] Backlight PWM dimming range and current draw vs. the power budget.
- [ ] Touch (GT911/FT6336U) I2C address + INT polarity auto-detect works
      (`phx_touch`).

**Reader board**
- [ ] OV9281 SCCB chip-ID read succeeds; XCLK frequency accepted.
- [ ] LCD_CAM DVP captures a full frame with correct VSYNC/HREF framing;
      verify no dropped lines at target FPS.
- [ ] **Optical bench:** camera-to-cartridge distance / focus, then
      re-derive `xBias/yBias/scaleFactor` per board (the C-93 factory
      defaults are starting points only).
- [ ] Each of the 5 illumination channels: constant-current value,
      on/off settle time, and stray-light/baffle check via the colour
      chart (`phx_color_chart` quality gate, C-95).
- [ ] WS2812 ring data timing on the chosen GPIO (RMT).
- [ ] Battery charger I2C (BQ24296) comms + NTC/ADC reading; validate the
      `phx_power` critical-battery threshold against real pack behaviour.
- [ ] NFC: read a real cartridge tag end-to-end (UID + metadata decode);
      confirm tag chemistry to lock A-03.

**System**
- [ ] Reader↔Display UART link at the chosen baud; OTA display-image
      transfer over that link end-to-end.
- [ ] Full measurement on a real strip replaces the synthetic frame;
      compare `phx_run_measurement` output against a reference reader.
- [ ] USB-C flip/reconnect, side button, reset button (factory QC steps).
- [ ] EMC pre-scan with radios active.

---

## 9. Still needs physical confirmation (cannot decide from here)

- Cartridge **tag chemistry** (ISO14443A vs ISO15693) → locks A-03.
- OV9281 module **DVP voltage level** (1.8 V vs 2.8 V) → level-shifting.
- Display FPC **exact RGB pin order** and whether the panel is wired for
  RGB565 or RGB666 from the factory.
- PCB layer count and impedance control for the RGB bus.

(The charger / fuel-gauge / LED-driver / status-ring / touch / USB-tree
choices that used to sit here are now decided in §10.)

---

## 10. Remaining component decisions (beyond A-01/A-02/A-03)

These were left open in `HARDWARE_SPECIFICATION.md` §9. They can be
decided from public datasheets + the firmware's existing assumptions, so
they are recommended here to unblock PCB layout. Confidence is "good for
v1"; revisit after the first bench results.

### 10.1 Battery charger — **TI BQ24296M** (confirm)
The firmware already targets BQ24296 (`phx_battery`, I2C). Keep it:
single-cell, up to 3 A charge, integrated power-path, NTC thermistor
input for pack-temperature safety (mitigates hazard **H-07**). Wire the
pack **NTC** to the charger's TS pin and route `/INT` to the reader.
Alternative: BQ24297 (adds USB input-type detection) — only if USB-host
current negotiation is needed.

### 10.2 Fuel gauge — **Maxim MAX17048** for v1
| Option | Verdict |
|---|---|
| **MAX17048** (ModelGauge m5, I2C, **no sense resistor**, ~2×2 mm, µA) | **Recommended v1** — simplest, smallest, no learning cycle, pairs cleanly with BQ24296 |
| BQ27Z561 (Impedance Track, needs sense resistor + golden-image learning) | Upgrade path only |
Rationale: Polaris One has pulsed loads (NFC field ~250 mA, LED ring up to
~720 mA, Wi-Fi TX ~350 mA). MAX17048's m5 model tolerates transients well
enough for an SoC% display. **Re-evaluate to BQ27Z561 only if** bench data
shows SoC drift under those pulses — that is the documented trigger.

### 10.3 Illumination LED driver — **per-channel constant current + LEDC PWM dimming**
Five wavelengths (white, 625 nm R, 560 nm G, 485 nm B, 365 nm UV). For
**calibration repeatability the current must be regulated** — do NOT set
brightness by varying drive current.
- **Recommended:** one **constant-current sink per channel** (current set
  by a sense resistor), brightness dimmed by an **LEDC PWM** gate from the
  reader S3. Five independent channels → no shared single point of
  failure, each wavelength independently switchable.
- Avoid: raw-GPIO PWM straight into the LED (current varies with Vf and
  temperature → calibration drift). A single PCA9685 is acceptable only as
  the PWM source feeding real CC drivers, not as the current source.
This couples to the colour-chart quality gate (C-95) and the per-board
`xBias/yBias/scaleFactor` re-derivation.

### 10.4 Status RGB ring — **WS2812B-2020 (×12)**
The `phx_led_ws2812` RMT backend is already timing-compatible. WS2812B-2020
is small and cheap. SK6812 (incl. RGBW) is a drop-in alternative with
better low-brightness behaviour if the bezel needs subtle glow; same
firmware backend. Mind the ~720 mA full-white peak in the power budget.

### 10.5 Touch controller — **Goodix GT911** (FT6336U fallback)
Already auto-detected by `phx_touch` over I2C. GT911 is the better fit for
a round panel (multi-touch, edge handling). Route SDA/SCL/INT/RST per
brief §6 regardless of which part is populated.

### 10.6 USB-C / power tree
- USB-C receptacle as a **sink**: CC1/CC2 each via **5.1 kΩ** pulldown to
  advertise a sink and accept 5 V.
- VBUS → **BQ24296M** input; system rail from the charger **SYS** output;
  a **3V3 buck (or LDO)** feeds both ESP32-S3 modules and logic.
- Gate the camera and illumination rails behind a **load switch** so
  `phx_power` SAVING/SLEEP can cut them.
- Reader native **USB-OTG** D+/D− (GPIO19/20) to the USB-C data pins for
  the host-CDC channel; add **USB ESD protection** on the data lines.
- Single shared USB-C on the reader; the display board takes power from
  the reader's SYS rail (no separate USB host role).

### 10.7 Summary table

| Item | Decision (v1) | Confidence |
|---|---|---|
| Charger | BQ24296M | High (firmware-aligned) |
| Fuel gauge | MAX17048 | Good; re-eval trigger documented |
| LED driver | per-channel constant-current + LEDC PWM | High (repeatability requirement) |
| Status ring | WS2812B-2020 ×12 | High |
| Touch | GT911 (FT6336U fallback) | High |
| USB / power | USB-C sink + BQ24296 path + 3V3 buck + load switch | Good |
