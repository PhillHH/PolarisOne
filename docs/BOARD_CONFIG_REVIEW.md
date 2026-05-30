# Board Configuration Review — Reader & Display (C-121)

Date: 2026-05-29
Scope: review the two `phx_board_config.h` headers against the confirmed
component decisions A-01 (display), A-02 (camera), A-03 (NFC) and the proposed
pin-maps in `docs/HARDWARE_DECISION_BRIEF.md` §5–§6. Flag pin conflicts and
gaps for the PCB designer.

> **No pin value was changed by this review.** These are dev-board bring-up
> defaults; the final netlist is the layout engineer's call (brief §6 note).
> Per the C-121 ground rule, any future pin change must carry a justifying
> comment in the header. Only clarifying comments and this document were added.

---

## 1. Reader ESP32-S3 — `firmware/reader_esp32s3/main/phx_board_config.h`

| Config macro | Value | Brief §5 target | Status |
|---|---|---|---|
| `PHX_READER_DISPLAY_UART_TX_GPIO` | 17 | 17 → display RX | **match** |
| `PHX_READER_DISPLAY_UART_RX_GPIO` | 18 | 18 ← display TX | **match** |
| `PHX_READER_STATUS_LED_GPIO` | 47 | (moved off GPIO 2; GPIO 2 = camera D1) | **resolved A15 (C-1)** |
| `PHX_READER_STATUS_RING_PIXELS` | 12 | WS2812 ring, 12 px | **match** |
| `PHX_READER_STATUS_RING_DATA_GPIO` | −1 (dummy) | WS2812 data on GPIO 42 | **gap G-1** |
| camera SCCB / DVP pins | *(not in header)* | SDA/SCL 8/9, XCLK 21, PCLK 16, VSYNC/HREF 15/7, D0..7 = 1,2,3,4,5,6,10,11 | **gap G-2** |
| peripheral I2C (charger/fuel-gauge/NFC) | *(not in header)* | SDA/SCL 12/13 | **gap G-2** |
| NFC IRQ / SPI | *(not in header)* | IRQ 14; SPI 38–41 | **gap G-2** |

A-02 (OV9281, DVP via LCD_CAM, SCCB) and A-03 (ST25R3916, I2C or SPI) are
satisfied by the **driver init configs** (`phx_camera_config_t`,
`phx_battery_config_t`, NFC backend), not by this header — the header only
carries the display-link UART, the status LED and the WS2812 ring. That split
is fine for bring-up but means the camera/NFC/charger pins are not in one place
yet (gap G-2).

## 2. Display ESP32-S3 — `firmware/display_esp32s3/main/phx_board_config.h`

| Config macro | Value | Brief §6 target | Status |
|---|---|---|---|
| `PHX_DISPLAY_READER_UART_TX_GPIO` | 17 | 17 | **match** |
| `PHX_DISPLAY_READER_UART_RX_GPIO` | 18 | 18 | **match** |
| `PHX_DISPLAY_SPI_CS_GPIO` | 10 | 10 (3-wire init) | **match** |
| `PHX_DISPLAY_SPI_SCK_GPIO` | 12 | 12 | **match** |
| `PHX_DISPLAY_SPI_SDA_GPIO` | 11 | 11 | **match** |
| `PHX_DISPLAY_RESET_GPIO` | 14 | 14 | **match** |
| `PHX_DISPLAY_BACKLIGHT_GPIO` | 13 | 13 | **match** |
| `PHX_DISPLAY_TOUCH_SDA/SCL` | 47 / 48 | 47 / 48 | **match** (A-01: GT911/FT6336U) |
| `PHX_DISPLAY_TOUCH_IRQ/RESET` | 45 / 46 | 45 / 46 | **match** |
| `PHX_DISPLAY_STATUS_LED_GPIO` | 44 | (moved off GPIO 2; GPIO 2 = RGB565 R1) | **resolved A15 (C-1)** |
| ST7701S **RGB565** data/sync bus | *(not in header)* | R/G/B = 1–9,33–39; PCLK 40; DE 41; HSYNC/VSYNC 42/21 | **gap G-3** |

A-01 (ST7701S 480×480 round, **RGB565**, 3-wire SPI init, GT911 touch) is
satisfied for the SPI-init + touch + backlight path. The RGB565 pixel bus
(16 data lines + PCLK/DE/HSYNC/VSYNC) is **not** represented in the header
(gap G-3); it currently lives in the LCD_CAM RGB driver. The SPI clock at
1 MHz is init-only (correct — pixels go over the RGB bus, not SPI).

---

## 3. Pin conflicts & gaps

### C-1 (both boards): GPIO 2 double-booked — **RESOLVED (A15 / C-134)**
The brief's pin-maps put a **data line on GPIO 2** *and* the **onboard status
LED on GPIO 2**:
- Reader §5: camera DVP **D1 = GPIO 2** vs `PHX_READER_STATUS_LED_GPIO = 2`.
- Display §6: RGB565 **R1 = GPIO 2** vs `PHX_DISPLAY_STATUS_LED_GPIO = 2`.

GPIO 2 on the ESP32-S3 is an ordinary GPIO (the S3 strapping pins are
0/3/45/46), so either use is electrically valid — but not both at once. **The
data line takes priority** (the DVP/RGB bus is fixed-width and timing-critical;
a status LED is freely relocatable). On the reader, *every* GPIO in the §5 map
is already assigned, so a pin must first be freed.

**Decision (proposal for PCB validation):**

