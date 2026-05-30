# Polaris One — Hardware Bring-up Guide (first power-on)

**Document id:** PO-HW-BRINGUP-001
**Date:** 2026-05-29
**Audience:** the engineer powering the first assembled boards
**Scope:** flashing order, the UART/USB command surface, and the concrete
hardware signals that validate A-01 (display), A-02 (camera) and A-03
(NFC) on first power-on.

Cross-refs: pin-map in `docs/HARDWARE_DECISION_BRIEF.md` §5/§6 and
`docs/HARDWARE_SPECIFICATION.md` §3; component choices in the decision
brief §1–§3. This guide is operational, not a component decision.

> No firmware logic is changed by this document. All commands below are
> already implemented in `reader_main.c`, `display_main.c` and
> `host_tools/phoenix_host.py`.

---

## 0. Prerequisites

- ESP-IDF **v5.1.2** (matches CI), target **esp32s3**.
- Two ESP32-S3 boards: **reader** and **display** (see brief §5/§6).
- A serial/JTAG path to each board for flashing (USB-Serial-JTAG or UART0
  via an external 3V3 adapter). The reader additionally exposes a runtime
  **USB-CDC** host channel for the JSON/ASCII protocol — that may be a
  different USB interface than the flashing one on the final board, so
  confirm the board's USB wiring.
- Host test gate before flashing anything: `bash tests/host/run_all.sh`
  must report all suites green.

---

## 0a. Bring-up matrix (per hardware block) — C-160

One row per block: the pin(s) it lives on, the firmware backend module, the
`SELFTEST` block it shows up in, the host command to exercise it, the expected
healthy reply, and the blocker that still gates a real PASS. Pin values are the
current `phx_board_config.h` / `HARDWARE_DECISION_BRIEF.md §5/§6` placeholders —
the PCB designer confirms them before netlist lock.

| Block | Pin(s) | Backend module | SELFTEST block | Host command | Expected healthy reply | Blocker to real PASS |
|---|---|---|---|---|---|---|
| **Reader MCU** | ESP32-S3-WROOM-1-N16R8 (octal PSRAM → GPIO 26–37 reserved) | `reader_main` | (whole verdict) | `HELLO` / `STATUS` | `BOOT` event; `profile.model="Polaris One"` | — |
| **Display MCU** | ESP32-S3-WROOM-1 (**quad** PSRAM → 33–37 free for RGB) | `display` fw | `displayUart` (indirect) | `PING_DISPLAY` | `DISPLAY_RX` `detail="pong"` | display fw flashed + UART crossed |
| **OV9281 camera** | DVP D0–D7 = 1,2,3,4,5,6,10,11; XCLK 21; PCLK 16; VSYNC/HREF 15/7; SCCB 8/9 | `phx_camera` / `phx_camera_lcdcam` | `camera` | `SELFTEST`, then `CAPTURE` | `camera.ok=true`, chip id `0x92/0x81` | **B2** real LCD_CAM DVP capture |
| **ST7701S display** | SPI CS/SCK/SDA 10/12/11; RST 14; BL 13; RGB565 on 1–9,33–42,21 | `display` ui | (display side) | `PING_DISPLAY` + visual | panel renders boot/idle | A-01 panel sign-off + **B6** |
| **Touch (GT911)** | I2C SDA/SCL 47/48; INT/RST 45/46 (strapping-OK) | `phx_touch` (display) | (display side) | tap in display UI | touch/`ui_action` event | A-01 + **B6** |
| **NFC (ST25R3916)** | SPI 38–41 + IRQ 14, **or** I2C 12/13 | `phx_nfc` | `nfc` | `NFC_READ` | `present=true`+uid, or WARN "no tag" | **B4** real frontend driver |
| **RGB/UV illumination** | PCA9685 over I2C 12/13 (A15); status ring WS2812 on GPIO 42 | `phx_led` / PCA9685 | `led` | `LED_TEST` | acknowledgement | **B3** constant-current drivers + UV |
| **Charger / fuel-gauge** | BQ24296 + MAX17048 on I2C 12/13 | `phx_battery` | `battery` | `BATTERY` | percent / voltage / charging | **B5** real I2C telemetry |
| **Heater / NTC** | PWM `-1`, chamber/safety ADC `-1` (placeholders → safe-off) | `phx_thermal_runtime` / `phx_heater_backend` | `thermalChamber` | `phx_thermal_status` | `available:false` → safe-off (WARN) | **B11** heater hw + real backend |
| **SD / FAT storage** | SDMMC/SPI (TBD on PCB) | `phx_bulk_store` | (n/a) | (host export path) | RAM fallback OK; FAT on-target | **B8** on-target SD tier |
| **UART Reader↔Display** | UART1 TX/RX 17/18 (**crossed** cable) | `reader_main` link | `displayUart` | `PING_DISPLAY` | `pong` round-trip | display fw + correct wiring |

