# Polaris One — Remaining-Work Backlog ("was noch zu tun ist")

**Date:** 2026-05-30 · supersedes the "remaining 30%" section of
`PROJECT_STATUS_REVIEW.md` (which is stale: it predates C-116...C-121, the
temperature-compensation work, the structured SELFTEST and the firmware-health
snapshot). Current host status: **52/52 host suites green**; reader `idf.py`
build OK from the latest firmware build path (55% app-partition free). Sources for this list: `DX365_RECHECK_2026-05-29.md`,
`DX_CARE_STUDIO_FIRMWARE_COMPARISON.md`, `DX_STUDIO_GENERATION_FLOW_REVIEW.md`.

Three buckets: **A = software we can do now** (host-testable, no PCB) -
**B = hardware-gated** (needs the board/parts) - **C = validation & regulatory**.
Effort: S = hours, M = 1–3 days, L = a week+.

> **Branding/Naming: DONE in C-158.** Product name is locked to **Polaris One**
> across firmware/UI/host-tools/API/user docs; internal `phx_*`/`phoenix_*`
> namespace kept; legacy names (DX365/Igloo/Dx Care/Dx Studio/Goodcare) are
> source-only references. See `docs/PRODUCT_NAMING_POLICY.md`.

---

## A. Software now — no hardware required (host-testable)

