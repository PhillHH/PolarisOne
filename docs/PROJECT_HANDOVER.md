# Phoenix Reader — Project Handover Document

**Status:** Living document.
**Date last updated:** 2026-05-29.
**Audience:** Future engineer joining Phoenix, due-diligence reviewer,
or successor LLM session.

## 1. What Phoenix is

Phoenix is a clean-room successor to legacy optical lateral-flow /
ELISA / dry-chemistry IVD readers. It is built around dual
ESP32-S3-WROOM-1 microcontrollers (reader + display), a round
ST7701S 480×480 IPS panel, an OV9281 monochrome camera, and disposable
single-use cartridges with NFC-tagged metadata.

Phoenix is **the Polaris Diagnostics Europe project**. The work was
produced from public datasheets, open standards, and peer-reviewed
scientific literature under explicit clean-room rules
(`CLEAN_ROOM_RULES.md`).

## 2. Repository layout

```
DX365_CLEANROOM_CLONE/
├── COORDINATION.md                  ← single source of truth for tasks
├── README.md                        ← top-level overview
├── docs/                            ← specs + IVDR docs (20+ files)
├── firmware/
│   ├── shared_protocol/             ← envelope + protocol constants
│   ├── reader_esp32s3/
│   │   └── main/
│   │       ├── drivers/             ← camera, battery, LED, NFC, touch (display side)
│   │       ├── measurement/         ← ROI, 5PL, kinetic, TRF, dry chem, color chart
│   │       ├── store/               ← NVS-backed calibration, settings, audit, RTC, wipe, logs export
│   │       ├── network/             ← WiFi, MQTT cloud, BLE provisioning
│   │       ├── ota/                 ← state machine + ESP-IDF backend + signature verify
│   │       ├── cartridge/           ← auto-mount + presence FSM
│   │       ├── metadata/            ← V4 binary codec
│   │       └── reader_main.c + phx_boot.c + phx_factory.c + phoenix_model.c
│   └── display_esp32s3/
│       └── main/
│           ├── drivers/             ← ST7701S + LCD_CAM RGB + touch
│           ├── ui/                  ← render + i18n
│           ├── ota/                 ← display-side receiver
│           └── display_main.c
├── host_tools/
│   ├── phoenix_host.py              ← serial bring-up + JSON envelope CLI
│   └── phoenix_ota_tool.py          ← signed OTA package builder
├── tools/
│   └── README.md
├── tests/host/                      ← 5+ host test suites
└── .github/workflows/ci.yml         ← build + grep + SBOM
```

## 3. How development happened

Two LLMs (Anthropic Claude + OpenAI Codex CLI) worked in the same
repository under shared rules. The trail is preserved in:

- `COORDINATION.md` — all tasks with owner + status
- `HANDOFF_TO_CODEX.md` + `HANDOFF_FROM_CODEX.md`
- Each file's docstring cites its public source
- Git commit history (when this repo is git-init'd)

This is a deliberate audit-trail design so the development can be
re-verified independently by counsel, investors, or notified bodies.

## 4. What works today (no hardware)

- Both firmwares build green in ESP-IDF v5.1.x
- 5 host test suites pass (envelope, concentration, kinetic + TRF +
  dry chemistry, OTA state machine, color chart)
- `phx_boot_init()` wires every optional module
- JSON envelope protocol round-trips through reader_main.c
- OTA signed package can be built end-to-end via
  `host_tools/phoenix_ota_tool.py`
- CI/CD runs on every push

## 5. What requires hardware

- LCD_CAM camera DVP capture backend
- LCD_CAM display RGB18 pixel pump
- Real WS2812 RMT driver activation
- Real NFC frontend (PN5180 or ST25R3916)
- Real battery + fuel gauge readings
- Touch panel calibration
- Optical calibration values (xBias, yBias, scaleFactor, color matrix)
- Clinical assay-specific 5PL coefficients

## 6. Outstanding hardware decisions

| ID | Decision |
|---|---|
| A-01 | Final display panel choice (ST7701S confirmed?) |
| A-02 | Final camera module (OV9281 confirmed?) |
| A-03 | Final NFC chip (PN5180 vs ST25R3916) |
| Fuel gauge | BQ27Z561 vs MAX17048 |
| Touch | FT6336U vs GT911 |

## 7. Outstanding regulatory work

- Notified Body selection + pre-submission meeting
- ISO 13485 certification audit
- IVDR Annex IX QMS audit
- Clinical performance study per assay
- EMC + safety external test reports
- EUDAMED account + SRN
- PRRC formal appointment

## 8. What to read first as a new engineer

1. `CLEAN_ROOM_RULES.md` (binding)
2. `COORDINATION.md` (project state)
3. `docs/FIRMWARE_BRINGUP_REQUIREMENTS.md`
4. `docs/PROTOCOL_CONTRACT.md`
5. `firmware/shared_protocol/phoenix_protocol.h`
6. `firmware/reader_esp32s3/main/phx_boot.c`
7. `docs/IVDR_TECHNICAL_DOC_INDEX.md`

## 9. What to read first as due diligence

1. `CLEAN_ROOM_DEFENSE_BINDER.md`
2. `COORDINATION.md`
3. `docs/IVDR_TECHNICAL_DOC_INDEX.md`
4. `docs/IVDR_GSPR_CHECKLIST.md`
5. `docs/SBOM.md`
6. `docs/PATENT_FTO_TEMPLATE.md`
7. `docs/QMS_ISO_13485_SUMMARY.md`

## 10. How to continue

If you are a human engineer:

1. Set up ESP-IDF v5.1.x and clone the repo.
2. Run `idf.py set-target esp32s3 && idf.py build` in each firmware dir.
3. Connect a board, flash, run `phoenix_host.py` to verify SELFTEST.
4. Pick an outstanding task from `COORDINATION.md`.

If you are a successor LLM:

1. Read `CLEAN_ROOM_RULES.md` and accept them.
2. Read `COORDINATION.md` to find an unfinished task or open `A-*`.
3. Pick a task or open question; write a header + implementation in
   the appropriate folder.
4. Cite the public source in your file docstring.
5. Update `COORDINATION.md` with date + owner + status.
6. Do not write into `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/`.

## 11. Known consolidations + cleanups still due

- Old reader_main.c is being re-cleaned by Codex; trust the latest
  commit
- The dual OTA-tool issue was resolved in C-55 (kept `phoenix_ota_tool.py`)
- Some IVDR docs reference each other; the master index is
  `IVDR_TECHNICAL_DOC_INDEX.md`

## 12. Contact

- Project owner: Adriano Zuccala
  ([adriano.zuccala.hh@gmail.com](mailto:adriano.zuccala.hh@gmail.com))
- Manufacturer: Polaris Diagnostics Europe GmbH
- Regulatory questions: PRRC per `IVDR_PRRC_ROLE.md`
- Legal / IP questions: counsel via `CLEAN_ROOM_DEFENSE_BINDER.md` §6

---

**This handover document is the canonical "where are we" snapshot. If
you read nothing else, read this + `COORDINATION.md`.**
