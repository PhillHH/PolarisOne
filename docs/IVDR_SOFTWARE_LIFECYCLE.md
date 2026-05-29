# Phoenix IVD Reader — Software Lifecycle Plan

**Standard:** IEC 62304:2006 + Amd.1:2015 (Medical device software life cycle).
**Status:** Template / skeleton.

## 1. Software Safety Classification

| Component | Class | Rationale |
|---|---|---|
| Reader firmware (measurement path) | **C** | Result drives clinical decision |
| Reader firmware (UI / settings) | B | Operator interaction; non-direct clinical impact |
| Display firmware | B | Renders results; data integrity matters |
| Host-side host_tool.py | A | Lab bring-up tool, not clinical |
| Cloud MQTT publish path | B | Data transport; integrity required |

## 2. Lifecycle Phases (per IEC 62304)

| Phase | Phoenix artefact |
|---|---|
| 5.1 Software development planning | This document |
| 5.2 Software requirements analysis | `docs/PROTOCOL_CONTRACT.md`, `docs/CARTRIDGE_METADATA_SPEC.md`, `docs/CALIBRATION_SPEC.md` |
| 5.3 Software architectural design | `docs/FIRMWARE_BRINGUP_REQUIREMENTS.md`, header files |
| 5.4 Software detailed design | Per-module headers + implementation comments |
| 5.5 Software unit implementation | C source files |
| 5.6 Software integration testing | `tests/host/*`, ESP-IDF build verification |
| 5.7 Software system testing | Pending: hardware-in-the-loop test suite |
| 5.8 Software release | Pending: release plan |

## 3. Configuration Management

- Version control: Git repository at `/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE`.
- Branching strategy: `main` ↔ `release/x.y.z` ↔ `feature/*`.
- Build identity: each firmware image carries the protocol version
  `PHX_PROTO_VERSION` and the ESP-IDF build-time string.
- All changes audited via Git commit messages + `COORDINATION.md`
  status table.

## 4. Problem Resolution Process

- Field issues filed via `phx_audit_log` `PHX_AUDIT_FAULT` events,
  exported through `phx_logs_export` and uploaded to manufacturer's
  PRRC system.
- Defect tracking: GitHub Issues (or equivalent) with severity tags
  matching IEC 62304 Annex A.

## 5. Risk Management Integration

Software hazards from `docs/IVDR_RISK_FILE.md` map to:
- H-01 (incorrect concentration) → measurement pipeline + calibration store + audit
- H-03 (corrupted firmware) → OTA signature verification (`phx_sig_verify`) + dual-bank partition
- H-09 (loss of clinical data) → NVS triple-backup + cloud export

## 6. Verification and Validation Strategy

- **Unit / module:** Host C tests under `tests/host/` invoked from CI.
- **Integration:** ESP-IDF builds for reader + display in CI.
- **System:** Hardware-in-the-loop fixture exercising SELFTEST,
  calibration, measurement on reference cartridges (pending HW).
- **Clinical performance:** Separate protocol per
  `docs/CLINICAL_STUDY_PROTOCOL.md`.

## 7. Open Items

- [ ] Define exact CI pipeline (GitHub Actions / GitLab CI).
- [ ] Define release-criteria checklist (all tests pass, all hazards
      controlled, security scan clean).
- [ ] Define SOUP (Software of Unknown Provenance) inventory:
      ESP-IDF, mbedTLS, FreeRTOS, NimBLE, mqtt-client.
- [ ] Define SBOM generation step in build.
