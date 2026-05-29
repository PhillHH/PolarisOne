# Phoenix Reader — Investor One-Pager

**Confidential — for prospective Phoenix investors.**
**Date:** 2026-05-29.

---

## The Opportunity

Quantitative point-of-care (POC) immunoassay readers are a EUR 3.0+
billion annual market growing 8% CAGR. Phoenix Reader is a clean-room
successor instrument designed for the EU IVDR regulatory framework
that came into full force in 2022.

## The Product

**Phoenix Reader** is a battery-powered, dual-MCU IVD instrument that
reads disposable single-use cartridges. Five measurement modes:

1. Endpoint lateral-flow (LFT)
2. Kinetic LFT (real-time)
3. Time-resolved fluorescence (TRF)
4. Dry chemistry
5. Microarray spot field

A round 480×480 touch screen + Wi-Fi/BLE/MQTT cloud + secure OTA.

## The Defensibility

- **Clean-room development methodology** — every line of code is
  authored from public datasheets and scientific literature with full
  source attribution per file (`CLEAN_ROOM_DEFENSE_BINDER.md`).
- **Two independently-operating LLMs** with cross-review, providing
  an auditable two-party development trail.
- **Patent FTO landscape** mapped in `PATENT_FTO_TEMPLATE.md`.
- **Phoenix-owned IP** in measurement pipeline, manifest format,
  reader-display OTA protocol.

## The Market

- Hospital point-of-care
- Primary-care clinics
- Mobile health units
- Pharmacy POCT
- Clinical research sites (CRO)

## The Regulatory Path

Phoenix Reader is being prepared for **IVDR CE marking** under
Class B/C (assay-dependent), with:

- Risk file per ISO 14971 (`IVDR_RISK_FILE.md`)
- Software lifecycle per IEC 62304 (`IVDR_SOFTWARE_LIFECYCLE.md`)
- Cybersecurity per IEC 81001-5-1 (`IVDR_CYBERSECURITY.md`)
- Usability per IEC 62366-1 (`IVDR_USABILITY.md`)
- GSPR checklist mapped to evidence (`IVDR_GSPR_CHECKLIST.md`)
- 26 IVDR technical-documentation templates

## The Tech Stack

- Dual ESP32-S3-WROOM-1 microcontrollers
- OmniVision OV9281 global-shutter mono camera
- Sitronix ST7701S 480×480 round IPS touch panel
- TI BQ24296 battery management
- PN5180 or ST25R3916 NFC for cartridge ID
- WS2812 status ring + 5-channel measurement illumination
- ESP-IDF v5.1.x, mbedTLS, NimBLE, MQTT

## The Status (today)

- **~14,000 lines** of clean-room C, Python, YAML
- **Both firmwares build green** in ESP-IDF v5.1.x
- **5 host test suites** pass in CI
- **Continuous Integration** on GitHub Actions (build + clean-room
  grep + SBOM)
- **End-to-end OTA pipeline** including ECDSA-P256 signing host tool
- **26 IVDR / business documents** in the data room
- Pending hardware decisions A-01 / A-02 / A-03 unblock first PCB spin

## The Team

- Founder + project owner: Adriano Zuccala (Polaris Diagnostics
  Europe GmbH)
- Engineering work-product produced under Adriano's direction
- Pending hires: PCB designer, RA lead, clinical lead, PRRC

## The Ask

Phoenix is raising a seed round to fund:

1. **First PCB spin** + 100-unit engineering build
2. **First clinical performance study** (CRP as the lead assay)
3. **ISO 13485 + IVDR Annex IX QMS audit** prep
4. **First two engineering hires**
5. **6-month runway** to demonstrable hardware bring-up

| Use of funds | Tranche |
|---|---|
| Hardware engineering (PCB + enclosure) | 35% |
| Clinical performance study (1 assay) | 25% |
| Regulatory (NB engagement + QMS) | 20% |
| Team (2 engineers + RA + clinical) | 15% |
| Operating runway | 5% |

## The Differentiation

- **Built clean-room first** — defensible IP, no inherited dependency
  on any vendor's proprietary code
- **Multi-mode measurement** in a single reader
- **Cloud-native PMS** loop from day one
- **EU-first compliance** — IVDR-native rather than retrofitted
- **Modular firmware architecture** with backend hooks for
  hardware-independent module swaps

## The Risks (disclosed)

- Hardware bring-up timing depends on supplier confirmations
- Clinical performance per assay drives time-to-market
- Notified Body backlog under IVDR
- Cybersecurity threat landscape evolves
- Cartridge manufacturer relationship not yet defined
- Active legal disputes with prior distribution counterparties (see
  data room, separate counsel briefing)

## Data Room Index

See `IVDR_TECHNICAL_DOC_INDEX.md` for the structured technical
documentation. See `PROJECT_HANDOVER.md` for the engineering-level
"what is built and where" snapshot. See `CLEAN_ROOM_DEFENSE_BINDER.md`
for the IP-defensibility evidence package.

## Contact

Adriano Zuccala — adriano.zuccala.hh@gmail.com
Polaris Diagnostics Europe GmbH

---

## Annex: Phoenix at-a-glance

```
Code size       : ~14,000 lines
Modules         : ~35 firmware modules
IVDR documents  : 20+
Host tests      : 5+ suites
CI jobs         : 4 (build, host-tests, clean-room grep, SBOM)
Languages       : C, Python, YAML, Markdown
Time-to-build   : seconds for host tests, minutes for full firmware
LLM hours used  : ~12 hours across 2 LLMs + human direction
```