**Safety invariants checked at bring-up:** heater is `available:false`/duty 0 until
a real backend + both NTCs exist (never auto-on); a non-camera MEASURE frame is
never reportable (QC FAILs); barcode decode without a pixel backend is
`not_available`, not a crash.

## 1. Flashing procedure and order

Each board is an independent ESP32-S3 application built from its own
project directory. Build + flash each separately.

**Recommended order: display first, then reader.** Rationale: the reader
drives the display over UART (`set_state`, OTA). Bringing the display up
first means that when the reader boots, the display is already listening
and you can see state changes immediately.

### Display board
```sh
cd firmware/display_esp32s3
idf.py set-target esp32s3
idf.py -p <DISPLAY_PORT> flash monitor
```
Expected boot log line:
```
phoenix_display: Phoenix Display starting, protocol <ver>
{"device":"display","event":"BOOT","state":"boot",...}
```

### Reader board
```sh
cd firmware/reader_esp32s3
idf.py set-target esp32s3
idf.py -p <READER_PORT> flash monitor
```
Expected: the reader boots, runs `phx_boot_init`, starts the 10 Hz
boot-tick task, and answers on its host channel.

> If `idf.py flash` cannot auto-detect the port, hold the BOOT/IO0
> strap low while pulsing reset to force the ROM bootloader, then flash.

---

## 2. UART / USB command surface

### 2.1 Host → Reader (USB-CDC, line-oriented)

Two equivalent forms are accepted on the reader's host channel:

**Legacy ASCII (one word per line)** — quickest for manual bring-up:
```
HELLO  HELP  STATUS  SELFTEST  BATTERY  CALIBRATE  CAPTURE  MEASURE
HEALTH  NFC_READ  LED_TEST  PING_DISPLAY  DISPLAY_IDLE  DISPLAY_BUSY
DISPLAY_UI_STATUS  DISPLAY_UI_SETTINGS  DISPLAY_UI_CALIBRATE  DISPLAY_UI_MEASURE
DISPLAY_UI_TIMER_STATUS  DISPLAY_UI_TIMER_START  DISPLAY_UI_TIMER_STOP
```

**JSON envelope** — the production wire format:
```json
{"reqId":"1","method":"phx_system_selftest","params":{}}
```
Implemented methods include: `phx_device_hello/status`, `phx_battery_read`,
`phx_system_selftest`, `phx_system_health_read`, `phx_calibration_read/run`,
`phx_factory_test_start/status/abort`, `phx_image_capture`,
`phx_measurement_run`, `phx_cartridge_nfc_read/write`,
`phx_cartridge_status`, `phx_led_indication`,
`phx_firmware_status/upload/apply`, `phx_assay_list/get`,
`phx_settings_read/write`, `phx_rtc_read/write`, `phx_wifi_*`,
`phx_run_context_*`, `phx_incubation_timer_*`, and `phx_results_*`.