| # | Item | Module(s) | Effort | Value |
|---|---|---|---|---|
| A1 | **DONE in C-128:** blank-referenced signal `tlDivBl = (BL-TL)/BL` + `findCorrespondingBlank` (dry-chem, most-recent blank before test within 7 min) | `phx_concentration` | M | ★★★ real assay capability |
| A2 | **DONE in C-130:** per-RGB-channel 5PL coefficient sets (`test/div/blankDiv {R,G,B}`) + dry-chem peak mapping R=height / G=value / B=integral | `phx_concentration`, `phx_assay_model` | M | ★★★ |
| A3 | **DONE in C-123:** per-channel R/G/B temperature compensation + bias (extends C-120 from one scalar to R/G/B) | `phx_temp_comp` | S–M | ★★★ matches device |
| A4 | **PARTIAL in C-139/C-140/C-143/C-146/C-147/C-148/C-150/C-152/C-154/C-156/C-157/C-159/C-161:** Barcode/UDI identity layer for already-decoded DataMatrix/Code128/QR/GS1/NFC payloads (GTIN/lot/serial/ref/expiry, PCB/sticker roles, QC-C/QC-F classification), now bound into Factory-QC step validation, a LOT/REF/test metadata-cache policy, a CRC-protected persistence blob, reader NVS/runtime commands, a `phx_cartridge_preflight` gate, a clean single-scan bridge (`phx_barcode_scan_parse`), a multi-candidate decode bridge `phx_barcode_decode`, a host-side metadata resolver that scans local DX365-style JSON plus real nested Dx Studio/Goodcare ZIP exports and emits `phx_metadata_cache_import` envelopes without patient data, an end-to-end onboarding dry-run plan from decode to ready-offline preflight, and a Studio-export converter that emits neutral single- and multi-strip cartridge metadata plus V4 golden vectors from `project.json`. **Decode/import/onboarding bridge largely done.** Remaining: port a real pixel/image decoder library (ZXing-class or equivalent) onto the backend seam + on-target camera-ROI capture, optional authenticated network/cloud polling around the local resolver, real serial bench execution, and optional RAR/binary-metadata vector support | `phx_identity`, `phx_barcode_scan`, `phx_barcode_decode`, `phx_metadata_cache`, `phx_metadata_cache_store`, `phx_cartridge_onboarding`, `phoenix_metadata_resolver`, `phoenix_onboarding_smoke`, `phoenix_studio_export`; future pixel-decoder backend | L (2D) | ★★ decode/import/onboarding bridge done; real pixel decoder pending |
| A5 | **DONE in C-133:** Lens-distortion compensation (`useLensCompensation`) feed point before image quality / ROI / measurement; disabled until bench optical coefficients exist | `phx_lens`, `reader_main`, `phx_roi_detect` | M | ★★ |
| A6 | **DONE in C-124:** 5PL inverse out-of-range guard — return invalid when I ∉ [min(A,D),max(A,D)] | `phx_concentration` | S | ★★ safety/robustness |
| A7 | **DONE in C-126:** interpretation alignment — status enum (NOT_VALID / VALID_RANGE / BELOW / EQUALS_LOWER_ZERO / ABOVE / CONTROL_BELOW) + +/-10% boundary band | `phx_interpret` | S–M | ★★ |
| A8 | **DONE in C-125:** V4 codec exactness — algorithm byte RGB-channel field; cameraBrightness enums (cartridge 0x00/dipstick 0x08/dry-chem 0x10; TRF 0x01/fluo 0x02/colorimetric 0x04); marker `deviation=round(size*1.5)`, force-even | `phx_cartridge_metadata` | S | ★★ byte-compat |
| A9 | **DONE in C-131:** Full test/control/div(+RGB) 5PL triplet persistence through assay catalog + import/export | `phx_assay_catalog` | M | ★★ |
| A10 | **DONE in C-159/C-161:** Golden V4 cartridge-metadata vector path from real Studio export: nested `project.json` -> neutral Polaris metadata JSON -> `phoenix_cartridge_smoke.py` V4 binary vector. Verified against the CPV single-strip export and the GC704L/GC704R split-panel pair inside the Goodcare WhatsApp archive without copying real attachments into the repo. C-161 adds `--combine-lot-ref` for multi-strip vectors (GC704: 2 strips, 2 controls, 7 assays, 7 test markers, 455 bytes). Remaining extension: feed those vectors into firmware result-order replay tests and real serial bench import | `phoenix_studio_export`, `phoenix_cartridge_smoke`, tests | S | ★★ |
| A11 | **DONE in C-132:** Legacy Care numeric → Polaris error mapping + compat aliases in `error.compat` | protocol/errors | S | ★ |
| A12 | **DONE in C-127:** multi-strip result ordering & validation — new pure `phx_result_order` (controls-first per strip, count = controls+assays, fail on invalid control / missing test) + host tests | `phx_result_order` (new) | S | ★★ |
| A13 | **DONE in C-129:** LED indication state names (`IDLE` / `STATE_FAST_ROTATION` / `STATE_DOUBLE_FLARE`) mapped to `phx_led` states with host tests | `phx_led` | S | ★ |
| A14 | **DONE in C-136:** SD/FAT bulk-storage tier design (raw images + audit/logs), bounded RAM fallback + FAT backend behind a backend iface | `phx_bulk_store` | M | ★★ (real benefit on HW) |
| A15 | **DONE in C-134:** GPIO-2 conflict resolved (GPIO 2 = camera/RGB data line; reader status LED -> GPIO 47, display status LED -> GPIO 44) | docs/pinmap | S | ★★ unblocks PCB |
| A16 | **DONE in C-153:** Median-baseline + 1st-derivative peak extractor: sliding median baseline, smoothed derivative zero-crossing candidate detection, boundary expansion back toward baseline, and height/integral/width/SNR output. Complements the existing local-minimum/Gaussian-deconv path and is host-tested on weak lines, close pairs, broad dry-chem fields, integral-vs-width behaviour and flat-profile rejection | `phx_measurement` | M | ★★ |
| A17 | **DONE in C-151:** per-channel linear colour calibration with R2 acceptance gate: independent R/G/B `reference = slope * measured + offset` fits, per-channel R2 metrics, configurable validity threshold defaulting to 0.98, saturated/too-small patch skipping, and corrected RGB apply helper. This complements the 3x3 matrix solver with a factory-style linearity acceptance path | `phx_color_chart` | M | ★★ |
| A18 | **DONE in C-137:** 2-point linear runtime quantitation mode (slope/offset from low/high QC anchors, clamp ≥0) + selectable `phx_quant_mode_t {5PL_RAW, 5PL_ADAPTIVE, LINEAR_2POINT}`; new pure module + host tests | `phx_linear_quant` (new) | S | ★★ (Nova mining) |
| A19 | **DONE in C-144:** heated cartridge-channel control policy for a future 40 C adapter/measurement chamber: PREHEAT/STABILIZING/READY/HOLDING/FAULT, proportional heater duty, chamber + safety sensor fail-closed gates, hard overtemperature and preheat-timeout latch | `phx_thermal_chamber` | S | ★★ heated-adapter foundation |

A16–A18 are net-new items distilled from the Nova/Gemini design chat (see the
COORDINATION note 2026-05-29). Class-A AVOID list from that chat: predictive
diagnostics, patient-history plausibility, on-device TinyML / learning profiles,
cloud ML auto-compensation — must NOT be adopted (Ground Rule 7).

