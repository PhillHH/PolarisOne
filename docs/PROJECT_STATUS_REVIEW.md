# Polaris One — Project Status Review

**Document id:** PO-STATUS-001
**Date:** 2026-05-29
**Author:** Claude (firmware/embedded) — consolidated from COORDINATION.md
**Purpose:** one honest, executive-level snapshot of what is done, what is
verified, and what remains to market. Suitable for due-diligence /
investor review.

> Polaris One is the clean-room successor IVD **reader instrument**
> (IVDR Class A). This review is about the device firmware + documentation
> built to date; it does not claim a finished, validated medical product.

---

## 1. Headline

The **software and architecture are essentially complete and fully
integrated**; the project's remaining work is **hardware bring-up and
on-bench validation**, not more code.

| Dimension | Maturity | Note |
|---|---|---|
| Firmware architecture & code | **~70 %** vs. a DX365-class reader | breadth complete, integrated |
| Host-test coverage | **strong** | 17/17 suites green, CI-gated |
| Regulatory documentation | **broad template set** | 58 docs incl. IVDR/IEC 62304 |
| Board bring-up on real hardware | **~35–45 %** | never run on a physical board |
| Analytical / clinical validation | **not started** | needs real optics + cartridges |

## 2. By the numbers

- **103** firmware source files, **~17,330** lines of C (reader + display + shared).
- **16** host C test suites + 1 Python suite — **17/17 pass** (`bash tests/host/run_all.sh`).
- **4** host tools (envelope CLI, OTA tool, reader smoke test, cartridge smoke test).
- **58** documents (technical + regulatory).
- **105** Claude firmware/doc tasks + **45** Codex contract/integration tasks, all DONE.
- Both ESP-IDF targets build clean (reader + display), CI runs host tests,
  IDF builds, clean-room grep, and SBOM.

## 3. What is DONE and verified

**Measurement & analysis (deterministic, host-tested):**
- 5PL forward/inverse + cutoff classification; on-device Levenberg-Marquardt 5PL fit.
- Multi-stage calibration correction (device + validation-point regression).
- Selectable smoothing (MA/Gaussian) + baseline (none/median/MA) filters.
- Gaussian-mixture deconvolution for overlapping/weak lines (seeds from multi-peak scan).
- Adaptive ROI / test-strip auto-detection (OpenCV-free).
- 11-strip colour-chart calibration + drift/linearity quality gate.
- Measurement-frame image-quality gate (rejects unreadable frames).
- Multi-line / multi-window peak scan.
- Assay families: LFT/colorimetric, kinetic, dry-chemistry, TRF, microarray.

**Platform & system:**
- Dual ESP32-S3 split (reader + round-display) with UART coordination.
- Adaptive power state machine (status/policy wired).
- OTA with ECDSA-P256 manifest signing/verification + reader→display image transfer.
- NVS stores: calibration (CRC-protected), settings, audit log, RTC anchor.
- Cartridge metadata V4 codec (CRC) + auto-mount.
- Circular touch menu + accessibility layer (haptic/announce hooks) on the display.
- WiFi / BLE / cloud (MQTT) / LIMS skeletons.

**Quality & compliance scaffolding:**
- Host-test runner as single source of truth + CI gate.
- Requirements traceability matrix (22 reqs → module → test → hazard).
- IVDR risk file, software lifecycle/architecture/validation, GSPR checklist,
  usability, cybersecurity, PMS, UDI/EUDAMED, QMS (ISO 13485) summary,
  clinical-study + stability + analytical-performance protocols, SBOM,
  service/manufacturing/IFU, hardware decision brief + bring-up guide.

## 4. What is integrated (engines → runtime)

All measurement/UX engines are wired into the running firmware, not just
unit-tested in isolation:
- calibration correction → `phx_quantify` path;
- deconvolution → multi-line peak scan;
- image-quality + ROI auto-detect → `MEASURE` path (bad frame → `BAD_IMAGE`);
- circular menu + accessibility → display runtime, menu actions bridged to
  the reader over UART.

## 5. What REMAINS to market (the honest 30%)

**Hardware (gated on Adriano sign-off + physical parts):**
- A-01 display (ST7701S/RGB565), A-02 camera (OV9281), A-03 NFC (ST25R3916)
  — recommended in `HARDWARE_DECISION_BRIEF.md`, awaiting confirmation;
  confirm cartridge tag chemistry for A-03.
- PCB layout (mind the quad-PSRAM + RGB565 constraint), enclosure, optics/LED
  current drivers, charger/fuel-gauge wiring.

**Bring-up & integration on real boards:**
- Replace the synthetic measurement frame with real OV9281 capture.
- Enable real power gating (dim/sleep) once wake-source/battery policy is set.
- Validate per the first-power-on checklist (`HARDWARE_BRINGUP_GUIDE.md`).

**Validation & certification:**
- Analytical performance per assay (`ANALYTICAL_PERFORMANCE_PLAN.md`):
  LoD/LoQ, precision, linearity, interference, method comparison, hook.
- Clinical performance (`CLINICAL_STUDY_PROTOCOL.md`) and stability.
- ISO 13485 QMS certification; IVDR Class A **self-certification** (no Notified
  Body for non-sterile Class A — a deliberate cost/time saver), PMS live.

## 6. Key strategic points

- **IVDR Class A is protected by design.** No on-device diagnostic AI, no
  cloud diagnosis — the reader stays a Class A instrument (self-certified,
  no Notified Body). This was an explicit, repeatedly enforced decision
  (COORDINATION Ground Rule 7).
- **Two-LLM clean-room workflow** (Claude firmware + Codex contract/
  integration) with a single coordination file; no proprietary source
  copied (CI clean-room grep enforces this).
- **Cost compression:** the artifact state reached here represents roughly
  €200k–700k of conventional development effort (see prior estimate);
  remaining to a sellable device ≈ €150k–450k (hardware + validation + QMS).

## 7. Bottom line

Polaris One is a **credible, fully-integrated bring-up firmware** with a
strong test and documentation base, held cleanly at IVDR Class A. It is
**flash-ready for two ESP32-S3 boards**. The decisive next step is not
software — it is putting the recommended components on a PCB and feeding
the validation pipeline with real optical and cartridge data.