**Via the host tool:**
```sh
python3 host_tools/phoenix_host.py --port <READER_PORT> selftest
python3 host_tools/phoenix_host.py --port <READER_PORT> status
python3 host_tools/phoenix_host.py --port <READER_PORT> system-health
python3 host_tools/phoenix_host.py --port <READER_PORT> \
        envelope --method phx_system_selftest --params-json '{}'
python3 host_tools/phoenix_host.py --port <READER_PORT> \
        run-context-set --patient-number PT-001 --sex F --age 42
python3 host_tools/phoenix_host.py --port <READER_PORT> \
        timer-start --incubation-seconds 900
python3 host_tools/phoenix_host.py --port <READER_PORT> \
        results-list --page-size 4
python3 host_tools/phoenix_host.py --port <READER_PORT> \
        envelope --method phx_settings_write \
        --params-json '{"employeeName":"Operator 1"}'
```

**Automated reader smoke test:**
```sh
python3 host_tools/phoenix_smoke_test.py --list-ports
python3 host_tools/phoenix_smoke_test.py --port <READER_PORT>
python3 host_tools/phoenix_smoke_test.py --port <READER_PORT> --include-calibration
```
The default path checks `HELLO`, `STATUS`, `SELFTEST`, display-menu action
simulation (`DISPLAY_UI_STATUS`, `DISPLAY_UI_SETTINGS`, `DISPLAY_UI_MEASURE`)
and `PING_DISPLAY`. Use `--include-calibration` only when it is acceptable to
write the current factory-default calibration record to NVS.

### 2.2 Reader ↔ Display (UART1, 115200 8N1, GPIO17/18)

JSON line ops the display answers:
```json
{"op":"ping"}                        -> {"op":"pong","value":"display"}
{"op":"status"}                      -> {"op":"status","state":"...","ota":{...}}
{"op":"set_state","state":"idle"}    -> display switches UI state
{"op":"phx_firmware_reboot"}         -> apply staged display OTA image
```
Plus a binary **`DXIM`**-framed OTA image stream on the same UART (handled
ahead of the JSON line parser).

From the host you can exercise this indirectly: `PING_DISPLAY`,
`DISPLAY_IDLE`, `DISPLAY_BUSY`, `DISPLAY_UI_*` make the reader send the
matching op to the display.

---

## 3. First-power-on validation of A-01 / A-02 / A-03

Run `SELFTEST` once the reader is up — it probes all three subsystems and
returns a JSON object with a `"probed"` flag per device. Then use the
targeted commands below and, where needed, a scope/meter on the listed
signals.

### A-01 — Display (ST7701S + touch)

| What to confirm | How | Pass signal |
|---|---|---|
| Panel init | watch display boot log | no `ST7701S init returned <e>` warning; panel shows the boot UI (colored state boxes) |
| SPI config burst | scope CS/SCK/SDA at boot | one short SPI transaction, then quiet |
| RESET | scope RESET | single active-low pulse before init |
| RGB stream | scope PCLK/DE/HSYNC/VSYNC | continuous timing while rendering |
| Backlight | scope backlight GPIO | PWM present; brightness changes |
| State change | host `DISPLAY_BUSY` / `{"op":"set_state","state":"measuring"}` | on-screen UI changes within ~50 ms |
| Touch chip | display boot log from `phx_touch_init` | `FT6x36 detected` or `GT911 detected` over I2C |

A-01 is **locked** when the panel renders and at least one state change is
visible, and the touch controller is auto-detected.

### A-02 — Camera (OV9281)

| What to confirm | How | Pass signal |
|---|---|---|
| Sensor present | `SELFTEST` | `"camera":{...,"chip":"OV9281","probed":true}` |
| Chip-ID read | SCCB read of regs 0x300A/0x300B | returns **0x9281** (else log: `Unexpected sensor ID ... (expected 9281)`) |
| XCLK | scope XCLK pin | ~24 MHz clock into the sensor |
| SCCB bus | scope camera SDA/SCL | I2C ACK from the sensor address |
| Frame capture | host `CAPTURE` | DVP PCLK/VSYNC/HREF toggle; capture returns without error |
| End-to-end read | host `MEASURE` on a real strip | `acquisition.source:"camera"`, control + test line `detected:true`, and `reportable:true`. Bring-up synthetic fallback is explicitly `reportable:false`. |