**Recommended near-term order (software-now):** A4 image-decoder bridge ->
result-order replay tests from C-161 vectors -> host/cloud metadata polling
around C-143/C-146/C-147.
(A5, A14, A15 are landed; the **factory/periodic QC software mode** from
`READER_QC_KIWA_STEP_REVIEW.md` is now **DONE in C-138** as `phx_factory_qc`
— the software side of B10; the factory jig + real step probes remain
hardware-gated. The **QC-valid-until policy** (IFU one-year model, Settings/About
status) is **DONE in C-142** as `phx_qc_validity`; remaining: wire it to the real
RTC + persistent setting + Reader->Display snapshot. The next pure-software gap with high DX365 parity value is
the actual barcode image-decoder bridge into `phx_cartridge_preflight`,
host-cloud polling around C-143/C-146/C-147, plus firmware result-order replay
against C-161 multi-strip vectors.)

## B. Hardware-gated — needs the PCB / parts

| # | Item |
|---|---|
| B1 | **A-01/A-02/A-03 sign-off** (ST7701S 480×480 / OV9281 / ST25R3916) + confirm the C-134 final pinout before routing the data bus |
| B2 | **Real OV9281 LCD_CAM DVP capture backend** — replace the synthetic frame (the single biggest "proof" gap) |
| B3 | **Illumination**: RGBW status ring **+ UV-fluorescence high/low channels**, constant-current drivers, deterministic pulse timing |
| B4 | **Real NFC frontend** (ST25R3916) driver + tag capacity/clear policy |
| B5 | **Charger/fuel-gauge** (BQ24296) wiring + real battery telemetry into the QC gate |
| B6 | **Display/touch pump** on the real ST7701S panel + UI verification (X-58/X-59 owned by the display track) |
| B7 | **Power gating** (dim/sleep) with real wake sources + battery policy |
| B8 | Activate **16 MB `partitions_production.csv`** + the SD-card bulk-storage tier on-target |
| B9 | **Bench calibration**: chart capture → solve `x_bias/y_bias/scale_factor` + color matrix + per-channel temp; persist per-unit |
| B10 | **Factory QC jig + tool** implementing the 13-step procedure (mirrors C-119/C-121) for production — *software workflow `phx_factory_qc` done in C-138; the physical jig + real per-step probes + host driver/report remain hardware-gated* |
| B11 | **Heated cartridge channel hardware**: heater foil/PTC, MOSFET/PWM driver, chamber NTC + safety NTC near battery/electronics, thermal isolation from camera/display/battery, bench thermal profile. Firmware policy landed in C-144; real backend and enclosure validation remain hardware-gated |

## C. Validation & regulatory

| # | Item |
|---|---|
| C1 | **Analytical performance** per assay: LoD/LoQ (blank+3.3·SD / +10·SD), precision (intra/inter CV), linearity, interference, high-dose hook (`ANALYTICAL_PERFORMANCE_PLAN.md`) |
| C2 | **Clinical performance** + **stability** studies |
| C3 | **ISO 13485 QMS** + **IVDR Class A self-certification dossier** — model the DX365 *"instrument under Rule 5(b)"* qualification (reader = instrument, not software, not for lay use) |
| C4 | **PMS** live; **UDI/EUDAMED** registration (own GTIN scheme) |
| C5 | **Fix what the original got wrong**: real versioned release notes, signed clean (non-`-dirty`) builds, **Secure Boot + flash encryption**, documented change control |

---

## D. Explicitly NOT to do (scope guards)

- **`combineImages` is host/UI-only** (fluorescence-invert + α-overlay for ROI
  selection). **Do not build it into firmware.**
- **No on-device diagnostic AI / inference** in the measurement path — keep the
  5PL fit deterministic (Levenberg-Marquardt) and peak detection classical DSP
  (threshold/centroid/integral). This is the line that keeps Polaris One **IVDR
  Class A**.
- **Do not adopt** the Phoenix "Quantum Signal Processing" patent claims or its
  fabricated validation data.
- **No cloud diagnosis.** Cloud stays telemetry/calibration transport only.

## E. One-line status

The **software is broad and integrated and stays Class-A by design**; the
decisive remaining work is **Bucket B (put the parts on a PCB and feed real
optical + cartridge data)** and **Bucket C (validate + certify)**. Bucket A is
the set of clean, deterministic improvements we can keep landing now without
hardware — ordered above.