| Board | GPIO 2 becomes | Status LED moves to | How the pin is freed |
|---|---|---|---|
| **Reader** | camera DVP **D1** | **GPIO 47** | the 5 measurement-illumination channels (§5: 43–47) move to a **PCA9685 I2C LED driver** on the peripheral I2C bus (GPIO 12/13), freeing 43–47. This also gives proper constant-current illumination control — independently desirable for measurement reproducibility. |
| **Display** | RGB565 **R1** | **GPIO 44** | GPIO 44 (UART0) is free: the reader link uses **UART1** (17/18), so the display's UART0 is unused for the link. |

Applied to the board headers (with comments):
`PHX_READER_STATUS_LED_GPIO = GPIO_NUM_47`,
`PHX_DISPLAY_STATUS_LED_GPIO = GPIO_NUM_44`. The status-LED defines are used only
as a plain GPIO number (`gpio_config` mask + `gpio_set_level`), so the change is
functionally safe; it remains a **proposal for the PCB designer to validate**
before netlist lock. `HARDWARE_DECISION_BRIEF.md` §5/§6 updated to match.

### G-1 (reader): WS2812 ring data pin is the dummy `−1`
`PHX_READER_STATUS_RING_DATA_GPIO = -1` keeps the no-op LED backend (correct
for a board without the ring fitted). When the WS2812 ring is populated, set
this to **GPIO 42** (brief §5) to switch on the RMT backend. SELFTEST reports
this exact state: a `−1`/dummy backend surfaces as the `led` block
`warning:"dummy_backend"` (WARN), so bring-up will not silently treat the ring
as working.

### G-2 (reader): camera/NFC/charger pins live in driver init, not the header
Acceptable for bring-up, but consolidate the A-02/A-03 pin choices (brief §5)
into a single place before PCB lock so SELFTEST, the drivers and the netlist
cannot drift. Camera **D1** here is the GPIO-2 conflict (C-1).

### G-3 (display): RGB565 bus not in the board header
The 16 RGB data lines + PCLK/DE/HSYNC/VSYNC (brief §6) are not in
`phx_board_config.h`. Document them there when the panel is wired so the
RGB bus, touch and SPI-init pins are reviewable together. **Display code is
owned by the other track (X-58/X-59); this review only documents the gap and
does not edit display sources.**

### Wiring note (both boards): the UART is symmetric → cross the cable
Both headers define TX = 17, RX = 18. The physical link must cross:
reader GPIO 17 (TX) → display GPIO 18 (RX); display GPIO 17 (TX) → reader
GPIO 18 (RX). This is correct as written but is a common bring-up trap.

---

## 4. Summary

- A-01/A-02/A-03 component choices are reflected in the configs/drivers; the
  UART, SPI-init, touch, backlight, status-LED and ring entries all match the
  brief.
- The one real conflict (**C-1: GPIO 2 status-LED vs data line**) is **resolved
  (A15 / C-134)**: GPIO 2 = data line on both boards; reader status LED → GPIO 47
  (illumination moved to a PCA9685 I2C driver, freeing 43–47), display status
  LED → GPIO 44. Applied to the board headers; still a proposal for PCB
  validation.
- Three gaps (G-1 ring data pin still dummy; G-2 reader sensor pins only in
  driver init; G-3 display RGB bus not in the header) are bring-up-stage
  expected and tracked here for PCB lock.
- SELFTEST (`phx_selftest`) makes the live state of several of these visible:
  the LED dummy backend, the NFC frontend being a mock vs ST25R3916, and the
  camera chip-id all roll up to PASS/WARN/FAIL per block.

## 5. C-160 re-review (bring-up readiness pass)

Re-checked both `phx_board_config.h` headers for the bring-up readiness pack.
**No new hard GPIO conflict.** Findings:

- **Reader octal-PSRAM vs camera DVP — clean.** The N16R8 reserves GPIO 26–37;
  the 8-bit DVP data + control pins all sit in 1–21 / 38–48, so the octal PSRAM
  never collides with the camera bus.
- **Display quad-PSRAM vs RGB565 — clean and required.** The display board must
  be **quad** PSRAM (reserves only 26–32) so GPIO 33–37 are free for the
  green/blue RGB lines. Camera-DVP (reader) and display-RGB (display) are on
  **separate MCUs**, so there is no cross-bus conflict by construction.
- **Heater / NTC default-off — confirmed safe.** `PHX_BOARD_HAS_THERMAL_CHAMBER=0`
  and PWM/ADC placeholders are `-1`; `phx_thermal_runtime` reports
  `available:false` and refuses enable (`NOT_SUPPORTED`) until a real backend +
  both NTCs exist. The heater can never auto-energise from these defaults.
- **LED default-off — confirmed.** `PHX_READER_STATUS_RING_DATA_GPIO=-1` keeps
  the dummy backend (SELFTEST `led.warning="dummy_backend"`, WARN); no pin is
  driven until the real WS2812 GPIO is set.
- **⚠️ Display status LED = GPIO 44 (= U0RXD).** GPIO 43/44 are the default
  UART0 console pins. Driving the status LED on GPIO 44 is only safe if the
  **display console runs over native USB-CDC** (UART0 not used for the log).
  If the display keeps a UART0 serial console, move the status LED to another
  free GPIO. Flagged for the PCB designer; not changed here (placeholder).
- **UART symmetry.** Both boards use UART1 on 17/18 for the inter-board link;
  the cable must cross TX↔RX (see §3 wiring note).

The full per-block pin / backend / SELFTEST / host-command / blocker mapping is
in `docs/HARDWARE_BRINGUP_GUIDE.md` §0a (bring-up matrix).