A-02 is **locked** when `SELFTEST` shows `chip:"OV9281", probed:true` and a
real `CAPTURE` produces a frame the pipeline can analyse.

### A-03 — NFC (ST25R3916 default; PN5180 alternative)

| What to confirm | How | Pass signal |
|---|---|---|
| Frontend wired | `SELFTEST` | `"nfc":{"frontend":"ST25R3916"|"PN5180","probed":...}` |
| Chip register read | SPI read of the IC's ID register | expected device ID for the chosen frontend |
| RF field | meter/probe the antenna | field energises during a read |
| Tag read | host `NFC_READ` with a cartridge in the slot | returns a non-empty tag UID + decoded metadata (CRC OK) |
| **Tag chemistry** | inspect the returned tag type | confirms ISO14443A vs ISO15693 → **locks the A-03 chip choice** |

A-03 is **locked** when `NFC_READ` returns a real cartridge UID + valid
metadata, AND the tag chemistry is confirmed (this is the one item the
decision brief flagged as needing the physical cartridge — see brief §3).

---

## 3a. Heated cartridge channel bring-up (optional — C-144/C-145)

Only relevant on a board variant that fits the heated adapter. The heater is
**OFF by default** and **fail-closed**: it cannot run without a registered
`phx_heater_backend` and two valid NTCs, and any sensor fault forces duty 0.
Bring it up in this order — do **not** energise the heater element until every
safe-state check passes.

**Prerequisites (firmware + PCB):**
- `phx_board_config.h`: set `PHX_BOARD_HAS_THERMAL_CHAMBER = 1` and assign real
  values for `PHX_BOARD_HEATER_PWM_GPIO`, `PHX_BOARD_THERMAL_CHAMBER_ADC_CHANNEL`,
  `PHX_BOARD_THERMAL_SAFETY_ADC_CHANNEL` (placeholders ship as `-1`).
- A real `phx_heater_backend` (LEDC PWM apply + dual-NTC ADC read) registered at
  boot via `phx_heater_backend_set()`. Without it, enable refuses and PWM is a
  no-op by design.
- Chamber NTC at the cartridge reaction zone; safety NTC near the
  electronics/battery zone. Thermal isolation from battery/camera/display fitted.

| What to confirm | How | Pass signal |
|---|---|---|
| Feature present | `SELFTEST` | `"thermalChamber":{"present":true,...}` (absent board → `"not_fitted"`, never FAIL) |
| Safe at rest | `SELFTEST` with heating disabled | `thermalChamber.ok = true`, detail "present, disabled" |
| Backend gate | `phx_thermal_enable` with **no** backend registered | enable refused; runtime stays `DISABLED`, duty 0 |
| Sensor fail-closed | disconnect/short the chamber NTC, then enable | state `FAULT`, `dutyPct = 0`, warning `sensor_invalid`; `SELFTEST` → FAIL |
| Safety-NTC priority | drive safety NTC above its limit (~38 °C) while chamber is cold | latches `FAULT`, duty 0 — safety zone always wins over chamber target |
| Heating ramp | both NTCs valid, `phx_thermal_enable` | `PREHEAT` → rising chamber temp → `STABILIZING` → `READY` near 40 °C |
| Over-temp clamp | bench-heat the chamber toward 42 °C | duty drops; chamber never commanded above `chamber_max` (~42 °C) |
| Clear + resume | after a cleared fault, `phx_thermal_clear_fault` then enable | leaves `FAULT`, re-probes, resumes only if sensors valid |
| Disable forces off | `phx_thermal_disable` mid-heat | `DISABLED`, `dutyPct = 0`, `heaterAllowed = false` immediately |

Thermal-bench acceptance: chamber holds 40 ± 0.5 °C, never exceeds ~42 °C; the
electronics/battery-zone NTC never exceeds ~38 °C during a worst-case hold; pull
either NTC connector at any time → heater de-energises within one control tick.
Battery/charge safety takes priority over reaching the chamber target.

