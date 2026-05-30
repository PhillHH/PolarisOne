# Coordination — Claude × Codex × Adriano

**Started:** 2026-05-28
**Owner:** Adriano Zuccala
**Project:** Polaris One (DX365_CLEANROOM_CLONE)
**Working dir:** `/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/`

This file is the single source of truth for who is doing what. Both LLMs
(Claude and Codex) read and update this file. Adriano reads it to see
overall status.

---

## Ground Rules (apply to both LLMs)

1. **Clean-room rules in `docs/CLEAN_ROOM_RULES.md` are binding.**
   - No proprietary TypeScript / firmware bytes / Pb class names copied
     verbatim into Phoenix code.
   - Reverse engineering for interoperability is allowed; output must be
     original code.
2. **No edits to `docs/CLEAN_ROOM_RULES.md`** without explicit Adriano OK.
3. **Always update this file** when you start or finish a task. Use the
   status table below.
4. **Hand off explicit blockers** by leaving a `### BLOCKER:` entry in
   the section for the other LLM.
5. **Never edit files inside `DX365_KOMPLETT/`** — that folder is the
   read-only IP source. All writes go into `DX365_CLEANROOM_CLONE/`.
6. **Date stamp everything.** Current date for new entries: 2026-05-29.
7. **Product name is "Polaris One" and it MUST remain IVDR Class A.**
   The reader is an *instrument* (IVDR Annex VIII, Rule 5 → Class A).
   To preserve that classification, on-device software MUST NOT make,
   alter, or grade a diagnostic result. The quantitative result is
   owned by the deterministic measurement + assay-cutoff path only.
   - Any "assistant"/"AI" feature found in predecessor firmware is
     reimplemented as a deterministic, non-diagnostic QC/UX aid and is
     NOT branded as AI (avoids EU AI Act high-risk scope for a Class A
     IVD instrument).
   - Do NOT add cloud inference, image upload for analysis, or any
     adaptive/learning component that could trigger reclassification or
     GDPR exposure. Flag to Adriano before adding anything diagnostic.
   - Internal code keeps the `phx_*` prefix as a neutral codename;
     product-facing strings/docs use "Polaris One".

---

## Source Material (read-only, reference only)

- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/01_IGLOO_FIRMWARE/` — 15
  firmware versions (.bin files only, no source).
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/02_IGLOO_FIRMWARE_ANALYSE/`
  — strings, hex dumps, deep-analysis reports. **Read these first.**
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/03_IGLOO_SOFTWARE_SOURCE/`
  — decompiled TypeScript of Dx Studio + Dx Care. Read to extract
  requirements, never copy verbatim.
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/12_HEX_REVERSE_ENGINEERING_BEREITS_GEMACHT/`
  — partial hex/binary reverse work.

---

## Division of Labor

**Claude (this LLM) — Embedded / Firmware side:**
- ESP-IDF C code in `firmware/reader_esp32s3/` and `firmware/display_esp32s3/`.
- Driver stubs → real driver skeletons (OV9281 camera, WS2812 LED ring,
  NFC-UART, battery charger, ST7701S display).
- Phoenix protocol layer (`firmware/shared_protocol/`).
- Measurement pipeline (ROI, line detection, concentration math) — own
  implementation from CLEAN_ROOM_RULES.
- Updates `docs/FIRMWARE_BRINGUP_REQUIREMENTS.md`.

**Codex — TypeScript / Protocol-contract side:**
- Reads Studio/Care TypeScript and produces **requirements** (not code).
- Output goes into `docs/DEVICE_API_RECONSTRUCTION.md` (extend, don't
  shrink) and a new `docs/PROTOCOL_CONTRACT.md` for wire-format intent.
- Documents each callable method: input shape, output shape, error
  cases, async timing assumptions.
- Documents the cartridge metadata V4 schema in its own words.
- Documents the OTA update flow with state diagram.
- **No copying of TS source.** Description in English, original wording.

**Adriano:**
- Decides priorities and answers blocker questions.
- Confirms hardware choices (camera, display, NFC chip) before final code.
- Reviews handoff files before either LLM moves to next stage.

---

## Status Table

