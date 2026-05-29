# Phoenix Reader — Software Validation Plan & Report

**Standard:** IEC 62304:2006 §5.6 + ISO 14971 risk verification.
**Status:** Template / skeleton.

## 1. Purpose

This plan defines how Phoenix verifies and validates that the firmware
fulfils the software requirements (`docs/PROTOCOL_CONTRACT.md`,
`docs/CALIBRATION_SPEC.md`, `docs/OTA_FLOW_SPEC.md`,
`docs/CARTRIDGE_METADATA_SPEC.md`, `docs/LED_EFFECT_SPEC.md`,
`docs/FIRMWARE_BRINGUP_REQUIREMENTS.md`) and the risk-control measures
in `docs/IVDR_RISK_FILE.md`.

## 2. Validation Levels

| Level | Scope | Owner | Standard |
|---|---|---|---|
| Unit | Per-function within a module | Author + reviewer | IEC 62304 §5.5 |
| Integration | Module-to-module + envelope round trip | Both LLMs + CM | IEC 62304 §5.6 |
| System | Full reader + display + cartridge + cloud | Phoenix engineering | IEC 62304 §5.7 |
| Validation | Against intended use in clinical setting | Sponsor + clinical sites | ISO 14155, IVDR Annex XIII |

## 3. Test Plan per Software Item

### 3.1 Class C items

**Measurement pipeline + concentration math**
- Unit: `tests/host/test_concentration.c` — 5PL round trip, classification, edge cases.
- Integration: synthetic image → `phx_run_measurement` → `phx_quantify`.
- System: hardware-in-the-loop on QC cartridges (TBD post HW bring-up).
- Acceptance: round-trip CV ≤ 1%, classification matches expected codes.

**Color chart calibration**
- Unit: `tests/host/test_color_chart.c` — direct solve, image extract, singular rejection.
- System: 10 calibration adapters, residual RMS ≤ 4.0 (8-bit), drift over 30 days.

**Cartridge metadata codec**
- Unit: `tests/host/test_protocol_codecs.c` — V4 encode/decode + CRC.
- System: write to NFC tag + read back via mock + real frontend (post A-03).

**Kinetic LFT**
- Unit: `tests/host/test_measurement_extensions.c` — plateau detection, control dropout.

**TRF + dry chemistry**
- Unit: `tests/host/test_measurement_extensions.c` — saturation flag, two-stage flow.

**Signature verification**
- Unit: `tests/host/test_ota.c` + `test_ota_tool.py` — happy path + tampered signature.
- System: end-to-end signed package, host tool → device.

### 3.2 Class B items

**Protocol envelope + JSON escape**
- Unit: `tests/host/test_protocol_codecs.c` — parse, escape, error format.

**OTA state machine**
- Unit: `tests/host/test_ota.c` — 6 scenarios (happy / downgrade / wrong product / low battery / reboot timeout / SHA mismatch).
- System: physical OTA cycle with reboot recovery.

**Audit log + RTC**
- Unit: round-trip append + read.
- System: power loss during write recovery test.

**Calibration store**
- Unit: pack/unpack/CRC test (TBD).
- System: NVS partition power-loss test.

**Camera + display + battery + NFC drivers**
- Unit: register R/W simulation (TBD).
- System: hardware probe in `phx_factory` step 2/3/10.

### 3.3 Class A items

Class A items (settings, LED engine effects, BLE provisioning,
i18n, cloud transport, progress streaming, logs export) are
verified by:
- Build pass + grep static checks (no banned strings).
- Smoke test in `phx_factory`.

## 4. Risk-Coverage Matrix

Each hazard from `IVDR_RISK_FILE.md` maps to verification artefacts:

| Hazard | Verification |
|---|---|
| H-01 incorrect concentration | `test_concentration.c` round trip + clinical study |
| H-02 wrong patient | UI workflow + audit log presence |
| H-03 corrupted firmware boot | OTA verify test + signed manifest end-to-end |
| H-04 cartridge mis-detection | CRC + version check in `test_protocol_codecs.c` |
| H-05 expired cartridge | metadata expiration check (TODO integration test) |
| H-06 cross-contamination | mechanical, not software |
| H-07 battery thermal | BQ24296 thermal regulation reg + bench monitoring |
| H-08 RF interference | EMC test report (external) |
| H-09 data loss | NVS power-loss test |
| H-10 unauthorized firmware | ECDSA verify test + secure boot |

## 5. Tools

- Host tests: clang/gcc, CI matrix on Linux.
- Firmware builds: ESP-IDF v5.1+ in containerized CI.
- Static analysis: clang-tidy (planned), cppcheck.
- Coverage: gcov for host tests.
- Forced fault injection: backend mocks (already in test_ota.c).

## 6. Validation Report (to be completed at release)

| Item | Pass | Fail | Notes |
|---|---|---|---|
| Unit tests | TBD | 0 | run CI workflow |
| Integration tests | TBD | TBD | post hardware |
| System tests | TBD | TBD | post hardware |
| Clinical performance | TBD | TBD | per assay |
| Risk-control verification | TBD | TBD | per hazard |

## 7. Deviations + Waivers

Any failed verification result requires:
- Documented root-cause analysis.
- Risk re-assessment per ISO 14971.
- Either a fix + re-test or a documented residual-risk acceptance with
  sponsor sign-off.

## 8. Release Criteria

Phoenix firmware version X.Y.Z may be released for clinical use only
when:
- All Class C unit + integration tests pass.
- All hazard controls verified.
- Clinical performance study report signed.
- Notified body file accepted.
- Production process qualification complete.

## 9. Open items

- [ ] Hardware-in-the-loop test fixture
- [ ] Clinical site selection
- [ ] Notified body submission strategy
- [ ] Coverage thresholds per safety class