The `phx_thermal_*` host commands above are **reserved/planned** — the pure
runtime (`phx_thermal_runtime`) and its JSON contract exist and are host-tested
(C-145), but the reader-side envelope wiring lands with the real hardware
backend (see `docs/PROTOCOL_CONTRACT.md`, "Phoenix thermal extension").

---

## 4. 5-minute smoke-test sequence

After both boards are flashed and powered:

1. `HELLO` → reader identifies itself.
2. `STATUS` → uptime, calibration-present flag, power mode.
3. `SELFTEST` → check `camera.probed`, `battery.probed`, `nfc` block,
   cartridge-codec self-test result.
4. `PING_DISPLAY` → expect the display `pong` (validates the reader↔display
   UART link).
5. `DISPLAY_BUSY` then `DISPLAY_IDLE` → watch the panel change (A-01).
6. `BATTERY` → BQ24296 I2C comms + charge state.
7. Insert a cartridge → `NFC_READ` → UID + metadata (A-03).
8. `CAPTURE` then `MEASURE` → frame + line detection (A-02).

If steps 3/4/5/7/8 pass, the three blockers A-01/A-02/A-03 are
functionally validated on the physical hardware and can be moved from
RECOMMENDED to CONFIRMED in `COORDINATION.md`.

The first six checks can be run by the automated reader helper:
```sh
python3 host_tools/phoenix_smoke_test.py --port <READER_PORT>
```

Before real NFC hardware is locked, the cartridge codec/readback path can be
tested with generated clean-room V4 metadata fixtures:
```sh
python3 host_tools/phoenix_cartridge_smoke.py --dry-run --profile lft-color
python3 host_tools/phoenix_cartridge_smoke.py --port <READER_PORT> --profile lft-color
python3 host_tools/phoenix_cartridge_smoke.py --port <READER_PORT> --profile dry-chem
python3 host_tools/phoenix_cartridge_smoke.py --port <READER_PORT> --profile microfluidic-trf
```
These profiles cover colorimetric lateral-flow, dry-chemistry colorimetric,
and microfluidic time-resolved-fluorescence metadata shapes. They validate the
host JSON envelope, base64 binary payload handling, V4 codec, mock NFC storage,
and `phx_cartridge_nfc_read` decoded summary. They are synthetic bring-up
fixtures, not clinical assay definitions.

---

## 4a. Reader bring-up & safety validation (`phoenix_hardware_bringup.py`)

Runs the whole sequence (HELLO → STATUS → SELFTEST → BATTERY → NFC_READ →
CAPTURE → MEASURE → results-list) and prints **PASS / WARN / FAIL** per step,
with the Class-A safety rule enforced on MEASURE.

```sh
python3 host_tools/phoenix_hardware_bringup.py --port <READER_PORT>
python3 host_tools/phoenix_hardware_bringup.py --port <READER_PORT> --strict-camera
python3 host_tools/phoenix_hardware_bringup.py --port <READER_PORT> --allow-synthetic
```

What the MEASURE step checks in the result JSON:
- `acquisition.source` present and one of `camera` / `synthetic` / `none`;
- `qc`, `reportable`, `interpretation` (status/severity/label/referenceRange)
  and `resultRecordId` all present;
- **the safety rule** (see below).

### When is a result actually reportable?

| `acquisition.source` | Meaning | `reportable` | MEASURE verdict |
|---|---|---|---|
| `camera` | real OV9281 optical frame | `true` (if QC ok) | PASS (WARN if `qc.verdict=WARN`) |
| `synthetic` | bring-up fallback frame (NOT a real read) | must be `false`, `qc.verdict=FAIL` | FAIL by default; WARN with `--allow-synthetic`; FAIL with `--strict-camera` |
| `none` | no usable frame captured | must be `false`, `qc.verdict=FAIL` | FAIL |

**Hard safety failure:** if `source != camera` but `reportable=true`, or the
QC verdict is not `FAIL`, the tool reports a `SAFETY VIOLATION` FAIL — a
non-camera frame must never be presented as a real, reportable result
(IVDR Class A; see `phx_qc` `require_real_frame` and `phx_acquire`).

