# Phoenix Reader — Investor Data Room Index

**Status:** Master index of artifacts available for prospective
investors + their advisors.
**Access:** Per NDA + role-based folders.
**Last updated:** 2026-05-29.

---

## How to navigate this data room

1. Start with `docs/INVESTOR_ONE_PAGER.md` for the 5-minute summary.
2. For technical due-diligence, read `docs/PROJECT_HANDOVER.md`.
3. For regulatory due-diligence, read `docs/IVDR_TECHNICAL_DOC_INDEX.md`.
4. For IP due-diligence, read `docs/CLEAN_ROOM_DEFENSE_BINDER.md` and
   `docs/PATENT_FTO_TEMPLATE.md`.
5. For ESG / data-protection, read `docs/GDPR_DPIA.md`.
6. For commercial readiness, read `docs/MANUFACTURING_TEST.md` +
   `docs/SUPPLIER_QUALIFICATION.md`.

---

## 1. Executive

| Artifact | Purpose |
|---|---|
| `docs/INVESTOR_ONE_PAGER.md` | 5-minute summary |
| `docs/PROJECT_HANDOVER.md` | Engineering "what is built" snapshot |
| `README.md` | Repository overview |
| `COORDINATION.md` | Real-time status table for all work |

## 2. Product + Technology

| Artifact | Purpose |
|---|---|
| `docs/HARDWARE_SPECIFICATION.md` | Hardware BOM + pinout |
| `docs/FIRMWARE_BRINGUP_REQUIREMENTS.md` | Firmware status + bring-up plan |
| `docs/PROTOCOL_CONTRACT.md` | Wire protocol |
| `docs/CARTRIDGE_METADATA_SPEC.md` | Cartridge data layout |
| `docs/OTA_FLOW_SPEC.md` | Update flow |
| `docs/CALIBRATION_SPEC.md` | Optical calibration |
| `docs/LED_EFFECT_SPEC.md` | Indication taxonomy |
| `docs/DEVICE_API_RECONSTRUCTION.md` | API surface analysis |
| `firmware/` tree | Source code |
| `tests/host/` | Verification suites |
| `.github/workflows/ci.yml` | Continuous integration |

## 3. Regulatory (IVDR + ISO + IEC)

| Artifact | Purpose |
|---|---|
| `docs/IVDR_TECHNICAL_DOC_INDEX.md` | Master TOC |
| `docs/IVDR_GSPR_CHECKLIST.md` | Annex I conformity |
| `docs/IVDR_RISK_FILE.md` | ISO 14971 risk management |
| `docs/IVDR_SOFTWARE_LIFECYCLE.md` | IEC 62304 |
| `docs/IVDR_SOFTWARE_ARCHITECTURE.md` | Software item classification |
| `docs/IVDR_SOFTWARE_VALIDATION_PLAN.md` | Verification + Risk coverage |
| `docs/IVDR_CYBERSECURITY.md` | IMDRF/N60 + IEC 81001-5-1 |
| `docs/IVDR_USABILITY.md` | IEC 62366-1 |
| `docs/IVDR_POST_MARKET_SURVEILLANCE.md` | PMS + PMPF |
| `docs/IVDR_PSUR_TEMPLATE.md` | PSUR per reporting period |
| `docs/IVDR_VIGILANCE.md` | Vigilance + FSCA |
| `docs/IVDR_DISTRIBUTOR_OBLIGATIONS.md` | Article 14 dual-role |
| `docs/IVDR_UDI_EUDAMED_PLAN.md` | UDI assignment + EUDAMED |
| `docs/IVDR_PRRC_ROLE.md` | Article 15 PRRC |
| `docs/IVDR_AUTHORIZED_REP.md` | Article 11 AR |
| `docs/IVDR_DOC_TEMPLATE.md` | EU Declaration of Conformity |
| `docs/QMS_ISO_13485_SUMMARY.md` | Quality Management System |
| `docs/CLINICAL_STUDY_PROTOCOL.md` | Annex XIII clinical study |
| `docs/STABILITY_STUDY_PROTOCOL.md` | Cartridge stability per CLSI EP25 |
| `docs/OPERATOR_IFU_TEMPLATE.md` | Annex I §20 IFU |
| `docs/SERVICE_MANUAL.md` | Field-service procedure |
| `docs/MANUFACTURING_TEST.md` | End-of-line test |
| `docs/GDPR_DPIA.md` | Data protection impact assessment |

## 4. Intellectual Property

| Artifact | Purpose |
|---|---|
| `docs/CLEAN_ROOM_RULES.md` | Binding rules |
| `docs/CLEAN_ROOM_DEFENSE_BINDER.md` | Defense evidence |
| `docs/PATENT_FTO_TEMPLATE.md` | Freedom-to-operate framework |
| `docs/DEFENSE_MEMORANDUM_FOR_COUNSEL.md` | Counsel briefing |

## 5. Operations + Manufacturing

| Artifact | Purpose |
|---|---|
| `docs/MANUFACTURING_TEST.md` | EOL procedure |
| `docs/SUPPLIER_QUALIFICATION.md` | ISO 13485 §7.4 |
| `docs/SERVICE_MANUAL.md` | Field service |
| `docs/HARDWARE_SPECIFICATION.md` §8 | Cost tiering |

## 6. Software Supply Chain

| Artifact | Purpose |
|---|---|
| `docs/SBOM.md` | Software bill of materials |
| `LICENSES.md` (repo root) | Attribution per OSS license |
| `.github/workflows/ci.yml` job "clean-room-grep" | Continuous compliance |
| `.github/workflows/ci.yml` job "sbom" | Continuous SBOM generation |

## 7. Team + Governance

| Artifact | Purpose |
|---|---|
| `docs/IVDR_PRRC_ROLE.md` | Regulatory accountability |
| `docs/QMS_ISO_13485_SUMMARY.md` §4 | Roles + responsibilities |

## 8. Financials (not in this repository)

The financial model, cap table, and investor agreements are
maintained outside of this technical repository in the
investor-confidential drive. Index entries:

| Artifact (external) | Description |
|---|---|
| `phoenix_5yr_financial_model.xlsx` | Forecast, cost of goods, OpEx |
| `phoenix_cap_table.xlsx` | Ownership + dilution scenarios |
| `phoenix_investor_data_room/legal/` | Corporate documents |

## 9. Open dispute disclosures

Per fiduciary disclosure: ongoing legal disputes are summarized in
`docs/DEFENSE_MEMORANDUM_FOR_COUNSEL.md` §2 (privileged) and are
disclosed to qualified investors under separate counsel-mediated
arrangement.

## 10. Access management

| Role | Folder access |
|---|---|
| Engineer / CTO due-diligence | §1, §2, §3 (read-only) |
| Regulatory due-diligence | §1, §3, §8 (subset) |
| IP / Legal due-diligence | §1, §4, §9 (counsel-mediated) |
| Lead investor | All §1–§9 |
| Co-investor | §1–§7 |

## 11. Updates

This index is updated whenever a new artifact is added to the
repository. Date stamps in each artifact's metadata reflect the
last meaningful update.