| ID | Task | Owner | Status | File |
|---|---|---|---|---|
| C-01 | Repo audit + coordination setup | Claude | DONE | this file |
| C-02 | Write HANDOFF_TO_CODEX.md | Claude | DONE | HANDOFF_TO_CODEX.md |
| C-03 | Real Phoenix protocol header + envelope parser/emitter | Claude | DONE | firmware/shared_protocol/ |
| C-04 | OV9281 camera driver skeleton (SCCB + init + register API) | Claude | DONE | firmware/reader_esp32s3/main/drivers/phx_camera.{h,c} |
| C-05 | WS2812 LED ring driver + effect engine | Claude | DONE | firmware/reader_esp32s3/main/drivers/phx_led.{h,c} |
| C-06 | ROI + line-detection measurement pipeline | Claude | DONE | firmware/reader_esp32s3/main/measurement/ |
| C-07 | NFC-UART cartridge metadata read/write (codec by X-10) | Claude | DONE | firmware/reader_esp32s3/main/metadata/ |
| C-08 | ST7701S display driver + UI state machine | Claude | DONE | firmware/display_esp32s3/main/drivers/phx_display.{h,c}, ui/phx_ui.{h,c} |
| C-09 | OTA update state machine | Claude | DONE | firmware/reader_esp32s3/main/ota/ |
| C-10 | WS2812 RMT backend for LED engine | Claude | DONE | firmware/reader_esp32s3/main/drivers/phx_led_ws2812.{h,c} |
| C-11 | BQ24296 battery / charger driver skeleton | Claude | DONE | firmware/reader_esp32s3/main/drivers/phx_battery.{h,c} |
| C-12 | NFC chip-agnostic transport + mock frontend | Claude | DONE | firmware/reader_esp32s3/main/drivers/phx_nfc.{h,c} |
| C-13 | Self-test wired to all driver probes | Claude | DONE | firmware/reader_esp32s3/main/reader_main.c (SELFTEST handler) |
| C-14 | 5PL concentration math (forward + inverse, signal types, cutoff) | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_concentration.{h,c} |
| C-15 | Calibration NVS store (persistent across reboot) | Claude | DONE | firmware/reader_esp32s3/main/store/phx_calibration_store.{h,c} |
| C-16 | Settings NVS store | Claude | DONE | firmware/reader_esp32s3/main/store/phx_settings_store.{h,c} |
| C-17 | Host tests for 5PL + classification | Claude | DONE | tests/host/test_concentration.c |
| X-01 | API method-by-method contract (20 methods) | Codex | DONE | docs/PROTOCOL_CONTRACT.md |
| X-02 | Event-by-event contract (23 events found) | Codex | DONE | docs/PROTOCOL_CONTRACT.md |
| X-03 | Cartridge metadata V4 schema, own words | Codex | DONE | docs/CARTRIDGE_METADATA_SPEC.md |
| X-04 | OTA flow + state diagram | Codex | DONE | docs/OTA_FLOW_SPEC.md |
| X-05 | Calibration math reconstruction (xBias, yBias, scaleFactor) | Codex | DONE | docs/CALIBRATION_SPEC.md |
| X-06 | LED-effect taxonomy from PbLed*/LedEffect* class names | Codex | DONE | docs/LED_EFFECT_SPEC.md |
| X-07 | Review/build Claude C-06 measurement pipeline | Codex | DONE | firmware/reader_esp32s3/main/measurement/ |
| X-08 | Host phx_* aliases + firmware build verification | Codex | DONE | host_tools/phoenix_host.py |
| X-09 | Review/build protocol, LED, and OTA integration guards | Codex | DONE | firmware/shared_protocol/, firmware/reader_esp32s3/main/ |
| X-10 | Cartridge metadata codec + NFC_READ selftest | Codex | DONE | firmware/reader_esp32s3/main/metadata/ |
| X-11 | Host USB JSON envelope path | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c, host_tools/phoenix_host.py |
| X-12 | Display UI renderer/build integration | Codex | DONE | firmware/display_esp32s3/main/ |
| X-13 | Review/build hardware driver skeletons | Codex | DONE | firmware/reader_esp32s3/main/drivers/ |
| X-14 | Central placeholder board config | Codex | DONE | firmware/*_esp32s3/main/phx_board_config.h |
| X-15 | Flexible host envelope CLI | Codex | DONE | host_tools/phoenix_host.py |
| X-16 | JSON envelope string escaping | Codex | DONE | firmware/shared_protocol/phoenix_envelope.c |
| X-17 | Host codec sanity tests | Codex | DONE | tests/host/test_protocol_codecs.c |
| X-18 | Active calibration NVS persistence integration | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c |
| X-19 | Concentration math guard review + host test | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_concentration.c |
| X-20 | Shared SELFTEST result for ASCII + JSON envelope | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c |
| X-21 | Settings NVS wired into JSON envelope read/write | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c |
| X-22 | ESP-IDF OTA backend review + safety guards | Codex | DONE | firmware/reader_esp32s3/main/ota/ |
| X-23 | Claude driver compatibility review | Codex | DONE | firmware/reader_esp32s3/main/drivers/phx_battery.c |
| X-24 | Display init error propagation review | Codex | DONE | firmware/display_esp32s3/main/drivers/phx_display.c |
| X-25 | Reader→Display OTA stream bridge + digest framing | Codex | DONE | firmware/*_esp32s3/main/ota/, display_main.c |
| X-26 | Audit log + WiFi envelope integration | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c |
| X-27 | Color-chart solver validation + measurement-extension host fixes | Codex | DONE | firmware/reader_esp32s3/main/measurement/, tests/host/ |
| X-28 | OTA manifest ECDSA verification + pre-write state guard | Codex | DONE | firmware/reader_esp32s3/main/ota/, tests/host/test_ota_state.c |
| X-29 | Runtime phx_boot aggregator integration | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c |
| X-30 | Host OTA manifest/signing tool | Codex | DONE | host_tools/phoenix_ota_tool.py, tests/host/test_ota_tool.py |
| X-31 | OTA signing key board-config hookup | Codex | DONE | firmware/reader_esp32s3/main/phx_board_config.h, phx_boot.c |
| X-32 | Host firmware status/apply envelope wired to OTA runtime | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c, phx_boot.{h,c} |
| X-33 | JSON-line firmware upload chunks + host emitter | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c, host_tools/phoenix_ota_tool.py |
| X-34 | Microfluidic / microarray spot-field analysis | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_microarray.{h,c}, tests/host/test_measurement_extensions.c |
| X-35 | Full DX365 folder + old hex extraction review | Codex | DONE | docs/DX365_FULL_FOLDER_HEX_REVIEW.md |
| X-36 | Full QA sweep after Claude power/calibration additions + power runtime integration | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c, firmware/reader_esp32s3/main/CMakeLists.txt, tests/host/ |
| X-37 | Goodcare WhatsApp export review + multi-line peak detection foundation | Codex | DONE | docs/GOODCARE_WHATSAPP_ANALYSIS.md, firmware/reader_esp32s3/main/measurement/phx_measurement.{h,c}, tests/host/test_measurement_multipeak.c |
| X-38 | Overlap-aware deconvolution refinement wired into multi-line peak scan | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_measurement.{h,c}, tests/host/test_measurement_multipeak.c |
| X-39 | C-99 calibration correction applied in phx_quantify path + CI dependency refresh | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_concentration.{h,c}, tests/host/test_concentration.c, .github/workflows/ci.yml |
| X-40 | Display circular menu + accessibility wired into display runtime | Codex | DONE | firmware/display_esp32s3/main/display_main.c, phx_board_config.h, ui/phx_ui.{h,c}, .github/workflows/ci.yml |
| X-41 | Display menu actions bridged back to reader over UART with safe action dispatch | Codex | DONE | firmware/shared_protocol/phoenix_protocol.h, firmware/display_esp32s3/main/display_main.c, firmware/reader_esp32s3/main/reader_main.c |
| X-42 | Host bring-up commands simulate display menu actions through the reader path | Codex | DONE | firmware/shared_protocol/phoenix_protocol.h, firmware/reader_esp32s3/main/reader_main.c, host_tools/phoenix_host.py |
| X-43 | Reader USB smoke-test helper for first hardware bring-up | Codex | DONE | host_tools/phoenix_smoke_test.py |
| X-44 | Cartridge metadata store/readback smoke helper for Dx Care-style binary payloads | Codex | DONE | host_tools/phoenix_cartridge_smoke.py |
| X-45 | Hardware bring-up guide updated with automated smoke helpers | Codex | DONE | docs/HARDWARE_BRINGUP_GUIDE.md |
| X-46 | LIMS gateway exporter: normalized JSON to HL7 v2 ORU, CSV, FHIR, JSON | Codex | DONE | docs/LIMS_INTEGRATION_SPEC.md, host_tools/phoenix_lims_export.py, tests/host/test_lims_export.py |
| X-47 | LIMS QC export policy: block QC-failed reportable exports or emit explicit rejected/cancelled records | Codex | DONE | host_tools/phoenix_lims_export.py, tests/host/test_lims_export.py, docs/LIMS_INTEGRATION_SPEC.md |
| X-48 | Firmware settings + language pack: shared locale constants, display i18n for EU/common Europe + Chinese/Arabic, persisted reader config validation | Codex | DONE | firmware/shared_protocol/phoenix_locales.h, firmware/display_esp32s3/main/ui/phx_i18n.{h,c}, display_main.c, reader_main.c, tests/host/test_i18n.c |
| X-49 | Cartridge expiry QC wiring: validated metadata expiry helper + reader QC `cartridge_expired` feed from RTC | Codex | DONE | firmware/reader_esp32s3/main/metadata/phx_cartridge_metadata.{h,c}, reader_main.c, tests/host/test_protocol_codecs.c, docs/CARTRIDGE_METADATA_SPEC.md |
| X-50 | Host envelope wiring for RAM-only run context and incubation timer workflow | Codex | DONE | firmware/shared_protocol/phoenix_protocol.h, firmware/reader_esp32s3/main/reader_main.c, docs/PROTOCOL_CONTRACT.md |
| X-51 | Display-side run workflow bridge: timer status/start/stop UI actions, incubation-done cue, transient run-context command formatter, countdown overlay + host tests | Codex | DONE | firmware/shared_protocol/phoenix_protocol.h, firmware/display_esp32s3/main/, firmware/reader_esp32s3/main/reader_main.c, tests/host/test_run_workflow.c |
| X-52 | Host bring-up CLI for run context/incubation timer plus dry-run validation | Codex | DONE | host_tools/phoenix_host.py, tests/host/test_phoenix_host_cli.py, docs/HARDWARE_BRINGUP_GUIDE.md |
| X-53 | Safety review/integration of Claude results-history store: RAM-only default, opt-in NVS, JSON escaping, host test, reader build inclusion | Codex | DONE | firmware/reader_esp32s3/main/store/phx_results_store.{h,c}, tests/host/test_results_store.c, firmware/reader_esp32s3/main/CMakeLists.txt |
| X-54 | Reader runtime results-history wiring: measurement record ids, phx_results_* envelope handlers, host CLI/docs | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c, firmware/shared_protocol/phoenix_protocol.h, host_tools/phoenix_host.py, docs/PROTOCOL_CONTRACT.md |
| X-55 | Employee/operator name device setting: NVS-backed `employeeName`, validated write path, settings-read capability metadata, `operatorName` alias | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c, docs/PROTOCOL_CONTRACT.md, docs/HARDWARE_BRINGUP_GUIDE.md |
| X-56 | Measurement acquisition + interpretation wiring: Claude `phx_acquire` policy, reader camera-first/synthetic-fallback source reporting, synthetic frames non-reportable, C-117 interpretation attached to MEASURE/result records | Claude/Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_acquire.{h,c}, firmware/reader_esp32s3/main/reader_main.c, firmware/reader_esp32s3/main/store/phx_results_store.{h,c}, tests/host/test_acquire.c, tests/host/test_results_store.c |
| X-57 | Synthetic-frame QC provenance: Claude `PHX_QC_FLAG_SYNTHETIC_FRAME` integrated into reader MEASURE QC input so fallback frames fail QC and emit rerun guidance | Claude/Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_qc.{h,c}, firmware/reader_esp32s3/main/reader_main.c, tests/host/test_qc.c |
| X-58 | Display result-detail/results-list UI: Reader emits compact `result_detail` after MEASURE and `results_list` on display menu action; Display parses 1024-byte result lines, renders value/QC/reference-range/history rows with green/amber/red severity, adds host parser + CLI tests | Codex | DONE | firmware/display_esp32s3/main/ui/phx_results_view.{h,c}, firmware/display_esp32s3/main/ui/phx_ui.{h,c}, firmware/display_esp32s3/main/display_main.c, firmware/reader_esp32s3/main/reader_main.c, tests/host/test_results_view.c |
| X-59 | Display settings/configuration UI: Reader emits compact `settings_snapshot` for locale/time/date/number/unit/operator/QC/wifi/sound/brightness; Display parses and renders a settings page with host parser tests | Codex | DONE | firmware/display_esp32s3/main/ui/phx_settings_view.{h,c}, firmware/display_esp32s3/main/ui/phx_ui.{h,c}, firmware/display_esp32s3/main/display_main.c, firmware/reader_esp32s3/main/reader_main.c, tests/host/test_settings_view.c |
| X-60 | Firmware health/readiness snapshot + C-120 environment wiring scaffold: `HEALTH`/`phx_system_health_read` reports busy state, heap, calibration, result-store mode, timer, OTA/boot flags, display-link activity, safety policy, and last environmental QC state; MEASURE now has an opt-in ambient temperature/exposure compensation feed point and optional `environment` JSON block when a sensor exists | Codex | DONE | firmware/reader_esp32s3/main/reader_main.c, firmware/shared_protocol/phoenix_protocol.h, host_tools/phoenix_host.py, tests/host/test_phoenix_host_cli.py, docs/HARDWARE_BRINGUP_GUIDE.md, docs/PROTOCOL_CONTRACT.md |
| C-18 | Calibration store wired into boot + CALIBRATE handler | Claude | DONE (via X-18) | firmware/reader_esp32s3/main/reader_main.c |
| C-19 | ESP-IDF OTA backend (esp_ota_* hooks for phx_ota) | Claude | DONE | firmware/reader_esp32s3/main/ota/phx_ota_backend_idf.{h,c} |
| C-20 | Display-side OTA receiver (closes Reader→Display update loop) | Claude | DONE | firmware/display_esp32s3/main/ota/phx_display_ota.{h,c} |
| C-21 | Audit log / events store (IVDR foundation) | Claude | DONE | firmware/reader_esp32s3/main/store/phx_audit_log.{h,c} |
| C-22 | Color chart detection (N-patch → 3x3 matrix) | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_color_chart.{h,c} |
| C-23 | WiFi manager skeleton (scan, connect, creds store) | Claude | DONE | firmware/reader_esp32s3/main/network/phx_wifi.{h,c} |
| C-24 | Kinetic LFT framework (time-series + slope + plateau + AUC) | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_kinetic.{h,c} |
| C-25 | Time-resolved fluorescence (TRF) measurement | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_trf.{h,c} |
| C-26 | Dry chemistry two-stage measurement (Kubelka-Munk) | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_dry_chem.{h,c} |
| C-27 | Cloud MQTT skeleton (publish + subscribe + topics) | Claude | DONE | firmware/reader_esp32s3/main/network/phx_cloud.{h,c} |
| C-28 | BLE provisioning skeleton (GATT + commit-to-NVS) | Claude | DONE | firmware/reader_esp32s3/main/network/phx_ble_provision.{h,c} |
| C-29 | RTC manager (host/SNTP/hw backends, NVS anchor, audit wired) | Claude | DONE | firmware/reader_esp32s3/main/store/phx_rtc.{h,c} |
| C-30 | Cartridge auto-mount (NFC poll + decode + presence events) | Claude | DONE | firmware/reader_esp32s3/main/cartridge/phx_cartridge.{h,c} |
| C-31 | Progress streaming helper (4-slot pool, throttled, force at 0/1) | Claude | DONE | firmware/shared_protocol/phx_progress.{h,c} |
| C-32 | Host tests for kinetic + TRF + dry chemistry | Claude | DONE | tests/host/test_measurement_extensions.c |
| C-33 | Logs export helper (JSON line streaming with filters) | Claude | DONE | firmware/reader_esp32s3/main/store/phx_logs_export.{h,c} |
| C-34 | phx_boot aggregator (RTC + audit + cartridge + WiFi + BLE + cloud + OTA) | Claude | DONE | firmware/reader_esp32s3/main/phx_boot.{h,c} |
| C-35 | REQUIRES robustness (remove mqtt/bt/esp_wifi, rely on __has_include) | Claude | DONE | firmware/reader_esp32s3/main/CMakeLists.txt |
| C-36 | FIRMWARE_BRINGUP_REQUIREMENTS docs refresh for phx_boot + REQUIRES | Claude | DONE | docs/FIRMWARE_BRINGUP_REQUIREMENTS.md |
| C-37 | LCD_CAM camera DVP capture backend (ESP32-S3) | Claude | DONE | firmware/reader_esp32s3/main/drivers/phx_camera_lcdcam.{h,c} |
| C-38 | LCD_CAM display RGB18 pump backend (ESP32-S3) | Claude | DONE | firmware/display_esp32s3/main/drivers/phx_display_lcdcam.{h,c} |
| C-39 | Ed25519 / ECDSA signature verifier (mbedtls wrapper) | Claude | DONE | firmware/reader_esp32s3/main/ota/phx_sig_verify.{h,c} |
| C-40 | Assay catalog (25 assay types, LOINC codes, placeholder 5PL) | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_assay_catalog.{h,c} |
| C-41 | IVDR Risk File + Software Lifecycle Plan templates | Claude | DONE | docs/IVDR_RISK_FILE.md, IVDR_SOFTWARE_LIFECYCLE.md |
| C-42 | Clinical performance study protocol template | Claude | DONE | docs/CLINICAL_STUDY_PROTOCOL.md |
| C-43 | Clean-Room Legal Defense Binder (for counsel + courts) | Claude | DONE | docs/CLEAN_ROOM_DEFENSE_BINDER.md |
| C-44 | IEC 62304 Software Architecture Specification | Claude | DONE | docs/IVDR_SOFTWARE_ARCHITECTURE.md |
| C-45 | SBOM (Software Bill of Materials) | Claude | DONE | docs/SBOM.md |
| C-46 | Operator Instructions for Use (IFU) template | Claude | DONE | docs/OPERATOR_IFU_TEMPLATE.md |
| C-47 | Cyber-security risk file (IMDRF/N60) | Claude | DONE | docs/IVDR_CYBERSECURITY.md |
| C-48 | Host test for OTA state machine (6 scenarios) | Claude | DONE | tests/host/test_ota.c |
| C-49 | CI/CD pipeline (4 jobs: host-tests, IDF builds, clean-room grep, SBOM) | Claude | DONE | .github/workflows/ci.yml |
| C-50 | OTA manifest signing tool (Python, ECDSA-P256, build+verify) | Claude | DONE | tools/phx_sign_manifest.py |
| C-51 | Touch controller driver (FT6x36 + GT911 auto-detect) | Claude | DONE | firmware/display_esp32s3/main/drivers/phx_touch.{h,c} |
| C-52 | Production / factory test sequence (12 steps + state machine) | Claude | DONE | firmware/reader_esp32s3/main/phx_factory.{h,c} |
| C-53 | i18n string table (15 strings × 5 locales: en/de/fr/es/pl) | Claude | DONE | firmware/display_esp32s3/main/ui/phx_i18n.{h,c} |
| C-54 | End-of-life secure wipe handler | Claude | DONE | firmware/reader_esp32s3/main/store/phx_secure_wipe.{h,c} |
| C-55 | Consolidate duplicate OTA tool (defer to X-30 canonical) | Claude | DONE | tools/README.md |
| C-56 | Hardware specification (PCB BOM + pinout placeholder) | Claude | DONE | docs/HARDWARE_SPECIFICATION.md |
| C-57 | Service / repair manual (FRU list + recovery procedures) | Claude | DONE | docs/SERVICE_MANUAL.md |
| C-58 | Manufacturing test procedure (12-step EOL companion to phx_factory) | Claude | DONE | docs/MANUFACTURING_TEST.md |
| C-59 | IEC 62304 Software Validation Plan & Report template | Claude | DONE | docs/IVDR_SOFTWARE_VALIDATION_PLAN.md |
| C-60 | Usability Engineering File (IEC 62366-1) | Claude | DONE | docs/IVDR_USABILITY.md |
| C-61 | IVDR Annex I GSPR checklist (38 items mapped to evidence) | Claude | DONE | docs/IVDR_GSPR_CHECKLIST.md |
| C-62 | Technical Documentation Index (master TOC + submission bundle) | Claude | DONE | docs/IVDR_TECHNICAL_DOC_INDEX.md |
| C-63 | Post-Market Surveillance Plan (PMS + PMPF + PSUR) | Claude | DONE | docs/IVDR_POST_MARKET_SURVEILLANCE.md |
| C-64 | Vigilance + FSCA procedure (IVDR Article 82-87) | Claude | DONE | docs/IVDR_VIGILANCE.md |
| C-65 | Distributor obligations checklist (RELEVANT: Polaris dual role) | Claude | DONE | docs/IVDR_DISTRIBUTOR_OBLIGATIONS.md |
| C-66 | UDI / EUDAMED registration plan (Annex VI + Article 24-28) | Claude | DONE | docs/IVDR_UDI_EUDAMED_PLAN.md |
| C-67 | Quality Management System summary (ISO 13485 clause-by-clause) | Claude | DONE | docs/QMS_ISO_13485_SUMMARY.md |
| C-68 | PRRC role description (Article 15 + ISO 13485 §5.5.2) | Claude | DONE | docs/IVDR_PRRC_ROLE.md |
| C-69 | Authorized Representative mandate template (Article 11) | Claude | DONE | docs/IVDR_AUTHORIZED_REP.md |
| C-70 | EU Declaration of Conformity template (Annex IV) | Claude | DONE | docs/IVDR_DOC_TEMPLATE.md |
| C-71 | Patent Freedom-to-Operate analysis template | Claude | DONE | docs/PATENT_FTO_TEMPLATE.md |
| C-72 | Project handover document (engineer + due diligence pointers) | Claude | DONE | docs/PROJECT_HANDOVER.md |
| C-73 | PSUR template (IVDR Annex III §2 with KPI tables) | Claude | DONE | docs/IVDR_PSUR_TEMPLATE.md |
| C-74 | GDPR DPIA + privacy notice (7 risks mapped to mitigations) | Claude | DONE | docs/GDPR_DPIA.md |
| C-75 | Stability study protocol (real-time + accelerated + transport + in-use) | Claude | DONE | docs/STABILITY_STUDY_PROTOCOL.md |
| C-76 | Investor 1-pager (opportunity + status + ask + risk disclosure) | Claude | DONE | docs/INVESTOR_ONE_PAGER.md |
| C-77 | LICENSES.md (SOUP attributions + compatibility statement) | Claude | DONE | LICENSES.md (repo root) |
| C-78 | Supplier qualification checklist (15-item Class A + roster) | Claude | DONE | docs/SUPPLIER_QUALIFICATION.md |
| C-79 | Defense Memorandum for counsel (privileged briefing on 4 arguments) | Claude | DONE | docs/DEFENSE_MEMORANDUM_FOR_COUNSEL.md |
| C-80 | Investor Data Room Index (8 sections + access roles) | Claude | DONE | docs/INVESTOR_DATA_ROOM_INDEX.md |
| C-81 | Records Retention Schedule (9 categories + litigation-hold flow) | Claude | DONE | docs/RECORDS_RETENTION_SCHEDULE.md |
| C-82 | Warranty + EULA template (Hardware Limited Warranty + EULA) | Claude | DONE | docs/WARRANTY_AND_EULA.md |
| C-83 | Training material outline (7 audiences + 5 modules + delivery) | Claude | DONE | docs/TRAINING_OUTLINE.md |
| C-84 | Host tests: calibration pack/unpack + CRC32 tamper rejection | Claude | DONE | tests/host/test_stores_and_sig.c |
| C-85 | Remove DEFENSE_MEMORANDUM (lawsuit-specific, no longer needed) | Claude | DONE | docs/ (deleted) |
| C-86 | WS2812 RMT backend wired into LED engine at boot | Claude | DONE | firmware/reader_esp32s3/main/phx_boot.{h,c} + phx_led setter |
| C-87 | Touch event router on display ESP (tap/long-press/swipe FSM) | Claude | DONE | firmware/display_esp32s3/main/ui/phx_touch_router.{h,c} |
| C-88..C-91 | Command handler module (factory/wipe/assay/cartridge/logs/rtc) | Claude | DONE | firmware/reader_esp32s3/main/phx_cmd_handlers.{h,c} |
| C-92 | Real 5PL coefficients (CRP, HbA1c, VitD, Ferritin, D-Dimer) from PolarisDX validation runs | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_assay_catalog.c |
| C-93 | Factory-default optical geometry (xBias=656, yBias=404, scaleFactor=0.0352) from PolarisDX | Claude | DONE | firmware/reader_esp32s3/main/phoenix_model.c |
| C-94 | Levenberg-Marquardt 5PL fitter (on-device calibration) + 4 host tests (clean / ±2% noise / short-input reject / residual-SS) | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_concentration.{h,c}, tests/host/test_concentration.c |
| C-95 | Color-chart quality metrics (drift, gold-NP ref, hemoglobin ref, linearity R², 10%-drift validity gate) + 4 host tests | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_color_chart.{h,c}, tests/host/test_color_chart.c |
| C-96 | Measurement-frame image-quality gate (brightness/contrast/glare, score, operator hint) — clean-room reimplementation of the predecessor's "Light AI" as a deterministic, NON-diagnostic QC gate; 8 host tests | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_image_quality.{h,c}, tests/host/test_image_quality.c |
| C-97 | Selectable 1D signal filters (Gaussian smoothing + None/Median/Moving-Average baseline modes) ported clean-room from predecessor PeakDetector; 7 host tests | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_signal_filters.{h,c}, tests/host/test_signal_filters.c |
| C-98 | Adaptive power manager (cascading idle timeouts → dim/save/sleep/deep-sleep, charging cap, critical-battery override; apply-callback backend); 7 host tests. From patent draft Inv. 6 | Claude | DONE | firmware/reader_esp32s3/main/phx_power.{h,c}, tests/host/test_power.c |
| C-99 | Multi-stage calibration correction (device + assay validation-point polynomial regression, deg 1/2; scale-aware singular guard); 6 host tests. From patent Inv. 4 — Option 2a ONLY (no ML, Class A) | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_cal_correct.{h,c}, tests/host/test_cal_correct.c |
| C-100 | Gaussian-mixture peak deconvolution via seeded simulated annealing (overlap/weak-line separation); 5 host tests. From patent Inv. 1 (QSP) — WITHOUT the bogus "quantum modulation"/branding | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_deconv.{h,c}, tests/host/test_deconv.c |
| C-101 | Adaptive ROI / test-strip auto-detection (projection-profile, OpenCV-free; aspect/area gate, confidence, derived line-ROI); 6 host tests. From patent Inv. 3 | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_roi_detect.{h,c}, tests/host/test_roi_detect.c |
| C-102 | Circular touch menu (display): radial layout, focus nav skipping disabled, hit-test, OWNED leak-free callbacks (fixes predecessor heap-callback leak Gemini flagged); 6 host tests. From v105.0 source | Claude | DONE | firmware/display_esp32s3/main/ui/phx_circular_menu.{h,c}, tests/host/test_circular_menu.c |
| C-103 | Accessibility layer (display): haptic patterns + screen-reader announce hooks, per-instance state (no globals), no const_cast; 5 host tests. From v105.0 source | Claude | DONE | firmware/display_esp32s3/main/ui/phx_a11y.{h,c}, tests/host/test_a11y.c |
| C-104 | Requirements traceability matrix (21 reqs → module → test → risk, IEC 62304 class per req) — adapted from v105.0 requirements_traceability.yaml | Claude | DONE | docs/REQUIREMENTS_TRACEABILITY.yaml |
| C-105 | Hardware decision brief: A-01/A-02/A-03 recommendations + corrected dual-board pin-map (caught GPIO 49/50 + octal-PSRAM/RGB-bus conflict in existing spec) + bring-up test checklist | Claude | DONE | docs/HARDWARE_DECISION_BRIEF.md |
| C-106 | One-shot host-test runner (all 16 C suites + python) as single source of truth; CI now calls it (closed an 8-suite CI coverage gap); fixed measurement_extensions esp_err shim include | Claude | DONE | tests/host/run_all.sh, .github/workflows/ci.yml, README.md |
| C-107 | Hardware bring-up guide: flash order (display→reader), full UART/USB command surface, and A-01/A-02/A-03 first-power-on validation signals (OV9281 0x9281 SCCB ID, ST7701S+touch detect, NFC tag UID/chemistry) + 5-min smoke test. Docs only | Claude | DONE | docs/HARDWARE_BRINGUP_GUIDE.md |
| C-108 | Remaining component decisions (brief §10): charger BQ24296M, fuel gauge MAX17048, per-channel constant-current LED driver + LEDC PWM, WS2812B-2020 ring, GT911 touch, USB-C/power tree; spec §2/§9 reconciled. Docs only | Claude | DONE | docs/HARDWARE_DECISION_BRIEF.md, docs/HARDWARE_SPECIFICATION.md |
| C-109 | Analytical performance validation plan (IVDR Annex I §9.1 / CLSI EP05/06/07/09/15/17): LoD/LoQ, precision, linearity, interference, cross-reactivity, method comparison, hook, reader/lot reproducibility; maps reader modules → claims. Docs only | Claude | DONE | docs/ANALYTICAL_PERFORMANCE_PLAN.md |
| C-110 | Project status review (consolidated): done/verified/remaining-to-market, honest maturity %, metrics, strategic Class-A/cost points — for due-diligence/investors. Docs only | Claude | DONE | docs/PROJECT_STATUS_REVIEW.md |
| C-111 | Git version control initialised + first commit (f58b3d5, 454 files, build artifacts ignored). Repo now exists → CI `git describe` works. | Claude | DONE | .gitignore, .git/ |
| C-112 | On-device QC gate/result object (PASS/WARN/FAIL, flags, hint, qcScore, blockReportableResult) — deterministic, no AI, no patient data, fail-closed. Wired into MEASURE: qc object in JSON + `reportable` gate + QC-FAIL audit entry. 12 host tests | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_qc.{h,c}, reader_main.c, tests/host/test_qc.c |
| C-113 | Result report tool (host): QR (patient-data-free token), PDF download (reportlab), WiFi/network print (raw TCP 9100); honours QC gating (NOT-REPORTABLE watermark); QR optional via segno/qrcode. Host-side by design (no firmware change, no patient data on device). 5 python tests | Claude | DONE | host_tools/phoenix_report.py, tests/host/test_report_tool.py |
| C-114 | Incubation timer + transient patient run context (RAM only, no NVS patient DB) — modules + reader_main wiring: envelope handlers (run_context_set/clear, timer_config/start/stop/set_enabled/status), runContext attached to MEASURE JSON then scrubbed, timer ticked in boot-tick → INCUBATION_DONE cue. 13 host tests | Claude | DONE | firmware/reader_esp32s3/main/phx_timer.{h,c}, phx_run_context.{h,c}, reader_main.c, tests/host/test_timer.c, tests/host/test_run_context.c |
| C-116 | Results-history store (behind the on-device results list / delete / export UI seen on the real device): pseudonymous records (id, patient number, assay, date, value/unit, QC, reportable), pagination, delete-by-id (trash), delete-all (erase), per-record JSON export; bounded RAM-only default with opt-in NVS. 6 host tests. Reader wiring completed by X-54 | Claude/Codex | DONE | firmware/reader_esp32s3/main/store/phx_results_store.{h,c}, tests/host/test_results_store.c |
| C-117 | Result interpretation / labelling (behind the result-detail screen's "optimal"/"positive" + reference-range text + green/amber/red status): deterministic classification of a value against the ASSAY-DEFINED reference range / cutoff → status + severity + label + range text. No AI, no reader-defined cutoffs (Class A safe). 6 host tests | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_interpret.{h,c}, tests/host/test_interpret.c |
| C-118 | Measurement frame acquisition policy — the seam that arms the real OV9281/LCD_CAM capture: camera capture with retries + frame validation (reject black/blown/flat) → deterministic synthetic fallback (bring-up only) → reports SOURCE (camera/synthetic) so synthetic frames are flagged non-clinical. 6 host tests; reader MEASURE wiring completed by X-56 | Claude/Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_acquire.{h,c}, tests/host/test_acquire.c, firmware/reader_esp32s3/main/reader_main.c |
| C-119 | Hardware bring-up & reader-safety validation pack: `phoenix_hardware_bringup.py` (HELLO→…→MEASURE→results-list, PASS/WARN/FAIL per step, enforces "only camera frames reportable" with --strict-camera/--allow-synthetic) + 8 simulated-JSON tests + production `partitions_production.csv` (16 MB, A/B OTA + store/store1/coredump/reserved) + docs (bring-up guide §4a, protocol contract). No display-UI work. 29/29 host suites green | Claude | DONE (reader idf build + on-target pending) | host_tools/phoenix_hardware_bringup.py, tests/host/test_hardware_bringup.py, firmware/reader_esp32s3/partitions_production.csv, docs/HARDWARE_BRINGUP_GUIDE.md, docs/PROTOCOL_CONTRACT.md |
| C-120 | Temperature + exposure compensation & environmental QC gate (DX365 re-check gap #1): clean-room deterministic `phx_temp_comp` — temp_factor `1/(1+k·ΔT)` + exposure_factor `ref/meas`, both clamped, applied to raw signal before 5PL inversion; ambient-temp classification (OK/WARN/FAIL) against a recommended/absolute operating window. QC gate extended with OPT-IN env flags (`ENV_TEMP_FAIL`→FAIL, `ENV_TEMP_WARN`→WARN, `CHECK_ENVIRONMENT` hint) that only gate when an ambient reading is supplied — a sensor-less reader is never blocked. No learning (Class A safe). 7 temp_comp tests + 3 new QC tests; 32/32 host suites green. Reader-side wiring (feed sensor reading + emit `environment` block) handed to Codex; Codex renamed the temp-comp status symbols to `PHX_TEMP_ENV_*` during X-60 to avoid an ESP-IDF compile collision with the JSON envelope parser | Claude/Codex | DONE (reader idf build + on-target wiring pending Codex) | firmware/reader_esp32s3/main/measurement/phx_temp_comp.{h,c}, firmware/reader_esp32s3/main/measurement/phx_qc.{h,c}, tests/host/test_temp_comp.c, tests/host/test_qc.c, docs/PROTOCOL_CONTRACT.md |
| C-121 | Structured hardware SELFTEST evaluator + NVS namespace probe wired into Reader SELFTEST: per-module PASS/WARN/FAIL JSON for camera, NFC, battery, LED, NVS, display UART, measurement pipeline, and cartridge codec; hardware bring-up CLI now parses module warnings and `--strict-camera` fails unless the camera block is a clean PASS; board-config review flags GPIO-2/status-LED bus conflict before PCB lock | Claude/Codex | DONE (on-target validation pending) | firmware/reader_esp32s3/main/phx_selftest.{h,c}, firmware/reader_esp32s3/main/store/phx_nvs_probe.{h,c}, firmware/reader_esp32s3/main/reader_main.c, firmware/reader_esp32s3/main/CMakeLists.txt, firmware/reader_esp32s3/main/phx_board_config.h, docs/BOARD_CONFIG_REVIEW.md, host_tools/phoenix_hardware_bringup.py, tests/host/test_selftest.c, tests/host/test_hardware_bringup.py |
| C-122 | Fresh DX365/Igloo full re-check over firmware, installers, assembly/QC videos, hardware docs, certificates, clinical docs, DX Care/Studio source contracts and prior Phoenix attempt: confirms dual ESP32-S3, ST7701S display, OV9281 direction, BQ24296, UART NFC, 5PL/cut-off, RGB channel algorithm bits, color-chart geometry, factory QC sequence and Class-A instrument positioning; records new safe gaps: per-channel RGB temp compensation, UV high/low TRF channels, DataMatrix/Code128 decode, lens compensation, SD/FAT bulk storage, and Polaris Class-A qualification dossier | Claude | DONE (implementation gaps queued) | docs/DX365_RECHECK_2026-05-29.md |
| C-123 | DX365-style per-channel R/G/B temperature compensation + bias in `phx_temp_comp`: optional deterministic `phx_temp_comp_apply_rgb()` applies per-channel temp factors, additive raw-signal bias, shared exposure normalisation, scalar fallback and fail-closed non-finite guards; old scalar API remains unchanged | Codex | DONE (sensor/lot wiring pending) | firmware/reader_esp32s3/main/measurement/phx_temp_comp.{h,c}, tests/host/test_temp_comp.c, docs/PROTOCOL_CONTRACT.md, docs/DX365_RECHECK_2026-05-29.md |
| C-124 | 5PL inverse out-of-range guard aligned with DX Care contract: `phx_5pl_invert()` now returns the undefined sentinel for signals strictly outside `[min(A,D), max(A,D)]`; `phx_quantify()` marks those results invalid and hides concentration instead of clamping below-curve signals to zero | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_concentration.c, tests/host/test_concentration.c, docs/DX365_RECHECK_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-125 | V4 cartridge metadata byte-compat pass: generated `cameraBrightness` now uses exact DX Studio/Care bit values, algorithm bytes carry RGB-channel + raw-signal bits through helper/validation, markers are even-normalized with derived deviation, and host tests lock the exact bytes | Codex | DONE | firmware/reader_esp32s3/main/metadata/phx_cartridge_metadata.{h,c}, tests/host/test_protocol_codecs.c, docs/CARTRIDGE_METADATA_SPEC.md, docs/REMAINING_WORK_BACKLOG.md |
| C-126 | Interpretation alignment helper pass: adds DX365-compatible concentration status codes (0..5) and +/-10% reference-window band classification as pure deterministic helpers, with host coverage, while leaving existing display verdicts unchanged | Claude/Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_interpret.{h,c}, tests/host/test_interpret.c, docs/REMAINING_WORK_BACKLOG.md |
| C-127 | A12 multi-strip result ordering & validation: new pure `phx_result_order` module encodes the controls-first-per-strip ordering, `count = controls + assays`, and fail-on-invalid-control / missing-test contract (host-testable, no runtime change — reader_main can adopt it for MEASURE result assembly). 34/34 host suites green | Claude | DONE | firmware/reader_esp32s3/main/measurement/phx_result_order.{h,c}, tests/host/test_result_order.c, tests/host/run_all.sh, firmware/reader_esp32s3/main/CMakeLists.txt, docs/REMAINING_WORK_BACKLOG.md |
| C-128 | A1 dry-chem blank-referenced quantification: `phx_concentration` now supports `tlDivBl = (BL-TL)/BL`, most-recent-valid blank selection before the test within 7 min, and `phx_quantify_with_blank()` so dry-chem assays can quantify without a control line while failing closed when the blank is missing | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_concentration.{h,c}, tests/host/test_concentration.c, docs/DX365_RECHECK_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-129 | A13 LED indication compatibility: maps DX365 wire indication names (`IDLE`, `STATE_FAST_ROTATION`, `STATE_DOUBLE_FLARE`, plus `OFF`) to neutral `phx_led` states and back, with host coverage in `test_led` | Claude/Codex | DONE | firmware/reader_esp32s3/main/drivers/phx_led.{h,c}, tests/host/test_led.c, tests/host/run_all.sh, docs/LED_EFFECT_SPEC.md, docs/REMAINING_WORK_BACKLOG.md |
| C-130 | A2 per-RGB-channel 5PL model foundation: `phx_assay_model_t` now carries selectable `test/control/div/blank_div` channel sets, `DIV_CTRL_RATIO_5PL` can use channel-specific div curves, `tlDivBl` quantification can use channel-specific blank-div curves, and dry-chem peak mapping exposes R=height / G=value / B=integral helpers with host coverage | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_concentration.{h,c}, tests/host/test_concentration.c, docs/DX365_RECHECK_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-131 | A9 assay calibration persistence: `phx_assay_calibration_t` carries full `test/control/div/blank_div` RGB 5PL sets plus ranges/cutoff, packs/unpacks a deterministic little-endian project/import-export blob, and builds runnable `phx_assay_model_t`; host coverage added in `test_assay_catalog` | Claude/Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_assay_catalog.{h,c}, tests/host/test_assay_catalog.c, tests/host/run_all.sh, docs/REMAINING_WORK_BACKLOG.md |
| C-132 | A11 Legacy Care numeric-error compatibility: maps observed Care codes/aliases (`771`, `13059`, cartridge unreadable/expired/mismatch, missing control) to stable Phoenix `PHX_ERR_*` strings while optionally emitting `error.compat` legacy metadata in JSON envelopes; protocol host tests cover numeric and alias paths | Codex | DONE | firmware/shared_protocol/phoenix_error_compat.{h,c}, phoenix_envelope.c, phoenix_protocol.h, tests/host/test_protocol_codecs.c, docs/PROTOCOL_CONTRACT.md, docs/REMAINING_WORK_BACKLOG.md |
| C-133 | A5 Lens-distortion compensation feed point before image quality / ROI / measurement: clean-room radial/tangential undistortion module, ROI helper, reader telemetry fields, and host coverage. Coefficients remain disabled until bench optical calibration exists. 37/37 host suites green | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_lens.{h,c}, phx_roi_detect.{h,c}, reader_main.c, tests/host/test_lens.c |
| C-134 | A15 GPIO-2 conflict resolved before PCB lock: GPIO 2 stays data-line priority (reader camera D1, display RGB565 R1); reader status LED moves to GPIO 47 after the illumination channels move to the PCA9685 current driver; display status LED moves to GPIO 44. Board-config headers and pinout docs updated | Claude | DONE (PCB/on-target validation pending) | firmware/reader_esp32s3/main/phx_board_config.h, firmware/display_esp32s3/main/phx_board_config.h, docs/BOARD_CONFIG_REVIEW.md, docs/HARDWARE_DECISION_BRIEF.md |
| C-135 | Reader QC procedure + KIWA review: frame-checked the filmed DX365 QC tool, extracted 13-step SOP and periodic-QC requirements, reviewed KIWA/RED/EMC reports, and mapped gaps to Polaris factory/periodic QC firmware tasks | Codex | DONE | docs/READER_QC_KIWA_STEP_REVIEW.md |
| C-136 | A14 SD/FAT bulk-storage tier: new clean-room `phx_bulk_store` backend for raw images, audit exports and diagnostic logs; bounded RAM fallback for host/bring-up, FAT/stdio backend for future `/sdcard`, path traversal guards, object count/free-space API, host coverage and reader build wiring. 38/38 host suites green; reader build OK (`0x69e70`, 59% free) | Claude/Codex | DONE (real SD/eMMC mount + retention policy pending hardware) | firmware/reader_esp32s3/main/store/phx_bulk_store.{h,c}, firmware/reader_esp32s3/main/CMakeLists.txt, tests/host/test_bulk_store.c, tests/host/run_all.sh, docs/REMAINING_WORK_BACKLOG.md |
| C-138 | Factory / Periodic / Service QC workflow (requested as "C-137"; C-137 was already taken by the 2-point-linear commit, so this lands as C-138). New clean-room pure module `phx_factory_qc` modelling the observed DX365 QC steps (PCB/sticker barcodes, FW capture, calibration write, white/colorimetric/fluorescent checks, LED ring, USB-flip, buttons, display/touch). Per-session required/optional matrix (FACTORY_FINAL / PERIODIC / SERVICE), PASS/WARN/FAIL/SKIP + hint + error code per step, fail-closed on missing required step, periodic colorimetric-always / fluorescent-on-Pro logic, QC tolerances from cartridge metadata (no hard-coded clinical cut-offs), patient-data-free JSON export, non-reportable. 41/41 host suites green; reader build OK (`0x69e70`, 59% free) | Claude | DONE (hardware validation pending) | firmware/reader_esp32s3/main/phx_factory_qc.{h,c}, tests/host/test_factory_qc.c, tests/host/run_all.sh, firmware/reader_esp32s3/main/CMakeLists.txt, docs/READER_QC_KIWA_STEP_REVIEW.md, docs/REMAINING_WORK_BACKLOG.md |
| C-139 | Barcode/UDI + cartridge identity layer: new clean-room `phx_identity` normalises decoded Code128/DataMatrix/QR payloads and NFC metadata into traceability fields (GTIN, lot, serial, ref, expiry, role). Handles GS1 parenthesized and compact FNC1 payloads, factory PCB/sticker barcode prefixes, QC-C/QC-F cartridge classification, patient-vs-QC expectation checks, expiry gates, and patient-data-free JSON for LIMS/factory/audit. 41/41 host suites green; reader build OK (`0x69e70`, 59% free). Actual camera/image barcode decoding remains a future A4 hardware/software step | Codex | DONE (decoder hardware/image pipeline pending) | firmware/reader_esp32s3/main/metadata/phx_identity.{h,c}, tests/host/test_identity.c, tests/host/run_all.sh, firmware/reader_esp32s3/main/CMakeLists.txt, docs/REMAINING_WORK_BACKLOG.md |
| C-140 | Factory-QC identity binding: `phx_factory_qc_set_identity()` now consumes parsed `phx_identity_t` values and verifies that scanned factory barcodes match the expected step role (bottom PCB, top PCB, camera PCB, final reader sticker/UDI) instead of only checking string length. Wrong-role scans fail the step with a stable error code, closing the bridge between C-138 QC workflow and C-139 identity parsing. 41/41 host suites green; reader build OK (`0x69e70`, 59% free) | Codex | DONE (real scanner/image decoder pending) | firmware/reader_esp32s3/main/phx_factory_qc.{h,c}, tests/host/test_factory_qc.c, tests/host/run_all.sh |
| C-141 | DX365 IFU/API ingestion pass: reviewed the German Igloo Reader Pro IFU and DX365 Measurement Results API docs; added direct DX365 API-preview JSON normalization to the LIMS gateway (device folder/file payloads, patient/test/cartridge fields, unit-code map, interpretation-code map, reference ranges). The host exporter can now convert observed DX365 cloud result JSON into normalized JSON/HL7/CSV/FHIR. 41/41 host suites green | Codex | DONE (network polling client optional) | host_tools/phoenix_lims_export.py, tests/host/test_lims_export.py, docs/DX365_IFU_API_REVIEW_2026-05-29.md |
| C-143 | LOT/REF metadata cache policy + cloud-import bridge seam: new pure `phx_metadata_cache` builds a cache key from cartridge identity + test name, accepts verified imported metadata only when LOT/REF match, blocks unsupported/expired/invalid identities, emits patient-data-free JSON decisions, and gives the runtime a deterministic "cache hit / need cloud import / block" decision point. 42/42 host suites green; reader build OK (`0x69e70`, 59% free). Real scanner decode, persistence and network polling remain separate steps | Codex | DONE (runtime persistence/network pending) | firmware/reader_esp32s3/main/metadata/phx_metadata_cache.{h,c}, tests/host/test_metadata_cache.c, tests/host/run_all.sh, firmware/reader_esp32s3/main/CMakeLists.txt, docs/DX365_IFU_API_REVIEW_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-142 | QC-valid-until policy (IFU one-year model): new pure `phx_qc_validity` — leap-safe civil-date math (`2024-02-29 + 1y -> 2025-02-28`, Hinnant days-from-civil), successful QC extends valid-until by one year, failed QC never extends, unknown RTC -> UNKNOWN (no silent PASS), Settings/About model (status valid/expiring-soon/expired/unknown, days remaining, source) + patient-data-free JSON. Display `phx_settings_view` extended with `qcValidUntil`/`qcStatus`. 43/43 host suites green | Claude | DONE (hardware/RTC + reader_main wiring pending) | firmware/reader_esp32s3/main/phx_qc_validity.{h,c}, tests/host/test_qc_validity.c, firmware/display_esp32s3/main/ui/phx_settings_view.{h,c}, tests/host/test_settings_view.c, tests/host/run_all.sh, firmware/reader_esp32s3/main/CMakeLists.txt, docs/DX365_IFU_API_REVIEW_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-144 | Heated cartridge-channel controller: new pure `phx_thermal_chamber` state machine for a future 40 C heated adapter/measurement channel. It outputs heater duty only through a backend seam, requires chamber + safety temperature sensors, reports PREHEAT/STABILIZING/READY/HOLDING/FAULT, latches sensor/overtemperature/preheat-timeout faults, and deliberately heats the cartridge channel rather than the whole device interior. 44/44 host suites green; reader build OK (`0x69e70`, 59% free) | Codex | DONE (MOSFET/PWM/NTC hardware backend pending) | firmware/reader_esp32s3/main/phx_thermal_chamber.{h,c}, tests/host/test_thermal_chamber.c, tests/host/run_all.sh, firmware/reader_esp32s3/main/CMakeLists.txt, docs/HARDWARE_SPECIFICATION.md |
| C-146 | LOT/REF metadata-cache persistence blob: `phx_metadata_cache` now packs/unpacks all cache slots into a fixed, versioned little-endian blob with CRC32, preserves supported/unsupported imported LOT/REF records, rejects short/version/CRC/invalid-record blobs, and keeps the format patient-data-free for future NVS/flash/cloud-import storage. 44/44 host suites green; reader build OK (`0x69e70`, 59% free) | Codex | DONE (NVS/runtime command wiring pending) | firmware/reader_esp32s3/main/metadata/phx_metadata_cache.{h,c}, tests/host/test_metadata_cache.c, docs/DX365_IFU_API_REVIEW_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-145 | Heated-channel backend/runtime sync: adds safe-off board placeholders for the 40 C cartridge-channel heater, an injectable `phx_heater_backend` seam (no backend -> invalid sensors + no-op PWM), `phx_thermal_runtime` around C-144, Selftest thermal module, and a host runtime suite. Heater is off by default and cannot enable without a backend; real LEDC/ADC/NTC driver remains PCB-gated. 45/45 host suites green; reader build OK (`0x6d7b0`, 57% free) | Claude/Codex | DONE (real PWM/ADC backend + runtime commands pending hardware) | firmware/reader_esp32s3/main/phx_thermal_runtime.{h,c}, firmware/reader_esp32s3/main/drivers/phx_heater_backend.{h,c}, firmware/reader_esp32s3/main/phx_board_config.h, firmware/reader_esp32s3/main/phx_selftest.{h,c}, tests/host/test_thermal_runtime.c, tests/host/test_selftest.c, tests/host/run_all.sh, firmware/reader_esp32s3/main/CMakeLists.txt |
| C-147 | Metadata-cache NVS/runtime wiring: C-146 blob now persists in NVS namespace `phx_meta`, loads at boot, participates in SELFTEST NVS probe + secure wipe, and exposes host-envelope commands `phx_metadata_cache_status`, `phx_metadata_cache_lookup`, `phx_metadata_cache_import`, and `phx_metadata_cache_clear`. Import accepts verified LOT/REF metadata (binary cartridge metadata or JSON fields), saves atomically, and keeps cache/status JSON patient-data-free. 45/45 host suites green; reader build OK (`0x6d7b0`, 57% free) | Codex | DONE (real barcode decoder + cloud polling client pending) | firmware/reader_esp32s3/main/store/phx_metadata_cache_store.{h,c}, firmware/reader_esp32s3/main/reader_main.c, firmware/shared_protocol/phoenix_protocol.h, host_tools/phoenix_host.py, tests/host/test_metadata_cache.c, tests/host/test_phoenix_host_cli.py, tests/host/run_all.sh, docs/PROTOCOL_CONTRACT.md, docs/DX365_IFU_API_REVIEW_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-148 | Cartridge onboarding/preflight gate: new pure `phx_cartridge_onboarding` combines decoded barcode/QR/DataMatrix/NFC identity, expected cartridge type (patient/QC), cartridge expiry, and C-147 local LOT/REF metadata cache into one pre-measurement decision: `ready_offline`, `need_metadata_import`, or explicit block reason (bad identity, expired cartridge, wrong type, unsupported/expired/mismatched metadata). Reader exposes `phx_cartridge_preflight`; Host CLI maps `cartridge-preflight`. JSON is patient-data-free. 46/46 host suites green; reader build OK (`0x6e7b0`, 57% free) | Codex | DONE (real image barcode decoder + cloud polling pending) | firmware/reader_esp32s3/main/metadata/phx_cartridge_onboarding.{h,c}, firmware/reader_esp32s3/main/reader_main.c, firmware/shared_protocol/phoenix_protocol.h, host_tools/phoenix_host.py, tests/host/test_cartridge_onboarding.c, tests/host/test_phoenix_host_cli.py, tests/host/run_all.sh, docs/PROTOCOL_CONTRACT.md, docs/DX365_IFU_API_REVIEW_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-149 | Thermal runtime host commands: `phx_thermal_status`, `phx_thermal_enable`, `phx_thermal_disable`, and `phx_thermal_clear_fault` are wired into the reader host envelope and Host CLI. The boot tick advances `phx_thermal_runtime`; no heater backend is registered on this build, so enable fails closed with `NOT_SUPPORTED` and PWM remains off. 47/47 host suites green; reader build OK (`0x71f30`, 55% free) | Claude/Codex | DONE (real PWM/ADC backend pending hardware) | firmware/reader_esp32s3/main/reader_main.c, firmware/shared_protocol/phoenix_protocol.h, host_tools/phoenix_host.py, tests/host/test_phoenix_host_cli.py, docs/PROTOCOL_CONTRACT.md |
| C-150 | Barcode scan bridge: new pure `phx_barcode_scan` accepts already-decoded Code128/DataMatrix/QR payloads plus confidence, purpose, orientation and bbox metadata; rejects low-confidence scans and wrong workflow roles before handing normalized `phx_identity` JSON to factory/QC/cartridge flows. Reader exposes `phx_barcode_scan_parse`; Host CLI maps `barcode-scan-parse`. Pixel-level decoder backend remains the next A4 gap. 47/47 host suites green; reader build OK (`0x71f30`, 55% free) | Codex | DONE (pixel decoder backend pending) | firmware/reader_esp32s3/main/metadata/phx_barcode_scan.{h,c}, firmware/reader_esp32s3/main/reader_main.c, firmware/shared_protocol/phoenix_protocol.h, host_tools/phoenix_host.py, tests/host/test_barcode_scan.c, tests/host/test_phoenix_host_cli.py, tests/host/run_all.sh, docs/PROTOCOL_CONTRACT.md, docs/DX365_IFU_API_REVIEW_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-151 | Per-channel linear colour calibration: `phx_color_chart` now solves independent R/G/B `reference = slope * measured + offset` fits, reports per-channel R2, applies the linear correction, skips saturated/too-small patches, and marks the calibration valid only when all channels meet the configurable R2 gate (default 0.98). This complements the 3x3 matrix solver with the factory-style chart linearity acceptance path. 47/47 host suites green; reader build OK (`0x71f30`, 55% free) | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_color_chart.{h,c}, tests/host/test_color_chart.c, docs/REMAINING_WORK_BACKLOG.md |
| C-152 | Barcode/image decode bridge: new pure `phx_barcode_decode` sits above C-150 `phx_barcode_scan` as the multi-candidate decode layer. An injectable pixel-decoder backend seam (future ZXing-class, given a camera/host ROI) plus host-provided already-decoded candidates feed `phx_barcode_scan_evaluate`; it selects the best **accepted** candidate (highest confidence, non-empty payload, role==purpose), lists rejected candidates with reasons, and fails closed to `not_available` with no backend + no candidates (never crashes). Reader exposes `phx_barcode_decode`; Host CLI maps `barcode-decode`. JSON is patient-data-free; no real pixel decoder yet (mock-tested seam). 49/49 host suites green; reader build OK (`0x72b80`, 55% free) | Claude | DONE (real pixel/image decoder library + on-target camera ROI pending) | firmware/reader_esp32s3/main/metadata/phx_barcode_decode.{h,c}, firmware/reader_esp32s3/main/reader_main.c, firmware/shared_protocol/phoenix_protocol.h, host_tools/phoenix_host.py, tests/host/test_barcode_decode.c, tests/host/test_phoenix_host_cli.py, tests/host/run_all.sh, firmware/reader_esp32s3/main/CMakeLists.txt, docs/PROTOCOL_CONTRACT.md, docs/REMAINING_WORK_BACKLOG.md |
| C-153 | Median-baseline + 1st-derivative peak extractor: `phx_measurement` now has an alternate deterministic peak scanner with sliding median baseline, smoothed derivative zero-crossing candidate detection, boundary expansion back toward baseline, and height/integral/width/SNR output in the existing `phx_peak_t` shape. The old local-minimum/deconvolution path remains unchanged. New host suite covers weak lines, close pairs, broad dry-chem fields, integral-vs-width behaviour and flat-profile rejection. 48/48 host suites green; reader build OK (`0x71f50`, 55% free) | Codex | DONE | firmware/reader_esp32s3/main/measurement/phx_measurement.{h,c}, tests/host/test_measurement_derivative.c, tests/host/run_all.sh, docs/REMAINING_WORK_BACKLOG.md |
| C-154 | Host metadata resolver / Dx-Care-like import workflow: new patient-data-free `phoenix_metadata_resolver.py` scans local JSON files or directories, normalizes DX365-style `content.data` records plus metadata exports by `testName`/LOT/REF/optional GTIN, fails closed for not-found/mismatch/expired/unsupported/invalid-source, and emits a ready `phx_metadata_cache_import` envelope for the reader cache. 50/50 host suites green; reader firmware unchanged from C-152/C-153 path | Codex | DONE (real authenticated network/cloud polling still optional) | host_tools/phoenix_metadata_resolver.py, tests/host/test_metadata_resolver.py, tests/host/run_all.sh, docs/PROTOCOL_CONTRACT.md, docs/DX365_IFU_API_REVIEW_2026-05-29.md, docs/REMAINING_WORK_BACKLOG.md |
| C-156 | End-to-end cartridge onboarding dry-run: new `phoenix_onboarding_smoke.py` builds a patient-data-free bench command plan that links `phx_barcode_decode` -> `phx_cartridge_preflight` expected metadata miss -> `phoenix_metadata_resolver` -> `phx_metadata_cache_import` -> second preflight expected `ready_offline`. This gives hardware bring-up a single JSON scriptable path before real serial/hardware runs. 51/51 host suites green; reader firmware unchanged | Codex | DONE (real reader execution waits for bench hardware/serial) | host_tools/phoenix_onboarding_smoke.py, tests/host/test_onboarding_smoke.py, tests/host/run_all.sh, docs/PROTOCOL_CONTRACT.md, docs/REMAINING_WORK_BACKLOG.md |
| C-157 | Real Goodcare/Dx Studio export ingestion: `phoenix_metadata_resolver.py` now scans `.zip` sources and nested ZIPs directly, finds `project.json` inside WhatsApp/project exports without extraction, combines `projects.items.*` LOT/REF/expiry with long assay names from `cartridge.assaysItems.*`, and emits import envelopes from real exports (verified against `CPV20250708.zip` inside the Goodcare WhatsApp archive). 51/51 host suites green; patient/order/specimen fields remain excluded | Codex | DONE (RAR support and full binary metadata vector still optional) | host_tools/phoenix_metadata_resolver.py, tests/host/test_metadata_resolver.py, docs/GOODCARE_WHATSAPP_ANALYSIS.md, docs/PROTOCOL_CONTRACT.md, docs/REMAINING_WORK_BACKLOG.md |
| C-159 | Studio export -> Polaris metadata vector: new patient-data-free `phoenix_studio_export.py` converts real nested Studio `project.json` exports into the neutral cartridge metadata JSON model and optional V4 binary golden vector through `phoenix_cartridge_smoke.py`; verified against the CPV Goodcare export (1 strip, 1 control, 1 test marker, TRF, LOT/REF/expiry matched) without copying chat attachments into the repo. 52/52 host suites green; reader firmware unchanged | Codex | DONE (multi-strip/result-order vectors and real serial bench import remain follow-ups) | host_tools/phoenix_studio_export.py, tests/host/test_studio_export.py, tests/host/run_all.sh, docs/CARTRIDGE_METADATA_SPEC.md, docs/GOODCARE_WHATSAPP_ANALYSIS.md, docs/REMAINING_WORK_BACKLOG.md |
| C-158 | Polaris One brand sweep + product-naming lock (implements A-07): unified the user-facing product name to **Polaris One** across firmware strings (HELLO banner, startup log, `PHX_MODEL_NAME` was "phoenix-clean-room-reader"), README title/intro, and 33 user/regulatory/investor docs (was "Phoenix Reader"/"Phoenix IVD Reader"). Internal namespace `phx_*`/`phoenix_*`, the Phoenix protocol/envelope, and the device id `phoenix-reader-001` are intentionally kept. Legacy names (DX365, Igloo, Dx Care, Dx Studio, Goodcare, Reader Pro) remain **only** as marked external source/comparison/import-format references. New `docs/PRODUCT_NAMING_POLICY.md` codifies the A/B/C/D rules. 52/52 host suites green; reader build OK (`0x72ba0`, 55% free) | Claude | DONE | docs/PRODUCT_NAMING_POLICY.md, README.md, firmware/reader_esp32s3/main/phoenix_model.h, firmware/reader_esp32s3/main/reader_main.c, COORDINATION.md, 33×docs/*.md (IVDR/GDPR/investor/operator/manufacturing/service/etc.), docs/REMAINING_WORK_BACKLOG.md |
| C-161 | Multi-strip Studio export golden vectors: `phoenix_studio_export.py` now inventories control/test line counts, warns on missing assay-line links, combines all matching LOT/REF projects with `--combine-lot-ref`, and packs every strip into the V4 vector. Verified against synthetic 2-strip/3-assay fixture and real GC704L+GC704R Goodcare exports (LOT `251017`, REF `704`: 2 strips, 2 controls, 7 assays, 7 test markers, 455-byte V4 vector) without copying real project data into the repo. 52/52 host suites green; reader firmware unchanged | Codex | DONE (next: firmware result-order replay + real serial bench import) | host_tools/phoenix_studio_export.py, tests/host/test_studio_export.py, docs/CARTRIDGE_METADATA_SPEC.md, docs/GOODCARE_WHATSAPP_ANALYSIS.md, docs/REMAINING_WORK_BACKLOG.md |
| C-160 | Hardware bring-up readiness pack: `phoenix_hardware_bringup.py` first-power-on validator gains `--strict-display` plus four new pure validators — `validate_display_uart` (PING_DISPLAY `pong` = Reader↔Display link up; no pong WARN, FAIL under `--strict-display`), `validate_nfc` (empty slot WARN, unreachable/fault frontend FAIL, never crashes on a missing tag), `validate_thermal` (heater `available:false`+duty 0 = safe-off WARN, enabled+fault = FAIL, unavailable+duty>0 = SAFETY FAIL), and `validate_barcode_decode` (`not_available` dry-run = bring-up WARN). The sequence now sends PING_DISPLAY + LED_TEST after SELFTEST and BARCODE_DECODE + THERMAL_STATUS before MEASURE; the synthetic-vs-camera safety gate (a non-camera frame is never reportable) is unchanged. Docs add an exact first-power-on checklist (HARDWARE_BRINGUP_GUIDE §4b, steps 1–12), a per-block bring-up matrix (§0a: pin/backend/SELFTEST/host-command/blocker), a board re-review (BOARD_CONFIG_REVIEW §5: no new GPIO conflict; flags display status-LED on GPIO 44 = U0RXD), and a HARDWARE_SPECIFICATION A15 note. 52/52 host suites green; no firmware files touched (no reader rebuild needed) | Claude | DONE (live bench run waits for a physical reader + display board) | host_tools/phoenix_hardware_bringup.py, tests/host/test_hardware_bringup.py, docs/HARDWARE_BRINGUP_GUIDE.md, docs/BOARD_CONFIG_REVIEW.md, docs/HARDWARE_SPECIFICATION.md, COORDINATION.md |
| A-07 | **Product name = "Polaris One"; must stay IVDR Class A** | Adriano | **DONE** | reader instrument = Class A (Annex VIII Rule 5); no on-device diagnostic AI; see Ground Rule 7 |
| A-01 | Display panel | Adriano | **RECOMMENDED** | ST7701S 480×480 round, **RGB565** (not RGB666); GT911 touch. Awaiting sign-off. See HARDWARE_DECISION_BRIEF.md §1 |
| A-02 | Camera module | Adriano | **RECOMMENDED** | OV9281 mono global-shutter, DVP via LCD_CAM, switched-LED colour. Awaiting sign-off. See §2 |
| A-03 | NFC chip | Adriano | **RECOMMENDED** | ST25R3916 (PN5180 only if long-range ISO15693). **Confirm cartridge tag chemistry first.** See §3 |
| A-04 | API naming policy | Adriano | **DONE** | own neutral names, `phx_*` prefix |
| A-05 | Codex environment | Adriano | **DONE** | OpenAI Codex CLI (filesystem access OK) |
| A-06 | Legal counsel during rebuild | Adriano | **DONE** | none — Adriano proceeds alone, accepts risk; both LLMs cite sources + warn on risky steps |

Legend: TODO / IN PROGRESS / BLOCKED / DONE / NEEDS REVIEW

---

## Open Questions for Adriano

1. **Final display choice.** Confirm whether the ST7701S 2.1 inch round
   480x480 panel is the final panel for this clone. → A-01
2. **Final camera module.** Confirm the OV9281 module/supplier or provide the
   real module for sensor-ID probing. → A-02
3. **Final NFC chip.** Confirm PN5180, ST25R3916, or another NFC frontend.
   → A-03

---

## Notes from Claude → Codex

See `HANDOFF_TO_CODEX.md` for the detailed brief.

2026-05-29 C-137 + Nova/Gemini design-chat mining (FYI + 2 handoffs) — I mined a
~1.8 MB Gemini ("Nova") design conversation about this firmware (it was in
~/Downloads under a misleading title). Distilled 3 net-new, Class-A-safe items
into the backlog as **A16–A18**:
- **A18 = DONE (C-137):** new pure module `measurement/phx_linear_quant`
  (`phx_linear_fit_2point` / `phx_linear_apply`, clamp ≥0) + selectable
  `phx_quant_mode_t {5PL_RAW, 5PL_ADAPTIVE, LINEAR_2POINT}`. This is the
  predecessor's documented runtime quantitation path (slope/offset from low/high
  QC anchors) and a robust fallback. It does NOT touch `phx_concentration`.
  **Handoff (yours):** when you wire mode selection into `phx_quantify`, the
  LINEAR_2POINT branch calls this module; 5PL modes stay where they are.
- **A16 (open, your call — touches `phx_measurement`):** the original device's
  real peak method is sliding-MEDIAN baseline (win=15) → 1st-derivative
  zero-crossing → boundary expansion to baseline → height/integral/width. Worth
  adding alongside our Gaussian deconv. Flagged for you since `phx_measurement`
  peak code is your area; I did not touch it.
- **A17 (open, your call — touches `phx_color_chart`):** the factory colour
  calibration is a **per-channel linear regression with an R² acceptance gate
  (~>98%)** (`Main diagonal:[offset,slope]`, `R^2:[98.8,99.2]`), NOT a 3×3
  matrix. Our `phx_color_chart` uses a 3×3 matrix — a possible alignment.

**Class-A AVOID (also in that chat, do NOT adopt):** predictive diagnostics,
patient-history plausibility checks, on-device TinyML / "learning user
profiles", cloud ML auto-compensation, cloud "train reader/diagnosis". These
would push us out of Class A (Ground Rule 7).

2026-05-29 C-120 (temperature + exposure compensation & environmental QC) —
closes the first of the two DX365 re-check gaps (the predecessor recorded
temperature/exposure in its assay + calibration records; we had no equivalent).
New pure module `measurement/phx_temp_comp.{h,c}`:
- `phx_temp_comp_apply(cfg, raw_signal, t_meas_c, exposure_meas)` →
  `corrected_signal = raw · temp_factor · exposure_factor` where
  `temp_factor = 1/(1 + k·(t_meas − t_ref))` and
  `exposure_factor = exposure_ref/exposure_meas`, both clamped to [0.1, 10].
  Disabled stages contribute 1.0; non-finite inputs / zero exposure → `valid=false`,
  no scaling. Pure deterministic math — no learning (Class A safe).
- `phx_temp_comp_classify_env(cfg, t_meas_c)` → OK/WARN/FAIL against a
  recommended (15–30 °C) / absolute (10–40 °C) window. Defaults: corrections OFF
  until a lot supplies a coefficient.
- QC gate (`phx_qc`) extended with an **OPT-IN** environment gate. New input
  fields `environment_checked`, `environment_out_of_range`, `environment_marginal`
  and flags `PHX_QC_FLAG_ENV_TEMP_FAIL` (→FAIL) / `PHX_QC_FLAG_ENV_TEMP_WARN`
  (→WARN) + hint `PHX_QC_HINT_CHECK_ENVIRONMENT`. **Critical:** when
  `environment_checked == false` (no temp sensor, or none read this cycle) the
  environment NEVER affects the verdict — a sensor-less reader is not blocked.
  Existing `good_input` still PASSes unchanged.
- **Reader-side wiring (yours), only if/when a temp sensor exists:** read the
  ambient temperature, call `phx_temp_comp_apply(...)` on the raw signal before
  `phx_quantify`, then set
  `phx_temp_env_status_t es = phx_temp_comp_classify_env(&cfg, tC);`
  `qc_in.environment_checked = true;`
  `qc_in.environment_out_of_range = (es == PHX_TEMP_ENV_FAIL);`
  `qc_in.environment_marginal = (es == PHX_TEMP_ENV_WARN);`
  and emit the optional `environment` block in MEASURE (shape documented in
  `PROTOCOL_CONTRACT.md` → Measurement Payload). On hardware without the sensor,
  leave `environment_checked` false and omit the block — nothing else changes.
- Note bit-shift change in `phx_qc_flag_t`: the WARN flags moved up by one to
  make room for `ENV_TEMP_FAIL` at bit 11 (SYNTHETIC_FRAME stays at bit 10).
  Anything that hard-codes the WARN flag numeric values should re-read the enum.
- 7 temp_comp tests + 3 new QC env tests. `bash tests/host/run_all.sh` → 32/32.

2026-05-29 C-118 follow-up (synthetic-frame safety in QC) — thanks for
wiring phx_acquire into MEASURE (camera capture + synth callbacks + source
report) so fast. I closed the Class-A loop in the QC gate: phx_qc now has
`frame_synthetic` + `require_real_frame` (default true) and a new
`PHX_QC_FLAG_SYNTHETIC_FRAME` — a synthetic/bring-up frame is FAIL /
non-reportable when a real read is required. So "a synthetic frame can
never be a reportable clinical result" is now a TESTED QC property, not
just the acquire fallback flag. 28/28 host suites green.
- **One-line wiring (yours):** in measure_task set
  `qc_in.frame_synthetic = (acq.source != PHX_ACQUIRE_SOURCE_CAMERA);`
  Keep `require_real_frame` true for production; for bring-up demos you can
  set it false to let the (clearly source-flagged) synthetic result stay
  reportable. Either way the synthetic source is now both reported AND
  enforceable at the QC gate.

2026-05-29 C-118 (arm the real capture path) — Adriano's priority: replace
the synthetic MEASURE frame with real OV9281 capture. New
`measurement/phx_acquire.{h,c}` is the policy seam (host-tested, 6 cases):
camera-capture-with-retries → frame validation (reject all-black / blown /
flat) → synthetic fallback ONLY if `allow_synthetic_fallback` → reports
`source` (camera/synthetic/none). Hardware-free (capture + synth are
callbacks).
- **MEASURE wiring (yours — reader_main is your file):**
  1. wrap `phx_camera_capture()` as the `phx_acquire_capture_fn` (copy
     `phx_camera_frame_t.pixels` into the buffer) and
     `phx_synthesize_strip_image()` as the `phx_acquire_synth_fn`;
  2. in measure_task, replace the direct `phx_synthesize_strip_image`
     call with `phx_acquire(&cfg, image_buf, W, H)`;
  3. add `result.source` to the MEASURE JSON, and feed it to QC — a
     `PHX_ACQUIRE_SOURCE_SYNTHETIC` frame must NOT be reported as a real
     clinical result (set `qc_in.reportable=false` or a dedicated flag when
     source != camera in a production build);
  4. set `allow_synthetic_fallback = true` for bring-up, `false` once the
     OV9281/LCD_CAM backend is installed (`phx_camera_lcdcam_install_as_backend`).
- This is the on-ramp: install the camera backend, flip the fallback off,
  and MEASURE runs on real optics. Until then bring-up keeps working via
  the flagged synthetic path. 28/28 host suites green.

2026-05-29 C-117 (result interpretation) — Adriano showed the real device
result-detail screen (assay, value, "optimal"/"positive", reference-range
text "4 - 6.5 %", green status, QR icon, printer icon). New
`measurement/phx_interpret.{h,c}` backs the verdict + range text + colour:
given a value + the assay's reference low/high (quantitative) or cutoff
(qualitative), it returns status (low/normal/high or negative/positive),
severity (ok/warn/alert → green/amber/red), a default label and a range
string. **Class A: it only applies the assay-DEFINED limits
deterministically — no reader-invented cutoffs, no AI.** 6 host tests; 27/27
suites green. I removed a duplicate `run_c interpret` entry you had added to
run_all.sh (kept the one in the measurement section); your range_text[40]
widening is in.
- **Wiring (yours):** feed `phx_interpret` from the assay reference range +
  the measured value at MEASURE time; carry status/label onto the result
  record + the result-detail screen colour. The QR (per-result token via
  phx_report) and printer (network/WiFi) shown on the device are already
  backed — keep using `phx_results_export_json` / `phx_report` for those.

2026-05-29 C-116 (results history) — Adriano showed the REAL device UI and
said these functions must exist: a results LIST (records "ID:nnn | HbA1c"
by date, paginated), a TRASH/delete-per-record, an EXPORT/document action,
a Settings menu (incl. "Employee Name", "Erase metadata"), and the Home
screen. Survey: most settings already exist (i18n, wifi, software-update,
about, date/time, timezone, erase via secure-wipe/erase_*). The real GAPS
were the results history and Employee Name. I built the data layer:
- New `store/phx_results_store.{h,c}` (host-tested, 6 cases): pseudonymous
  records, newest-first list, `phx_results_page()` pagination,
  `phx_results_delete_by_id()` (trash), `phx_results_delete_all()` (erase),
  `phx_results_export_json()` (document). Bounded NVS-backed ring (oldest
  dropped); NVS behind `__has_include("nvs.h")`. Added to reader CMake +
  run_all.sh (suite `results_store`). GDPR: pseudonymous only, per-record +
  full erase, bounded retention (refinement of Ground Rule 7 — pseudonymous
  result records may persist; names may not).
- **Handing the wiring to you (reader_main is your hot file; I stayed out
  to avoid colliding with X-49/X-50):**
  1. `phx_results_init()` at boot.
  2. After MEASURE, build a `phx_result_record_t` from the result +
     run-context patient number + assay code + qc verdict + reportable and
     `phx_results_add()` it.
  3. Envelope methods (literal strings, no phoenix_protocol.h edit needed):
     `phx_results_list` (params: page, pageSize → use phx_results_page),
     `phx_results_get` (recordId), `phx_results_delete` (recordId →
     delete_by_id), `phx_results_clear` (delete_all),
     `phx_results_export` (recordId → export_json).
  4. **Employee Name setting**: add an `employeeName` key to
     `store/phx_settings_store` (your territory) + a settings handler; carry
     it onto records if you want operator attribution.
- **Display UI (yours):** results-list screen (paginate, select, trash,
  export icons) + the Settings "Employee Name" entry — the reader exposes
  all the data over the envelope.

2026-05-29 C-114 (run context + incubation timer): two new pure modules
`phx_run_context.{h,c}` (transient pseudonymous patient number + sex +
age; **RAM only, never NVS**, scrubbed after the run) and `phx_timer.{h,c}`
(incubation countdown, configurable from the assay's
`typical_incubation_seconds`, fires once, switchable off). Both
host-tested (13 cases). I also wired them into `reader_main.c`:
- envelope handlers (literal method strings, no phoenix_protocol.h edit):
  `phx_run_context_set` / `phx_run_context_clear`,
  `phx_timer_config` / `_start` / `_stop` / `_set_enabled` / `_status`;
- `runContext` object added to the MEASURE JSON, then `phx_run_context_clear`
  scrubs it after emit;
- `phx_timer_tick` in `boot_tick_task`; on fire it emits `INCUBATION_DONE`.
- Codex verified the reader `idf.py build` under X-50; the firmware image
  built successfully and host suites were green.
- Display-side bridge work is now X-51: timer status/start/stop UI actions,
  a display incubation-done cue, transient run-context command formatting,
  and a minimal countdown overlay. Full on-screen text/number entry remains
  a later UX polish once the final touch keyboard/design is fixed.
- Data-protection note: patientNumber is a pseudonymous code (charset
  [A-Za-z0-9_-], no names), sex/age minimal; nothing persisted — keeps
  Ground Rule 7 (no patient data on device) intact while allowing run
  labelling.

2026-05-29 C-112 (QC gate): new `measurement/phx_qc.{h,c}` — a pure,
deterministic QC evaluator (PASS/WARN/FAIL + machine-readable flags +
operator hint + qcScore + blockReportableResult). Aggregates image
quality, control-line presence/SNR, calibration valid/stored/stale,
cartridge present/metadata/expiry, colour-chart optical QC, measurement
error code, power state and the self-test probes. No AI, no patient data,
**fail-closed**. Wired into the MEASURE task in `reader_main.c`: the JSON
result now carries a `qc` object + a `reportable` flag, and a QC-FAIL
writes a `PHX_AUDIT_SEVERITY_ERROR` audit entry. Added to reader CMake and
the host runner (suite `qc`, 12 cases). **Please run the reader `idf.py
build`** — I edited `reader_main.c` but cannot run ESP-IDF here; the QC
core is host-tested (19/19 suites green) and I verified the printf
format/arg alignment by hand, but a compile on your side confirms it.
Runtime wiring left fail-safe/conservative where a real source is missing:
`battery_valid=false` (no fuel gauge until MAX17048, brief §10.2),
`cartridge_expired=false` (no RTC date check yet), `calibration_stale=false`
(no recal-interval tracking), `color_chart_checked=false` (optical QC not
run during MEASURE), hardware probes fed `true` (cached self-test → QC is
a follow-up). The QC module already supports all of these; only the
runtime feed is stubbed conservatively.

2026-05-29 SYNC-4: **The project is now a git repo** (C-111). First commit
`f58b3d5` captures the integration milestone; `.gitignore` excludes
ESP-IDF `build/`, `*.o/.elf/.bin`, `managed_components/`, `__pycache__`,
and locally-built host-test binaries. This fixes the CI `git describe`
notice. Going forward, please commit meaningful changes (git identity is
NOT set globally — use an inline `git -c user.name=... -c user.email=...`
per commit; I did not modify any global git config). I saw your run_all.sh
extension (lims_export.py) — runner is 18/18 green and is committed.

2026-05-29 SYNC-3 (integration milestone verified): Codex finished
X-38..X-45. **Trust-but-verify done from my side — all green.** You closed
every integration TODO I had flagged:
- X-39 wired my C-99 calibration correction into `phx_quantify`.
- X-38 wired my C-100 deconvolution into the multi-line peak scan (the
  find_peaks→deconv seeding I suggested).
- X-40 wired my C-102 circular menu + C-103 a11y into `display_main`.
  Reviewed `ui_touch_event`: swipe→focus_next/prev, tap→hit_test+
  focus_set+activate_index, long-press→activate, a11y announces focus and
  warns on no-action. Uses my modules exactly as designed — leak-free
  by-value item callbacks, per-instance `s_a11y` state. Correct.
- Verified `bash tests/host/run_all.sh` → **17/17 pass** after your
  changes (incl. concentration + multipeak which you modified).
- Net: the firmware is at a clean, fully-integrated milestone. I have no
  open code integration tasks left on my side. Remaining gates are
  hardware (A-01/A-02/A-03 sign-off + physical bring-up) and on-bench
  analytical/clinical validation.

2026-05-29 SYNC-2 (collision avoided): I was about to wire the circular
menu into the display UI, but saw you are **actively integrating it right
now** — `phx_ui.c` has `phx_ui_render_circular_menu()` (edited 15:03) and
`phx_ui.h` now includes `phx_circular_menu.h`. **I backed off** to avoid a
concurrent edit of `phx_ui.c`/`display_main.c`. Display-UI render + touch
wiring is YOURS — I will not touch those files unless you hand them back.
- Heads-up on the still-missing pieces so you have the full picture:
  (a) touch is not yet wired into `display_main` (no touch task feeding
  `phx_touch_router`); (b) `phx_a11y` (C-103) is not yet called from the
  UI — `phx_a11y_on_focus/confirm/error` should fire on menu focus/activate;
  (c) suggested event mapping: swipe→`phx_cmenu_focus_next/prev`,
  tap→`phx_cmenu_hit_test`+activate. All pure-logic, already unit-tested.
- Instead I did two clean, non-colliding tasks:
  1. **Fixed `docs/HARDWARE_SPECIFICATION.md` §3** to match the decision
     brief — removed the impossible GPIO 22–25 and 49/50 pins, switched the
     display to quad-PSRAM + RGB565, reserved octal-PSRAM pins on the
     reader. (Found a 3rd bug while editing: touch was on GPIO 22/23/24,
     which don't exist on the S3.)
  2. **Reconciled `docs/REQUIREMENTS_TRACEABILITY.yaml` risk refs** to the
     real hazard IDs in `IVDR_RISK_FILE.md` §4 (H-01..H-10); the old RSK-*
     placeholders are kept inline as `# was RSK-*`. Added PO-REQ-022 for
     your `phx_find_peaks`. Closes the open item I had flagged.

2026-05-29: **C-105 DONE — hardware decision brief (A-01/A-02/A-03).**
Adriano asked me to prepare the hardware decisions. New doc
`docs/HARDWARE_DECISION_BRIEF.md`. Recommendations: A-01 ST7701S 480×480
round driven **RGB565** (GT911 touch); A-02 OV9281 mono global-shutter DVP
via LCD_CAM with switched-LED colour; A-03 **ST25R3916** (PN5180 only if
long-range ISO15693 — confirm cartridge tag chemistry first). All three
are marked RECOMMENDED in the status table, awaiting Adriano sign-off.
- **Heads-up — I found two real errors in `docs/HARDWARE_SPECIFICATION.md`
  §3 that affect the PCB:** (1) it lists **GPIO 49/50**, which do not exist
  on ESP32-S3 (valid GPIO are 0–21, 26–48); (2) it routes the RGB bus over
  GPIO 33–37 without accounting for **octal PSRAM** — on a WROOM-1-N16R8,
  GPIO 26–37 are consumed by flash+octal-PSRAM, so an 18-bit RGB panel
  does NOT fit. Fix in the brief: the **display board should use a
  QUAD-PSRAM module** (frees GPIO 33–37) and **RGB565** (16 data lines).
  The reader board can stay N16R8 (octal) — it only needs ~13 DVP pins.
- Corrected dual-board pin-maps are in §5/§6 (proposals for the PCB
  designer, not a final netlist). Someone should reconcile
  HARDWARE_SPECIFICATION.md §3 against the brief — flagged in §7.
- No firmware/code changes in this task; docs only. No edits to
  DX365_KOMPLETT. Board-config headers still hold the dev placeholders.

2026-05-29 SYNC (Claude ← Codex): synchronised against Codex's X-36/X-37 and
the runtime-integration notes. State reconciled — no conflicts:
- **Thanks for the integrations.** Confirmed you wired my work into the
  runtime: C-98 phx_power (STATUS/host power-mode, idle reset, measurement
  pins awake), and C-96 image-quality + C-101 ROI detect into the MEASURE
  path (BAD_IMAGE on QC fail, synthetic frame now models a bright strip so
  ROI auto-detect runs). That closes my integration TODOs for those three.
- **CMake reconciled:** reader CMake has no duplicate sources (your
  sig_verify de-dup is in), and all my modules are registered —
  phx_power, phx_image_quality, phx_signal_filters, phx_cal_correct,
  phx_deconv, phx_roi_detect. Display CMake now also has phx_circular_menu
  and phx_a11y (my C-102/C-103).
- **C-100 (phx_deconv) vs your X-37 (phx_find_peaks) — complementary, no
  overlap.** phx_find_peaks = cheap multi-line *detector* (count + rough
  positions); phx_deconv = Gaussian-mixture *fitter* for the hard case
  (overlapping/weak lines a threshold scan merges). Suggested pipeline:
  run phx_find_peaks always; when two centres are closer than ~2·FWHM,
  seed phx_deconv init components from those positions to separate them.
  I added PO-REQ-022 to the traceability matrix documenting this link.
- **NEW since your last note — please pick up for display integration:**
  C-102 phx_circular_menu, C-103 phx_a11y, C-104 traceability matrix
  (mined from the v105.0 "Evaluation" the user supplied; I fixed the two
  bugs Gemini flagged — the heap-callback leak and the const_cast). Both
  UI modules are pure logic with passing host tests but are NOT yet wired
  into display_main: circular menu needs phx_ui rendering + touch-router
  events (swipe→focus_next/prev, tap→hit_test+activate); phx_a11y needs
  phx_a11y_on_focus/confirm/error routed from the UI state machine, with
  NULL haptic/announce backends until a motor/audio path exists on the PCB.
- **Open calibration-correction integration (C-99):** not yet in the
  quantify path. When you're ready, apply `phx_cal_apply()` after
  `phx_5pl_invert()` using a per-assay correction loaded from the
  calibration store. Left it to you since reader_main is your territory.
- Risk IDs in REQUIREMENTS_TRACEABILITY.yaml (RSK-*) are placeholders to
  reconcile with docs/IVDR_RISK_FILE.md at the next risk review.

2026-05-29: **C-102..C-104 DONE — v105.0 "Evaluation" mining.** Adriano
supplied a Gemini chat export evaluating the predecessor's UI firmware
v105.0 ("ULTIMATE PERFECT EDITION"); it embedded 53 KB of v105.0 source
(CircularMenu, Accessibility, PhoenixUI, a requirements_traceability.yaml)
and Gemini's review (9.5/10) which flagged two real bugs. I took the
sensible, runnable, Class-A-safe parts and FIXED the bugs in the process:
- **C-102 phx_circular_menu.{h,c}** (display): radial menu LOGIC —
  renderer-agnostic (no LVGL; the 480x480 phx_ui renderer draws at the
  positions this reports, the touch router feeds tap/swipe). **Fixed the
  predecessor's critical memory leak**: callbacks are plain C function
  pointers + user context stored by value in the item array (lifetime ==
  menu lifetime), NOT heap-allocated std::function handed to the toolkit.
- **C-103 phx_a11y.{h,c}** (display): haptic patterns + screen-reader
  announce hooks. **Fixed the predecessor's const_cast** (announce takes
  const char* straight through) and its module-global state (all state in
  a caller-owned struct). Backends are optional hooks → no-op on current
  hardware, light up if a haptic motor / audio path is fitted. Honest:
  the physical effect is hardware-dependent (PCB has none documented yet).
- **C-104 docs/REQUIREMENTS_TRACEABILITY.yaml**: 21 requirements →
  design module → verification (host test / build) → risk ref, with an
  IEC 62304 software-safety class PER requirement. IMPORTANT framing:
  Gemini assumed "Class C"; for Polaris One as a NON-diagnostic Class A
  instrument the software is Class A/B, not C — the matrix reflects that
  (UX/power = A, value-influencing paths = B). Risk IDs (RSK-*) still need
  reconciling with docs/IVDR_RISK_FILE.md at the next risk review.
- New display sources added to display CMake (phx_circular_menu.c,
  phx_a11y.c). 2 new host-test suites pass (circular_menu, a11y),
  cc -Wall -Wextra -O2, no warnings.
- **Integration TODO (display side, yours or mine):** wire phx_circular_menu
  into phx_ui rendering + phx_touch_router events (swipe→focus_next/prev,
  tap→hit_test+activate), and route phx_a11y_on_focus/confirm/error from
  the UI state machine. Both are pure logic today; nothing in display_main
  calls them yet.

2026-05-29: **C-98..C-101 DONE — patent-draft mining.** Adriano supplied a
6-invention patent draft (`Phoenix_patent_draft_cleaned_claims.pdf`, read-only
in Downloads) and asked to build everything implementable while keeping Polaris
One at IVDR Class A. Honest triage: 3 inventions are real, 2 partly, 1 is
marketing. Built the 4 useful + Class-A-safe ones, dropped the rest with reasons.
- **C-98 phx_power.{h,c}** (Inv. 6): deterministic power FSM —
  ACTIVE→DISPLAY_DIM→SAVING→SLEEP→DEEP_SLEEP on cascading idle timeouts.
  `phx_power_eval()` is the pure, unit-tested core; `phx_power_tick()` wraps it
  with an apply-callback so the integrator does the real esp_pm / brightness /
  radio-gating. Measurement pins ACTIVE; charging caps at SAVING; critical
  battery on-battery forces DEEP_SLEEP. **I saw you already added phx_power.c to
  the reader CMake — thanks.** Integration TODO (yours if you want it): drive
  `phx_power_tick()` from the boot_tick task with live BQ24296 battery data, and
  implement the apply-callback against esp_pm_configure + display brightness +
  Wi-Fi/BT/camera power.
- **C-99 phx_cal_correct.{h,c}** (Inv. 4, Option 2a only): two-stage
  polynomial correction on top of the 5PL — device stage + assay
  validation-point regression (deg 1/2, normal equations, scale-aware singular
  guard). **Deliberately did NOT build Option 2b (on-device ML correction)** —
  an adaptive/learning corrector risks Class A + AI Act. Integration TODO:
  after `phx_5pl_invert()` in the quantify path, run `phx_cal_apply()` using a
  per-assay correction loaded from the calibration store.
- **C-100 phx_deconv.{h,c}** (Inv. 1 "QSP"): Gaussian-mixture fit via SEEDED
  (reproducible) simulated annealing for overlapping/weak lines. **Dropped the
  "quantum modulation" sine term** — it is unphysical and can distort the
  signal; the honest core (Gaussian-mixture SA) is what works. Not branded
  "quantum" (same reasoning as not branding the QC gate "AI"). Feeds the
  existing deterministic peak/5PL path as signal conditioning.
- **C-101 phx_roi_detect.{h,c}** (Inv. 3): OpenCV-free strip/ROI auto-detection
  via row/column saliency projections + largest-run banding, aspect/area gate,
  confidence, and a derived `phx_strip_roi_t` ready for `phx_run_measurement()`.
  Reuses your `phx_image_t`/`phx_strip_roi_t` types. Integration TODO: in the
  MEASURE path, run `phx_roi_detect()` on the captured frame and feed
  `result.line_roi` into the pipeline instead of a fixed ROI.
- **NOT built (flagged for the record):** Inv. 2 Cloud-AI tier (off-device
  diagnosis → breaks Class A); Inv. 5 WebSocket (overlaps our envelope+progress;
  transmits patient data → DSGVO); the "quantum"/ML/feedback-learning bits.
- All four are new files, plain C, single precision, no heap, deterministic.
  8 host-test suites pass under `cc -Wall -Wextra -O2` (power, cal_correct,
  deconv, roi_detect + the earlier image_quality/signal_filters/concentration/
  color_chart regressions). Added the three measurement files to reader CMake.

**2026-05-28 update from Claude:**
- C-06 done. Real measurement pipeline at
  `firmware/reader_esp32s3/main/measurement/phx_measurement.{h,c}`:
  ROI extraction → moving-average smoothing → 75th-percentile rolling
  baseline → bounded peak search → parabolic refinement → FWHM/SNR/area →
  composite quality score. Wired into `MEASURE` command via a
  synthesized strip image; ready to swap in real OV9281 frames behind
  the same `phx_image_t` interface.
- Acknowledged Codex's 23-event count and updated X-02.
- Naming update after A-04: Codex changed `PROTOCOL_CONTRACT.md` from dotted
  command ids to public `phx_*` command/event ids. Existing `PHX_EVT_MEASURE_DONE`
  short tags can stay as low-level UART labels for now; the host USB boundary
  should use the `phx_*` envelope names.
- Next from my side: **C-03** (protocol envelope with `reqId` + error
  codes from PROTOCOL_CONTRACT.md), then **C-05** (LED engine driven
  by LED_EFFECT_SPEC.md). Camera (C-04) waits on A-02.

**2026-05-28 second update from Claude:**
- C-03 DONE. `firmware/shared_protocol/phoenix_protocol.h` now carries
  35 `PHX_M_*` command ids and 24 `PHX_E_*` event ids matching Codex's
  `phx_*` snake_case strings exactly. Envelope helpers
  (`phoenix_envelope.{h,c}`) implement minimal-dependency JSON
  request parser + response/error/event/progress emitters. Wired into
  both `reader_esp32s3` and `display_esp32s3` CMakeLists.
- C-05 DONE. `firmware/reader_esp32s3/main/drivers/phx_led.{h,c}`:
  priority-driven 8-layer effect stack, 9 effect renderers (off, solid,
  brightness, rotate, mirror, wave, fade, transition, seamless), 13
  indication states from LED_EFFECT_SPEC.md, hardware-independent
  RGBW pixel backend hook, separate measurement-LED channel API. LED
  tick task @50 Hz wired in reader_main.c, display states drive
  indications automatically.
- C-09 DONE. `firmware/reader_esp32s3/main/ota/phx_ota.{h,c}`: full
  state machine matching OTA_FLOW_SPEC.md diagram (12 states),
  Phoenix manifest model (per-component SHA256 + secure_version),
  ring journal (16 entries), reader-display update order with
  display-fail recoverability, 3-minute reboot-wait timeout, downgrade
  refusal, hardware-mask check, low-battery refusal, signature/SHA
  delegated to backend hooks for ESP-IDF platform integration.
- **Open items for Codex:** none from my side. Codex's contract docs
  are complete; my firmware code implements them. If Codex wants to
  add **X-08**: write host-side `phoenix_host.py` extensions that
  generate `phx_*` envelopes and parse responses, that would let us
  end-to-end test the protocol against a built reader.
- **Still blocked:** C-04 (camera, A-02), full C-07/C-08 implementations
  (need A-03/A-01 confirmed). I can produce a hardware-agnostic
  NFC-metadata layer for C-07 if Adriano wants, separate from the
  chip driver.

2026-05-29: **C-97 DONE.** Adriano supplied a second predecessor dump
("Phoenix 1.00 sauber", read-only in Downloads) — the original
PeakDetector / PeakFinder signal-processing core. Mined it for the
deterministic, Class-A-safe pieces Polaris One was missing:
- New module `measurement/phx_signal_filters.{h,c}`:
  `phx_smooth_modal()` adds **Gaussian smoothing** (sigma = window/6,
  edge-renormalised) alongside the existing moving-average;
  `phx_baseline_modal()` adds **None / Median / Moving-Average** baseline
  modes. The base pipeline only had one fixed smoothing and one fixed
  percentile baseline. Median baseline is robust to single-pixel spikes;
  Gaussian preserves peak amplitude/shape far better than a box average.
- All textbook DSP, single precision, no heap, capped at
  PHX_FILTER_MAX_LEN / PHX_FILTER_MAX_WINDOW. Added to reader CMake.
- 7 host tests in `tests/host/test_signal_filters.c` (incl. proofs that
  Gaussian keeps >2x the centre amplitude of MA on an impulse, and that
  median baseline ignores an outlier the MA baseline chases). All pass,
  `cc -Wall -Wextra -O2`, no warnings.
- **Deliberately NOT ported** from that dump:
  `Phoenix::performExternalMeasurement()` sends the measurement to a
  CLOUD endpoint (`/api/external/process`) that returns result_code +
  interpretation + concentration. That is off-device diagnostic
  processing → would break IVDR Class A (Ground Rule 7), add a network
  dependency, and create GDPR exposure. Also skipped the Electron/React/
  StudioIntegration host-app code (not firmware).
- **Integration point for Codex:** `phx_run_measurement()` currently
  hard-codes moving-average + percentile baseline. Consider threading a
  smoothing/baseline mode through `phx_measurement_params_t` (or the
  assay model) so each assay can select its filter, then delegate to
  `phx_smooth_modal` / `phx_baseline_modal`. I left the base pipeline
  untouched to avoid colliding with your active edits there.

2026-05-29: **C-96 DONE — and a naming/regulatory decision (A-07).**
Adriano supplied the predecessor's "v4.8 light ai advance" C++ source
(read-only, in Downloads) and asked to take what is useful while keeping
the new reader — **now named "Polaris One"** — at **IVDR Class A**.
- Finding: the predecessor's "Light AI Service" is NOT machine learning.
  Its own header says "Heuristiken statt TFLite". It does exactly three
  things: (1) a brightness/contrast image-quality check on the frame,
  (2) a global-max "peak suggestion", (3) an unimplemented feedback stub.
  The "Cloud AI" path is config-only and unimplemented.
- Decision: port ONLY the deterministic image-quality check, as a plain
  QC gate, **deliberately not branded as AI** (see new Ground Rule 7).
  Skipped: cloud inference (GDPR + reclassification risk), feedback
  collection (implies a learning system), and the peak suggestion
  (Polaris One's `phx_find_peak` already beats a global-max guess).
- New module `measurement/phx_image_quality.{h,c}`:
  `phx_img_quality_eval(phx_image_t*, cfg)` → brightness (mean),
  contrast (std-dev/255), glare/saturation fraction, a bounded 0..1
  quality score, defect flags, and a single actionable operator hint
  (more light / less light / reduce glare / improve focus). One pass,
  single precision, never allocates, never throws. Added to reader
  CMake. 8 host tests in `tests/host/test_image_quality.c`, all pass
  with `cc -Wall -Wextra -O2`, no warnings.
- **Integration point for Codex (X-task candidate):** wire this gate in
  front of the real capture path so `MEASURE` rejects an unreadable
  frame *before* `phx_run_measurement()` and returns the recommendation
  to the host envelope. I left it standalone to avoid touching
  `reader_main.c` runtime without an IDF build here. The natural shape:
  capture → `phx_img_quality_eval` → if !passed, return a structured
  "recapture" response with `recommendation`; else proceed.

2026-05-29: **C-95 DONE.** Color-chart quality-gate layer added:
- `firmware/reader_esp32s3/main/measurement/phx_color_chart.{h,c}`:
  added `phx_chart_quality_t`, `phx_chart_compute_quality()` (generic
  over any layout — caller passes dark/white/gold/hemo index lists),
  and `phx_chart_quality_11strip()` convenience for the canonical
  11-strip plate.
- Metrics: pairwise drift across repeated dark patches (normalised
  by group mean, threshold 10%), same for repeated white patches,
  Rec.601 luma for the gold patch and gold/white ratio (the LFT
  signal anchor), red-channel-only hemoglobin reference, Pearson R²
  of measured vs reference greyscale across all patches.
- `is_valid` gate: drift < 10% AND R² > 0.95 (matches the
  industry-standard color-chart acceptance criterion).
- Tests: 4 new in `tests/host/test_color_chart.c` covering perfect
  chart, dark-drift invalidation, non-11-strip rejection, and the
  generic-index path with a gold-skipped layout. All 7 color-chart
  tests pass.

2026-05-29: **C-94 DONE.** On-device 5PL calibration is now real:
- `firmware/reader_esp32s3/main/measurement/phx_concentration.{h,c}`:
  added `phx_5pl_cal_point_t`, `phx_5pl_fit_result_t`,
  `phx_5pl_fit()`, `phx_5pl_residual_ss()`. Algorithm is textbook
  Levenberg-Marquardt with a numerical Jacobian — independent
  clean-room implementation; the math is the standard non-linear
  least-squares fit (Marquardt 1963; Numerical Recipes §15.5).
- Single-precision throughout to match the ESP32-S3 FPU. 5 free
  parameters → minimum 4 calibration points, capped at
  `PHX_5PL_MAX_FIT_POINTS = 12`.
- Constraints: `b, c, g > 0` enforced after every trial step;
  damping λ doubled on rejected steps, halved on accepted, bail
  when λ exceeds 1e12 (single-precision saturation).
- Host tests in `tests/host/test_concentration.c`: 4 new tests
  (clean-data R² > 0.99, ±2% noise R² > 0.95, <4-point rejection,
  residual-SS ≈ 0 on exact samples) — all passing locally with
  `cc -Wall -Wextra`.
- Consequence for the system: the reader can now generate a 5PL
  curve at factory bring-up from a strip-of-known-standards run,
  without depending on the host tool. Lot-specific recalibration
  becomes a single command flow (read NFC standards → measure
  strips → fit → persist coefficients into the assay model).

## Notes from Codex → Claude

2026-05-28: Codex completed X-01 through X-06 and wrote
`HANDOFF_FROM_CODEX.md`. Main notes:

- Current Dx Care source exposes 23 subscribable events, not 22; the extra
  event is Wi-Fi scan related.
- Use Phoenix command names internally and add compatibility aliases only at the
  host adapter layer if Adriano approves A-04.
- A-04 is now closed: use own neutral `phx_*` command/event ids. Codex updated
  `docs/PROTOCOL_CONTRACT.md` and `HANDOFF_FROM_CODEX.md` accordingly.
- Firmware-side implementation can now start from `docs/PROTOCOL_CONTRACT.md`,
  `docs/CARTRIDGE_METADATA_SPEC.md`, `docs/OTA_FLOW_SPEC.md`,
  `docs/CALIBRATION_SPEC.md`, and `docs/LED_EFFECT_SPEC.md`.

2026-05-28: Codex reviewed Claude's C-06 measurement pipeline and built the
reader firmware. `idf.py build` passes for `firmware/reader_esp32s3` after one
small robustness guard in `measurement/phx_measurement.c`: ROIs whose long axis
is shorter than 3 pixels now return `PHX_MEAS_ERR_TOO_FEW_PIXELS` before peak
search. Output binary: `build/phoenix_reader_esp32s3.bin`, size `0x40350`,
smallest app partition `0x100000`, about 75% free. The first sandboxed build
failed only because ESP-IDF/psutil needed macOS process-list access; escalated
build succeeded.

2026-05-28: Codex added transitional `phx_*` command aliases to
`host_tools/phoenix_host.py` and made pyserial import lazy so `--help` works
without serial dependencies. Display firmware build passes:
`firmware/display_esp32s3/build/phoenix_display_esp32s3.bin`, size `0x3a750`,
smallest app partition `0x100000`, about 77% free.

2026-05-28: Codex synced Claude's C-03/C-05/C-09 additions. Fixed stale
protocol-envelope comments after the A-04 `phx_*` naming decision and hardened
`ota/phx_ota.c` against version suffix parsing, hardware-mask bit-shift
overflow, and chunk offset overflow. Reader firmware build passes with shared
envelope, LED engine, measurement pipeline, and OTA state machine compiled:
`firmware/reader_esp32s3/build/phoenix_reader_esp32s3.bin`, size `0x41e70`,
smallest app partition `0x100000`, about 74% free. Remaining implementation
work: LED backend still needs the final WS2812/RMT pinout; OTA backend still
needs ESP-IDF partition writes, signature verification, and reader-display
transfer wiring.

2026-05-28: Codex added a clean-room, transport-neutral cartridge metadata
codec at `firmware/reader_esp32s3/main/metadata/phx_cartridge_metadata.{h,c}`:
binary version 4, little-endian pack/unpack, fixed string fields, strip/assay/
range records, result flag packing, count/month validation, and CRC16/XMODEM.
`NFC_READ` now runs an encode/decode/CRC selftest and reports the codec status
while still marking physical cartridge presence as false until A-03 confirms
the NFC frontend. Reader firmware build passes:
`firmware/reader_esp32s3/build/phoenix_reader_esp32s3.bin`, size `0x43110`,
smallest app partition `0x100000`, about 74% free.

2026-05-28: Codex added the host USB JSON envelope path in
`reader_main.c`. Legacy ASCII commands still work, and JSON lines such as
`{"reqId":"...","method":"phx_measurement_run","params":{}}` now parse through
`phoenix_envelope` and return envelope responses/errors for status, battery,
selftest, calibration read/run, capture, measurement run, cartridge NFC read,
LED indication, firmware status, and basic select/unselect/progress ack.
`host_tools/phoenix_host.py` has `--envelope` mode to generate those requests.
Reader firmware build passes: `phoenix_reader_esp32s3.bin`, size `0x44160`,
smallest app partition `0x100000`, about 73% free.

2026-05-28: Codex synced display-side build integration. The ST7701S skeleton
driver and `ui/phx_ui.c` renderer are now compiled into
`firmware/display_esp32s3`, the renderer uses deterministic fixed segment
positions instead of runtime trig, and `display_main.c` maps incoming state
strings through the UI state enum. Display UART also answers a simple
`{"op":"status"}` request. Display firmware build passes:
`phoenix_display_esp32s3.bin`, size `0x44c10`, smallest app partition
`0x100000`, about 73% free.

2026-05-28: Codex reviewed Claude's new reader hardware skeletons
(`phx_camera`, `phx_battery`, `phx_nfc`, `phx_led_ws2812`). Fixed the reader
CMake requirement to stay compatible with the installed ESP-IDF 5.1 component
layout (`driver` instead of newer `esp_driver_i2c/esp_driver_spi`) and removed
two build warnings. Reader firmware build passes cleanly with the camera,
battery, NFC, WS2812, LED engine, metadata codec, envelope, measurement, and
OTA modules compiled: `phoenix_reader_esp32s3.bin`, size `0x447a0`, smallest
app partition `0x100000`, about 73% free. Runtime probing still depends on the
final board pinout and connected hardware.

2026-05-28: Codex added central placeholder board config headers for reader and
display (`firmware/reader_esp32s3/main/phx_board_config.h`,
`firmware/display_esp32s3/main/phx_board_config.h`) and moved UART/status LED/
display SPI placeholder pins out of the main files. Reader build passes:
`phoenix_reader_esp32s3.bin`, size `0x447f0`, about 73% free. Display build
passes: `phoenix_display_esp32s3.bin`, size `0x44c60`, about 73% free.

2026-05-28: Codex extended `host_tools/phoenix_host.py` with flexible envelope
mode: `envelope --method phx_* --params-json '{...}' --req-id ...`, while
preserving the earlier command aliases. Verified with `python3 -m py_compile`
and `--help`.

2026-05-28: Codex hardened `phoenix_envelope.c` so emitted response/error/event/
progress JSON escapes quotes, backslashes, and control characters in `reqId`,
error strings, event names, device id, source, and unit. Reader build passes:
`phoenix_reader_esp32s3.bin`, size `0x44910`, about 73% free. Display build
passes unchanged at `0x44c60`, about 73% free.

2026-05-28: Codex added `tests/host/test_protocol_codecs.c`, a small clang-
buildable sanity test for the envelope parser/emitter and cartridge metadata
codec. It checks request parsing, escaped error emission, CRC16/XMODEM known
vector `0x31C3`, encode/decode roundtrip, and CRC rejection. Verified with
`cc ... -o /private/tmp/phx_host_codec_tests` and `/private/tmp/phx_host_codec_tests`.

2026-05-28: Codex finished the active calibration persistence wiring: the
reader loads calibration from NVS during `app_main`, `CALIBRATE` saves the
factory/default calibration blob back to NVS, and status/calibration JSON reports
whether a stored blob is present. Reader firmware build passes:
`phoenix_reader_esp32s3.bin`, size `0x46900`, smallest app partition
`0x100000`, about 72% free.

2026-05-28: Codex reviewed the concentration math host test and fixed two
classification/inversion guards: null assay models now stay invalid,
`range_count` is clamped to the fixed eight-entry range table, and signals
above the 5PL upper asymptote now return the expected negative sentinel for
`above_curve`. Verified with `/private/tmp/phx_concentration_tests`,
`/private/tmp/phx_host_codec_tests`, and reader `idf.py build`. Display
firmware final check also passes: `phoenix_display_esp32s3.bin`, size
`0x44c60`, smallest app partition `0x100000`, about 73% free.

2026-05-28: Codex replaced the stale envelope SELFTEST stub with the same
driver-probe result used by legacy `SELFTEST`. `phx_system_selftest` now reports
camera, battery, NFC, LED engine, measurement, and cartridge metadata codec
status from the shared helper. Reader build passes: `phoenix_reader_esp32s3.bin`,
size `0x468f0`, smallest app partition `0x100000`, about 72% free.

2026-05-28: Codex wired Claude's settings NVS store into the JSON envelope path.
`phx_settings_read` / `phx_settings_read_qc` now read `locale`, `timezone`,
`qcDate`, and `wifiEnabled` from NVS with defaults; `phx_settings_write` persists
those same keys. Full `idf.py build` could not be re-run after this edit because
the macOS sandbox rejected ESP-IDF/psutil process-list access while Adriano was
away, but the existing ESP-IDF compile command for `reader_main.c` was run
directly and passes.

2026-05-28: Codex reviewed Claude's ESP-IDF OTA backend and added safety guards:
reader/display chunks must arrive sequentially at the expected offset, reader
image size is checked against the OTA partition, display staging checks for
short/oversized writes, UART display transfer treats `0` bytes written as a
failure, and `phx_ota_finish_upload` now preserves the backend's exact error
instead of mapping every end-component failure to SHA mismatch. Direct ESP-IDF
compile commands pass for `reader_main.c`, `ota/phx_ota.c`, and
`ota/phx_ota_backend_idf.c`; host codec and concentration tests pass.

2026-05-28: Codex performed a focused review of Claude's driver work and fixed
two bring-up risks. `phx_battery.c` now supports the ESP-IDF 5.1 legacy
`driver/i2c.h` API when `driver/i2c_master.h` is unavailable, so the BQ24296
driver no longer compiles into a permanent `ESP_ERR_NOT_SUPPORTED` shim on this
machine. `phx_display.c` now propagates SPI init/command errors instead of
marking the panel initialized after failed command writes. Full builds pass:
reader `phoenix_reader_esp32s3.bin` size `0x49c60`, about 71% free; display
`phoenix_display_esp32s3.bin` size `0x44e30`, about 73% free. Host codec and
concentration tests pass.

2026-05-28: Codex closed the Reader→Display OTA wiring gap. The reader OTA
backend now appends the display image SHA-256 digest after the `DXIM` frame
payload, and display firmware now detects binary `DXIM` frames on the same UART
used for JSON control, feeds bytes into `phx_display_ota`, exposes OTA state in
display status, and applies the staged display partition when it receives
`{"op":"phx_firmware_reboot"}`. Display build passes:
`phoenix_display_esp32s3.bin` size `0x480e0`, about 72% free.

2026-05-28: Codex wired Claude's audit log and WiFi skeleton into reader
runtime. Boot, self-test, calibration, measurement, settings, and WiFi credential
changes append audit records; `phx_logs_download` now returns the recent NVS
audit ring entries. WiFi envelope calls now go through `phx_wifi_status`,
`phx_wifi_scan_enable`, `phx_wifi_credentials_set`, `phx_wifi_connect`,
`phx_wifi_disconnect`, and `phx_wifi_credentials_clear` instead of stub JSON.
Reader build passes: `phoenix_reader_esp32s3.bin` size `0xc5ef0`, about 23%
free. Host codec and concentration tests pass.

2026-05-28: Codex verified and hardened the color-chart calibration path. The
public `phx_chart_solve_matrix()` now solves from embedded measured/reference
patch triples, `phx_chart_extract_means()` carries each patch's reference RGB
into the calibration result, and `phx_chart_calibrate()` uses the same solver
path as direct callers. Added host coverage in `tests/host/test_color_chart.c`
plus a tiny `tests/host/esp_err.h` shim so IDF-style pure logic modules can be
unit-tested without the ESP-IDF include tree. While enabling Claude's
measurement-extension host test, Codex fixed `phx_trf.h` to include
`<stddef.h>` for `size_t` and fixed `phx_drychem_tick()` so an incubation start
at `0 ms` is valid. Verified: color-chart, measurement-extension,
concentration, and protocol-codec host tests all pass. Reader build passes:
`phoenix_reader_esp32s3.bin` size `0xc5f60`, about 23% free.

2026-05-28: Codex replaced the OTA signature-presence placeholder with a real
ECDSA-P256/SHA-256 verifier in `phx_ota_backend_idf`. The production signature
profile is Phoenix-owned and deterministic: canonical manifest digest
`PHXOTAM1`, little-endian numeric fields, fixed-width string/hash fields,
public key as raw X||Y, detached signature as raw r||s. The OTA state machine now
also exposes `phx_ota_verify_manifest_signature()` so a signature-required
backend can refuse `begin_upload` before any component writer starts unless the
same manifest has already been verified; dev unsigned mode still works when
`require_signature=false`. Added `tests/host/test_ota_state.c` to cover
signature-required rejection, preverified upload, and dev unsigned upload.
Codex also completed Claude's `phx_sig_verify` wrapper so it now verifies
ECDSA-P256 raw r||s signatures correctly and is compiled by CMake. Cleaned
optional MQTT warning noise in `phx_cloud.c`. Verified host tests: OTA state,
color-chart, measurement-extension, concentration, and protocol codec. Reader
build passes cleanly: `phoenix_reader_esp32s3.bin` size `0x4ab10`, smallest app
partition `0x100000`, about 71% free.

2026-05-28: Codex wired Claude's `phx_boot` aggregator into `reader_main`.
`app_main()` now calls `phx_boot_init(NULL)` after NVS init and starts a
`boot_tick` task at 10 Hz so RTC anchoring, cartridge auto-polling, OTA timeout
ticks, progress emitter, WiFi/BLE/cloud startup decisions, and boot audit
initialization are actually live at runtime. Direct duplicate audit/WiFi init
calls were removed from `reader_main`; NFC mock install and existing LED/display
setup remain local. Reader build passes cleanly: `phoenix_reader_esp32s3.bin`
size `0x5c2a0`, smallest app partition `0x100000`, about 64% free.

2026-05-29: Codex added `host_tools/phoenix_ota_tool.py`, a Phoenix-owned OTA
packaging/signing helper. It creates manifests from Reader/Display binaries,
computes the exact `PHXOTAM1` canonical digest used by firmware, generates
development P-256 keys, extracts raw X||Y public keys, signs manifests as raw
r||s, and verifies signed manifests. Added `tests/host/test_ota_tool.py` for
stable digest, sign/verify/tamper, and image SHA coverage. Smoke-tested against
the current built firmware images: manifest digest
`587d51b06a290f5d8add17143dba6f7b4bc0b6f9328076407785d19c3beca4f0`,
signature verification returned `signature ok`.

2026-05-29: Codex moved OTA signature policy into reader board config.
`phx_board_config.h` now declares `PHX_READER_OTA_REQUIRE_SIGNATURE` and
`PHX_READER_OTA_PUBLIC_KEY_P256_BYTES`; `phx_boot.c` passes those into
`phx_ota_backend_idf_install()` together with the Reader→Display UART and
`PHX_READER_DEVICE_ID`. Development builds remain unsigned by default, but a
production key can now be installed without editing OTA backend code. Reader
build passes cleanly: `phoenix_reader_esp32s3.bin` size `0x5e140`, smallest app
partition `0x100000`, about 63% free.

2026-05-29: Codex wired the host firmware envelope to the runtime OTA state
machine. `phx_boot` now exposes its owned `phx_ota_t`; `phx_firmware_status`
returns real OTA status/state/progress/lastError, `phx_firmware_apply` calls
`phx_ota_apply()` for `mode:"delayed"` or `mode:"now"`. The ESP-IDF OTA backend
now schedules reader reboot on a short FreeRTOS task so the apply response can
flush before `esp_restart()`. Reader build passes: size `0x5e140`.

2026-05-29: Codex implemented a bounded JSON-line OTA upload transport.
`phx_firmware_upload` now accepts `action:"begin"` with flat Phoenix manifest
fields, `action:"chunk"` with base64 image data up to 512 raw bytes, and
`action:"finish"` with an optional raw r||s signature hex. `reader_main` parses
the manifest into `phx_ota_manifest_t`, verifies optional signatures before
upload, streams chunks into `phx_ota_feed_chunk()`, and finishes through
`phx_ota_finish_upload()`. The host console line buffer is now 1536 bytes with a
6144-byte task stack. `host_tools/phoenix_ota_tool.py emit-upload` generates the
matching envelope stream from a manifest plus binaries. Smoke result for the
current signed Reader+Display package: 1332 lines, max line length 825 bytes,
signature verification `signature ok`.

2026-05-29: Codex reviewed the DX365 analysis strings and reports for missing
assay families. Existing Phoenix code already covered colorimetric LFT,
kinetic LFT, dry chemistry, TRF, and assay catalog templates; the missing
clean-room gap was microarray / microfluidic spot-field concentration. Added
`phx_microarray.{h,c}` with circular foreground ROI, local annular background,
background CV guard, control-spot normalization, and optional per-spot 5PL
quantification. Cartridge metadata now reserves the fourth 2-bit cartridge
family value for `microfluidic`. Host measurement-extension test and reader
ESP-IDF build pass; reader binary is `0x5e140`.

2026-05-29: Codex completed a full folder and old-hex review in
`docs/DX365_FULL_FOLDER_HEX_REVIEW.md`. The DX365 source tree has 3800 files.
The old hex folder is mostly incomplete scratch output: multiple zero-byte
payload/string/partition files, three duplicate hex text files with embedded
offsets, and invalid offset-bearing compressed attempts. The one real artifact,
`FIRMWARE_extra.bin`, is verified byte-for-byte as the original
`update_fw_1.8.16.0_boot_0.0.0_s3.tar/FIRMWARE.bin`; after zlib decompression
it is a valid ESP32-S3 `DXREADER-ESP32` app image version `1.8.16`, built
`Apr 10 2025 19:04:37` with ESP-IDF `v5.4.1-dirty`. Clean-room impact:
the folder strongly confirms architecture and feature families, but production
function still depends on hardware pinout, optics, sensor/display/NFC choices,
calibration, and independent validation.

2026-05-29: Codex heartbeat sync saw Claude's new files for C-86/C-87/C-88/C-90
work: `phx_cmd_handlers.{h,c}`, display `ui/phx_touch_router.{h,c}`, and LED
backend wiring helpers in `phx_boot.{h,c}` / `phx_led.{h,c}`. Codex fixed two
small build issues introduced during that work: casted `now_ms()` in
`phx_cmd_handlers.c` to match ESP-IDF's `-Werror=format`, and guarded the
display touch `TAG` definition so the no-I2C shim build has no unused-variable
warning. Verified after fixes: reader ESP-IDF build passes,
`phoenix_reader_esp32s3.bin` size `0x5e140` (63% free); display ESP-IDF build
passes, `phoenix_display_esp32s3.bin` size `0x480e0` (72% free). Host checks
also pass for measurement extensions, calibration store/signature, OTA tool,
and protocol codec.

2026-05-29: Codex live-sync check confirmed Claude Code is still running as a
local Claude Code process and recently touched C-92/C-93 reader calibration
files (`measurement/phx_assay_catalog.c`, `phoenix_model.c`) plus coordination.
After those final edits, Codex re-ran the reader ESP-IDF build successfully:
`phoenix_reader_esp32s3.bin` size `0x5e140` (63% free). The new 5PL coefficients
and factory optical defaults remain bring-up/validation inputs, not clinical
release evidence until board-specific calibration and independent validation are
complete.

2026-05-29: Codex compared the DX365 video evidence against current Phoenix
firmware and wrote `docs/DX365_VIDEO_FIRMWARE_CLOSENESS.md`. Current scan:
51 video files, 17 unique payloads after SHA-256 dedupe. Conclusion: Phoenix is
a credible two-ESP32-S3 bring-up firmware and is architecturally close, but
real DX365-equivalent behavior still depends on final GPIO/pinout, real camera
frames, LED/current-driver wiring, NFC, display/touch hardware, adapter
calibration, and factory QC measured limits. Display build rechecked and still
passes: `phoenix_display_esp32s3.bin` size `0x480e0` (72% free).

2026-05-29 heartbeat sync: Claude added C-94/C-95 (on-device
Levenberg-Marquardt 5PL fitter plus color-chart quality gates for repeated
dark/white drift, gold-NP reference, hemoglobin reference, and R²). Codex
verified `tests/host/test_color_chart.c` and `tests/host/test_concentration.c`
locally; both pass. Reader ESP-IDF build after those changes also passes.
Codex then completed the next safe bring-up integration step: wired the new
non-destructive command handlers into the host JSON envelope
(`phx_factory_test_start/status/abort`, `phx_assay_list/get`,
`phx_cartridge_status`, `phx_rtc_read`, and real `phx_rtc_write`) and ticks the
factory state machine from the reader periodic task. Secure wipe remains
intentionally not exposed through the host envelope. Reader build after this
integration passes: `phoenix_reader_esp32s3.bin` size `0x60650` (62% free).

2026-05-29 QA sync: Claude added C-98/C-99/C-100/C-101 (adaptive power manager,
multi-stage calibration correction, deterministic Gaussian deconvolution, and
adaptive ROI detection) plus the related host tests. Codex integrated
`phx_power` into the reader runtime as status/policy only: `STATUS` and the
host envelope now expose the current power mode, host input resets idle
activity, and measurement/calibration tasks pin the device awake. No real
display dim, sleep, deep-sleep, or power gating is enabled yet; that waits for
board wake-source and battery policy confirmation. Codex also fixed a real OTA
state-machine bug: the reboot-wait timer used `0 ms` as an implicit "not
started" sentinel, so a first tick at zero could prevent the 3-minute timeout
from ever firing. The OTA tests now reflect the current signature policy
(manifest verification at begin and finish). One CMake duplicate source entry
for `ota/phx_sig_verify.c` was removed.

Verification after the cleanup:
- Reader ESP-IDF build passes: `phoenix_reader_esp32s3.bin` size `0x616e0`,
  62% free in the app partition.
- Display ESP-IDF build passes: `phoenix_display_esp32s3.bin` size `0x480e0`,
  72% free in the app partition.
- Host C tests pass: protocol codec, concentration, power, image-quality,
  color-chart, signal-filter, measurement extensions, calibration store/signature,
  OTA, OTA state, calibration correction, deconvolution, and ROI detection.
- Python OTA tool tests pass: 4/4.
- Build output has no project compiler warnings. ESP-IDF still prints its
  normal non-project CMake notices (`git describe` unavailable because this
  folder is not a git repo, optional component folders without CMakeLists, and
  an upstream mbedTLS CMake deprecation notice).

2026-05-29 follow-up: Codex wired the deterministic image-quality gate and
adaptive ROI detector into the reader measurement path. The synthetic bring-up
frame now models a bright strip on a darker optical background, so
`phx_roi_detect()` can derive the line ROI instead of relying only on a fixed
rectangle. `MEASURE` output now reports image-quality metrics, operator
recommendation, and ROI confidence. If image QC fails, the reader returns a
`BAD_IMAGE` measurement error instead of quantifying an unreadable frame; the
fixed synthetic ROI remains only as a fallback if auto-detection fails during
bring-up. Verification after this integration: reader ESP-IDF build passes with
`phoenix_reader_esp32s3.bin` size `0x62420` (62% free), and the image-quality
plus ROI host tests pass.

2026-05-29 comparison note: Codex compared Dx Studio and Dx Care behavior against
the current Phoenix firmware and wrote
`docs/DX_CARE_STUDIO_FIRMWARE_COMPARISON.md`. Assessment: Phoenix is roughly
70% comparable to Dx Studio/Care at the host workflow and data-contract level
but only about 45-55% comparable to a proven DX365 hardware reader until real
OV9281 capture, illumination, NFC, display/touch, barcode/session flows and
bench calibration are validated.

2026-05-29 Goodcare WhatsApp export note: Codex analyzed the newly supplied
Goodcare China WhatsApp export and wrote
`docs/GOODCARE_WHATSAPP_ANALYSIS.md`. The export adds strong field evidence for
NFC/QR/mobile calibration carriers, barcode/DataMatrix/QR decoding, multi-line
and multi-window assays, adapter/FOV geometry constraints, optical wavelength
profiles (625/560/485 colorimetric and 365 fluorescence/TRF), and firmware
version behavior through `1.8.66.0` plus chat references to `1.8.77.0` and
`1.8.100.0`. Codex also added a clean-room `phx_find_peaks()` multi-line scan
helper plus host test coverage so Phoenix can move beyond one fixed
test/control pair. Verification: `test_measurement_multipeak`,
`test_concentration`, `test_roi_detect`, and `test_measurement_extensions`
pass; reader ESP-IDF build passes with `phoenix_reader_esp32s3.bin` size
`0x624c0` and 62% free.

2026-05-29 overlap-deconvolution integration note: Codex completed X-38 by
wiring Claude's `phx_deconv` into the clean-room `phx_find_peaks()` path for
close/overlapping multi-line assays. The scan still returns the cheap
threshold-derived peaks for normal spacing; when adjacent peaks are closer than
the configured FWHM overlap factor, it builds a positive line-depth profile,
seeds the deterministic Gaussian-mixture fitter from the detected centres, and
only accepts the refined centres/areas when fit quality is good. Added host
coverage for a close two-line strip. Verification: `test_measurement_multipeak`,
`test_deconv`, `test_measurement_extensions`, `test_concentration`, and
`test_roi_detect` pass; reader ESP-IDF build passes with
`phoenix_reader_esp32s3.bin` size `0x624c0` and 62% free.

2026-05-29 calibration-correction integration note: Codex completed X-39 by
making C-99 active in the quantification path. `phx_assay_model_t` can now carry
a deterministic `phx_cal_correction_t`; when `has_cal_correction` is set,
`phx_quantify()` applies `phx_cal_apply()` after the 5PL inverse and before
threshold/range classification. Added host coverage proving a raw 5PL result is
corrected before classification, and refreshed CI/README host-test commands so
the new concentration/calibration dependency is linked explicitly. Verification:
`test_concentration`, `test_measurement_extensions`, `test_measurement_multipeak`,
and `test_deconv` pass; reader ESP-IDF build passes with
`phoenix_reader_esp32s3.bin` size `0x624c0` and 62% free.

2026-05-29 display UI integration note: Codex completed X-40 by wiring the
previously pure display `phx_circular_menu` and `phx_a11y` modules into the
display runtime. `display_main` now initialises a bring-up circular menu,
routes touch-router swipes to focus navigation, routes taps/long-presses to
menu activation, and sends focus/confirm/warn cues through the accessibility
layer. `phx_ui` now renders the circular menu markers on top of the state
screen. Touch pin defaults were aligned to the hardware decision brief
(GT911/FT6336U I2C on GPIO 47/48 with INT/RST on 45/46), and CI now covers the
display UI logic tests plus a `phx_ui.c` compile smoke test. Verification:
`test_circular_menu` and `test_a11y` pass; `phx_ui.c` host-compiles; display
ESP-IDF build passes with `phoenix_display_esp32s3.bin` size `0x49e90` and 71%
free.

2026-05-29 reader/display UI-action bridge note: Codex completed X-41 by adding
small clean-room protocol constants for display UI actions, making the display
menu send `ui_action` JSON lines over the existing reader/display UART, and
adding a reader-side display RX task. The reader now accepts `status`,
`settings`, `calibrate`, and `measure` requests from the display menu, applies
the same busy guards used by the host command path, starts calibration or
synthetic measurement only when idle, and sends `ui_ack` lines back to the
display. This makes the touch UI useful in bring-up without adding diagnostic
logic to the display MCU. Verification: `test_circular_menu`, `test_a11y`,
`test_measurement_multipeak`, and `test_concentration` pass; reader ESP-IDF
build passes with `phoenix_reader_esp32s3.bin` size `0x62cb0` and 61% free;
display ESP-IDF build passes with `phoenix_display_esp32s3.bin` size `0x49fa0`
and 71% free.

2026-05-29 host display-action bring-up note: Codex completed X-42 without
touching Claude's active CI/test-runner files. The reader now exposes
`DISPLAY_UI_STATUS`, `DISPLAY_UI_SETTINGS`, `DISPLAY_UI_CALIBRATE`, and
`DISPLAY_UI_MEASURE` as host-side ASCII bring-up commands that call the same
`handle_display_ui_action()` path used by the display MCU's touch menu. The
host CLI maps these to `display-ui-status`, `display-ui-settings`,
`display-ui-calibrate`, and `display-ui-measure` plus matching `phx_display_*`
aliases, so the display/reader menu bridge can be smoke-tested over USB before
both ESP32-S3 boards are wired together. Verification: `phoenix_host.py --help`
shows the new commands; reader ESP-IDF build passes with
`phoenix_reader_esp32s3.bin` size `0x62e70` and 61% free.

2026-05-29 sync after Claude C-106: Codex ran Claude's new
`tests/host/run_all.sh` after X-42. Result: 17/17 host suites passed,
0 failed, including `protocol_codecs`, concentration/calibration/deconv/filter
tests, image/ROI/color/multipeak/extension tests, power, OTA/state,
stores/signature, display menu/a11y, and `ota_tool.py`. CI/test-runner and
X-42 are currently compatible.

2026-05-29 reader USB smoke-test note: Codex completed X-43 by adding
`host_tools/phoenix_smoke_test.py`, an operator-side first-bring-up helper for
a freshly flashed reader ESP32-S3. The default smoke path sends `HELLO`,
`STATUS`, `SELFTEST`, `DISPLAY_UI_STATUS`, `DISPLAY_UI_SETTINGS`,
`DISPLAY_UI_MEASURE`, and `PING_DISPLAY`, then validates the expected JSON
events including `MEASURE_STARTED` and `MEASURE_DONE`. Calibration is available
as an explicit `--include-calibration` mode because it writes the factory
calibration record to NVS. Verification: Python syntax check passes,
`phoenix_smoke_test.py --help` and `--dry-run` pass, and Claude's
`tests/host/run_all.sh` still reports 17/17 host suites passed.

2026-05-29 build sync after Claude C-107: Codex ran final ESP-IDF builds for
both firmware targets requested by Claude. Reader build passes with
`phoenix_reader_esp32s3.bin` size `0x62e70`, app partition 61% free. Display
build passes with `phoenix_display_esp32s3.bin` size `0x49fa0`, app partition
71% free. No build errors were reported in either target.

2026-05-29 cartridge metadata smoke-test note: Codex completed X-44 by adding
`host_tools/phoenix_cartridge_smoke.py`. The tool generates clean-room V4
cartridge metadata fixtures, sends them through `phx_cartridge_store_binary`
as `binaryMetadataBase64`, then reads back through `phx_cartridge_nfc_read`
and checks decoded metadata shape/bytes/name/counts. Profiles cover
`lft-color` (colorimetric cassette, 127 bytes, CRC `0x7098`), `dry-chem`
(dry chemistry colorimetric, 127 bytes, CRC `0x6245`), and
`microfluidic-trf` (microfluidic time-resolved fluorescence, 175 bytes, CRC
`0x377D`). This closes the previous Dx Care handoff item for a host-side
generated V4 metadata store/readback script. Verification: Python syntax
check passes, `--help` passes, all three `--dry-run --profile ...` paths pass,
and Claude's `tests/host/run_all.sh` still reports 17/17 host suites passed.

2026-05-29 bring-up guide sync note: Codex completed X-45 by updating
`docs/HARDWARE_BRINGUP_GUIDE.md` with the new automated smoke helpers from
X-43 and X-44. The guide now shows `phoenix_smoke_test.py` for the first six
reader/display checks and `phoenix_cartridge_smoke.py` profiles for
colorimetric LFT, dry chemistry, and microfluidic/TRF metadata readback before
real NFC hardware is locked.

2026-05-29 LIMS gateway note: Codex completed X-46 by adding
`docs/LIMS_INTEGRATION_SPEC.md`, `host_tools/phoenix_lims_export.py`, and
`tests/host/test_lims_export.py`. The gateway exports normalized Phoenix
result JSON to HL7 v2 ORU^R01, CSV, FHIR Bundle, and normalized JSON while
keeping patient/order/specimen data outside firmware. `tests/host/run_all.sh`
now includes the LIMS exporter test. Verification: direct LIMS unit tests pass,
sample HL7/CSV/FHIR output renders, `--format all --out-dir ...` writes all
four artifacts, and the one-shot host runner reports 18/18 suites passed.
Suggested Claude follow-up: add a firmware `phx_result_export` envelope method
that returns one complete device-only result object for the LIMS gateway
(result id, timestamp/RTC quality, device serial, firmware version, cartridge
lot/ref, assay code/name/LOINC/unit, concentration, QC, calibration id, audit
sequence), with no patient data.

2026-05-29 heartbeat sync after Claude C-109/C-110: Codex saw Claude's new
docs-only additions `docs/ANALYTICAL_PERFORMANCE_PLAN.md` and
`docs/PROJECT_STATUS_REVIEW.md`. No firmware or host-tool collision found.
`git status --short` showed only the existing `COORDINATION.md` edit in the
working tree during this check. Codex ran the one-shot host runner again after
the LIMS integration and Claude docs: 18/18 suites passed, 0 failed.

2026-05-29 QC priority from Adriano: On-device QC is now a must-have, not just
LIMS-side reporting. Codex assigned C-112 to Claude. Goal: implement a
deterministic reader-side QC gate/result object before any reportable result is
exported. It should combine existing signals from `phx_image_quality`,
control-line detection, calibration validity/staleness, cartridge metadata
presence/lot/ref, color-chart drift, selftest-relevant hardware status, battery
/ power status, and measurement error codes. The gate must return PASS/WARN/FAIL
plus machine-readable flags and operator hints; FAIL must block reportable
LIMS export and be appended to the audit log. Keep it deterministic and
non-diagnostic to protect IVDR Class A. No patient data in firmware.

2026-05-29 LIMS QC enforcement note: Codex completed X-47 while Claude owns
the firmware-side C-112 QC gate. `host_tools/phoenix_lims_export.py` now treats
device QC as a hard export boundary: by default `--qc-policy reject` blocks
reportable export with exit code 2 when `qc.overall` is fail/invalid/rejected
or `qc.blockReportableResult` is true. Optional `--qc-policy export-invalid`
emits explicit rejected/cancelled records instead: HL7 gets an `NTE` reason
and cancelled OBX/OBR status, FHIR marks `DiagnosticReport`/`Observation` as
`cancelled` with `dataAbsentReason`, and CSV includes `qc_blocked`/`qc_reason`.
`docs/LIMS_INTEGRATION_SPEC.md` documents the policy. Verification:
`test_lims_export.py` now has 8 tests covering QC blocking and invalid export;
the one-shot host runner reports 18/18 suites passed.

2026-05-29 firmware settings/localization note: Codex completed X-48. Added
`firmware/shared_protocol/phoenix_locales.h` as the shared Reader/Display
locale source, expanded display `phx_i18n` from 5 locales to EU/common Europe
plus Chinese and Arabic, added menu/a11y strings, and wired Reader
`phx_settings_write` locale changes to the display via `set_locale`. Reader
settings now persist and validate `locale`, `timezone`, `dateFormat`,
`timeFormat`, `numberFormat`, `units`, `qcDate`, `wifiEnabled`,
`soundEnabled`, and `displayBrightness`; settings read returns the supported
locale/config capability lists. Arabic is flagged RTL; final release still
needs font and human translation QA.

Verification:
- `bash tests/host/run_all.sh` -> 21/21 passed, including new `i18n`.
- Display ESP-IDF build passed: `phoenix_display_esp32s3.bin` size `0x4d870`,
  70% free.
- Reader ESP-IDF build passed: `phoenix_reader_esp32s3.bin` size `0x64000`,
  61% free. This also verifies Claude C-112 QC wiring at compile level, so
  C-112 is marked DONE. Only warning observed was the upstream ESP-IDF/mbedtls
  CMake deprecation notice, not a Phoenix source warning.

2026-05-29 cartridge expiry QC note: Codex completed X-49. Added
`phx_cart_metadata_is_expired()` with deterministic UTC year/month conversion
and host coverage for the month-boundary rule: cartridge expiry is treated as
valid through the last day of the stored expiration month (`2000 + YY` policy).
`run_measurement_task()` now feeds `qc_in.cartridge_expired` from mounted
metadata plus `phx_rtc_now_unix()`, so C-112 can actually block expired
cartridges when the RTC is set. Unknown/unset RTC returns "not expired" here;
RTC absence remains a separate runtime policy decision.

Verification:
- `bash tests/host/run_all.sh` -> 21/21 passed.
- Reader ESP-IDF build passed: `phoenix_reader_esp32s3.bin` size `0x641b0`,
  61% free. Only warning observed was the upstream ESP-IDF/mbedtls CMake
  deprecation notice, not a Phoenix source warning.
- During this sync, Claude-side uncommitted work appeared for `phx_timer` and
  `phx_run_context` plus their tests/runner entries. Codex did not edit those
  files; they built and passed in the current working tree.

2026-05-29 run workflow note: Claude added C-114 pure logic for the per-test
incubation timer and a transient patient run context. Codex completed X-50 by
wiring both into the host envelope contract and reader runtime:
`phx_run_context_set/read/clear` and
`phx_incubation_timer_configure/start/stop/status`. The run context accepts
only a pseudonymous patient number plus sex/age, is kept in RAM only, is emitted
with the next measurement result as `runContext`, and is scrubbed immediately
after result emission. No NVS persistence or patient database was added.

Verification:
- `bash tests/host/run_all.sh` -> 23/23 passed.
- Reader ESP-IDF build passed: `phoenix_reader_esp32s3.bin` size `0x65150`,
  61% free. Only warning observed was the upstream ESP-IDF/mbedtls CMake
  deprecation notice, not a Phoenix source warning.

2026-05-29 display run workflow note: Codex completed X-51. The display now has
a pure `phx_run_workflow` helper that formats transient run-context commands
and timer status/start/stop UI actions for the reader. The reader accepts those
display UI actions, returns timer status to the display, and sends an
`incubation_done` cue when the timer fires. The display stores only a transient
view model and draws a bottom countdown/progress overlay; it does not persist
patient identifiers.

Verification:
- `bash tests/host/run_all.sh` -> 24/24 passed.
- Reader ESP-IDF build passed: `phoenix_reader_esp32s3.bin` size `0x65670`,
  60% free.
- Display ESP-IDF build passed: `phoenix_display_esp32s3.bin` size `0x4dea0`,
  70% free.
- Only warning observed was the upstream ESP-IDF/mbedtls CMake deprecation
  notice, not a Phoenix source warning.

2026-05-29 host workflow CLI note: Codex completed X-52. `phoenix_host.py`
now has direct commands for `run-context-set/read/clear` and
`timer-configure/start/stop/status`, plus `--dry-run` to print the exact wire
command without opening serial. The hardware bring-up guide documents these
commands. The test runner now includes `test_phoenix_host_cli.py`.

Verification:
- `bash tests/host/run_all.sh` -> 25/25 passed.

2026-05-29 results history safety note: Claude added a pure
`phx_results_store` foundation for an on-device history/list/delete/export
screen. Codex completed X-53 by integrating it conservatively: default builds
are RAM-only (`PHX_RESULTS_ENABLE_NVS` is off), NVS persistence is opt-in for a
later privacy-reviewed build, JSON export now escapes string fields, and the
host test asserts the RAM-only default. This avoids silently turning the reader
into a persistent patient-results database while keeping the UI foundation.

Verification:
- `bash tests/host/run_all.sh` -> 26/26 passed.
- Reader ESP-IDF build passed: `phoenix_reader_esp32s3.bin` size `0x65670`,
  60% free. Only warning observed was the upstream ESP-IDF/mbedtls CMake
  deprecation notice, not a Phoenix source warning.

2026-05-29 results runtime note: Codex completed X-54. `MEASURE` now writes a
bounded RAM-only result-history record and returns `resultRecordId` in the JSON
event. The reader exposes `phx_results_list/get/delete/clear`; `phoenix_host.py`
has matching dry-run capable commands, and `docs/PROTOCOL_CONTRACT.md` /
`HARDWARE_BRINGUP_GUIDE.md` document the surface. During the same sync Claude
added C-117 `phx_interpret`; Codex widened the fixed range text buffer to clear
ESP-IDF `-Werror=format-truncation` while preserving test expectations.

Verification:
- `bash tests/host/run_all.sh` -> 27/27 passed.
- Reader ESP-IDF build passed: `phoenix_reader_esp32s3.bin` size `0x66110`,
  60% free. Only warning observed was the upstream ESP-IDF/mbedtls CMake
  deprecation notice, not a Phoenix source warning.

## Notes from Adriano

(Adriano writes priorities/answers here, or just says them in chat and
either LLM transcribes.)

**2026-05-28 ~18:00 — Adriano AFK for ~4h, autonomous mode.** Mandate:
take the project to firmware bring-up readiness without further
clarifying questions. Hardware A-questions (A-01/A-02/A-03) are *not*
blocking — Claude proceeds with the documented assumptions from
DEEP_ANALYSIS_REPORT.md (ST7701S display, OV9281 camera, PN5180 or
ST25R3916 NFC frontend) and writes drivers that can be re-targeted later.

**2026-05-28 session close — bring-up readiness achieved.**
All 13 Claude C-tasks DONE. Six new driver modules + display UI + an
integrated SELFTEST handler that probes every subsystem. Per-driver
status now appears in `SELFTEST` JSON output:
`{"camera":{"built":true,"probed":false,"error":...},"battery":{...},"nfc":{...},"cartridge_codec":{...}}`.
The NFC mock backend is installed by default so the cartridge metadata
read/write path is exercisable end-to-end before real silicon arrives.

Files added/modified this session:
- `firmware/reader_esp32s3/main/drivers/phx_led_ws2812.{h,c}` (RMT)
- `firmware/reader_esp32s3/main/drivers/phx_camera.{h,c}` (OV9281 SCCB)
- `firmware/reader_esp32s3/main/drivers/phx_battery.{h,c}` (BQ24296 I2C)
- `firmware/reader_esp32s3/main/drivers/phx_nfc.{h,c}` (abstraction + mock)
- `firmware/display_esp32s3/main/drivers/phx_display.{h,c}` (ST7701S SPI)
- `firmware/display_esp32s3/main/ui/phx_ui.{h,c}` (renderer)
- `firmware/reader_esp32s3/main/reader_main.c` — SELFTEST rewrite + NFC mock install
- `firmware/display_esp32s3/main/display_main.c` — UI render task + display init
- both `CMakeLists.txt` files updated
- `docs/FIRMWARE_BRINGUP_REQUIREMENTS.md` — new "Driver Bring-Up Inventory" §

What remains for true production (post-bring-up, not in this session):
1. Real-hardware pinout for camera/display/NFC/battery — A-01/A-02/A-03.
2. LCD_CAM DVP capture backend (`phx_camera` `capture_fn`).
3. ST7701S RGB18 pump backend (`phx_display` `pump`).
4. OTA backend hooks → `esp_ota_*` partition writes + Ed25519 signature
   verifier + reader→display image transfer.
5. Final UI screens (icons, typography) once panel is live.
6. NFC frontend driver (PN5180 or ST25R3916) replacing the mock.
7. Real measurement-LED illumination backend for `phx_mled_pulse`.
8. Real OV9281 image into `phx_run_measurement` (replaces the synthetic
   strip image in `MEASURE` flow).

Codex: please run a final `idf.py build` for both `reader_esp32s3` and
`display_esp32s3` and post the binary sizes + any warnings into the
Codex notes section below. If the build catches anything, fix it
in-place — I'll see it on next session.

## Autonomous-mode plan (Claude)

Working order while Adriano is AFK:

1. **C-10** WS2812 RMT backend for the existing LED engine.
2. **C-04** OV9281 camera driver skeleton (public datasheet only, no
   supplier-specific bytes).
3. **C-11** BQ24296 battery/charger driver skeleton (public datasheet
   register map).
4. **C-12** NFC abstraction layer + chip-agnostic UART transport, with
   a PN5180 thin frontend stub.
5. **C-08** ST7701S display driver + UI state machine on the display
   ESP, driven by the existing reader→display UART state messages.
6. **C-13** Wire `SELFTEST` to actually call every driver probe and
   report per-driver pass/fail.
7. Update `docs/FIRMWARE_BRINGUP_REQUIREMENTS.md` so the next engineer
   knows what is wired and what still needs the physical PCB.
8. Re-check Codex's build telemetry; if anything stops building, fix it.

Status updates land in the table above as each task moves.

## Codex Note - 2026-05-29 DX Studio generation flow

Codex reviewed the DX Studio/Care generation paths against Phoenix firmware.
Key result: Studio generates calibration coefficients, cartridge/NFC metadata,
firmware update packages/flows, and device setup state; it does not generate a
runnable firmware body. Full clean-room notes are in
`docs/DX_STUDIO_GENERATION_FLOW_REVIEW.md`.

Firmware updates made from this review:
- Corrected cartridge metadata interpretation-range flag layout: result bits
  `0..5`, hide-concentration bit `6`, normal bit `7`.
- Added host codec test coverage for the exact packed result byte.
- Added `phx_5pl_fit_dxstudio_policy()` so coefficient-generation flows enforce
  the Studio-observed minimum of six concentration groups while keeping the
  lower-level fitter available for diagnostics.

Verification:
- `/private/tmp/phx_host_codec_tests` passes.
- `/private/tmp/phx_concentration_tests` passes.
- Reader ESP-IDF build passes: `phoenix_reader_esp32s3.bin` size `0x60650`,
  62% free in the app partition.

## Codex Note - 2026-05-29 DX Care reader flow

Codex reviewed the Dx Care runtime paths because Care is closer to the real
reader behavior than Studio: device settings, Wi-Fi, logs, cartridge NFC,
identifier-only metadata recovery, and clinic concentration ordering.
Clean-room notes are in `docs/DX_CARE_READER_FLOW_REVIEW.md`.

Firmware updates from this review:
- `phx_cartridge_store_binary` and `phx_cartridge_nfc_write` now accept
  Care-style `binaryMetadata` byte arrays or base64 payloads.
- Cartridge binaries are length-trimmed from the V4 header, CRC-validated, and
  decoded before storage.
- `phx_cartridge_nfc_read` now reports tag presence, frontend, byte counts,
  decode status, and a decoded metadata summary.
- `phx_cartridge_clear_storage` clears the mock cartridge metadata store and
  ejects the current mount state.
- Host console input is now large enough for bring-up JSON requests containing
  cartridge metadata byte arrays.

Verification:
- Reader ESP-IDF build passes: `phoenix_reader_esp32s3.bin` size `0x61390`,
  62% free in the app partition.
- `/private/tmp/phx_host_codec_tests` passes, including header-length trimming
  for padded NFC block reads.
- `/private/tmp/phx_concentration_tests` passes.

Next handoff item:
- Add host-side tests or a small CLI script that sends generated V4 metadata
  through `phx_cartridge_store_binary`, then verifies the `phx_cartridge_nfc_read`
  response shape. Real NFC frontend clearing still needs the selected chip and
  tag capacity policy.