Use `--strict-camera` for production acceptance (a real frame is mandatory)
and `--allow-synthetic` during bench bring-up before the camera is fitted
(synthetic frames pass as WARN, but only while still correctly
non-reportable). The validation logic is unit-tested in
`tests/host/test_hardware_bringup.py` (no device required).

---

## 4b. First power-on checklist (exact order) — C-160

Run top to bottom the first time a physical board powers on. The automated
`phoenix_hardware_bringup.py` covers steps 3–12; the table is the manual
fallback and the acceptance reference.

| # | Step | Command | Expected | PASS / WARN / FAIL |
|---|---|---|---|---|
| 1 | **Flash display** | `idf.py -C firmware/display_esp32s3 flash monitor` | boot log, panel lights | build+flash OK |
| 2 | **Flash reader** | `idf.py -C firmware/reader_esp32s3 flash monitor` | `BOOT` "Polaris One clean-room firmware" | build+flash OK |
| 3 | **HELLO** | `HELLO` | `BOOT` event, fw version | reply present = PASS |
| 4 | **SELFTEST** | `SELFTEST` | per-block `{ok,warning}` + verdict | broken fitted block = FAIL; not-fitted = WARN |
| 5 | **HEALTH** | `HEALTH` | consolidated health snapshot | parseable = PASS |
| 6 | **PING_DISPLAY** | `PING_DISPLAY` | `DISPLAY_RX detail="pong"` | pong = PASS; none = WARN (FAIL w/ `--strict-display`) |
| 7 | **LED_TEST** | `LED_TEST` | ring/illumination ack | ack = PASS |
| 8 | **NFC_READ** | `NFC_READ` | tag uid+metadata, or empty slot | tag = PASS; empty = WARN; frontend fault = FAIL |
| 9 | **CAPTURE** | `CAPTURE` | frame metadata + source | reply = PASS |
| 10 | **BARCODE_DECODE** (dry-run) | `{"method":"phx_barcode_decode","params":{"purpose":"cartridge"}}` | `status:"not_available"` until a decoder backend | `not_available` = WARN (expected); accepted = PASS |
| 11 | **THERMAL_STATUS** | `{"method":"phx_thermal_status","params":{}}` | `available:false`, `dutyPct:0`, `heaterAllowed:false` | safe-off = WARN; enabled+fault = FAIL |
| 12 | **MEASURE** (source check) | `MEASURE` | `acquisition.source` = `camera` vs `synthetic` | camera+reportable = PASS; synthetic → must be **non-reportable** (else hard FAIL) |

One-liners with the validator tool:

```sh
# bring-up board with a synthetic frame still allowed (no camera yet):
python3 host_tools/phoenix_hardware_bringup.py --port <READER> --allow-synthetic
# release gate: demand a real camera frame AND a live display link:
python3 host_tools/phoenix_hardware_bringup.py --port <READER> --strict-camera --strict-display
```

The **synthetic-vs-camera flag** is the decisive safety check: a `synthetic`
(or `none`) acquisition source must come back `reportable:false` with QC `FAIL`.
If a non-camera frame is ever `reportable:true`, the tool reports a hard
SAFETY-VIOLATION FAIL. Only a real OV9281 frame may be reportable.

## 5. Known bring-up caveats (from the firmware today)

- `MEASURE` still synthesises a bright-strip frame as a fallback if real
  ROI auto-detection does not yet trigger on the live camera path; replace
  with a real captured frame during A-02 bring-up.
- Power management (`phx_power`) is wired as **status/policy only** — no
  real display dim / sleep / power gating until the board wake-source and
  battery policy are confirmed.
- The status-LED ring stays on the dummy backend until
  `PHX_READER_STATUS_RING_DATA_GPIO` is set to a real GPIO.
- OTA runs unsigned in dev builds; set `PHX_READER_OTA_REQUIRE_SIGNATURE`
  + the real P-256 public key for production (see `phx_board_config.h`).
