# Phoenix Reader — Technical Documentation Master Index

**Regulation:** EU 2017/746 (IVDR) Annex II + Annex III.
**Status:** Index / TOC. Each line links to the source artefact.

The Notified Body expects technical documentation organised per
Annex II §1–§9 and Annex III §1–§7. This index maps Phoenix
artefacts to the IVDR section structure.

---

## Annex II — Technical Documentation

### §1 Device description and specification

| Required | Phoenix artefact |
|---|---|
| Product designation | `HARDWARE_SPECIFICATION.md` §1 |
| Intended purpose | `OPERATOR_IFU_TEMPLATE.md` §1 + `IVDR_RISK_FILE.md` §2 |
| User profile | `IVDR_USABILITY.md` §1 |
| Specimens | per cartridge file |
| Components / variants | `HARDWARE_SPECIFICATION.md` §2 |
| Description of operation | `IVDR_SOFTWARE_ARCHITECTURE.md` §1 |
| Classification rationale | `IVDR_RISK_FILE.md` §3 |
| Novel features statement | `CLEAN_ROOM_DEFENSE_BINDER.md` §4 |
| Accessories | TBD per device variant |
| Previous similar device generations | not applicable (Phoenix is new build) |

### §2 Information to be supplied by the manufacturer

| Required | Phoenix artefact |
|---|---|
| Labels | `OPERATOR_IFU_TEMPLATE.md` §3 |
| Instructions for use | `OPERATOR_IFU_TEMPLATE.md` |

### §3 Design and manufacturing information

| Required | Phoenix artefact |
|---|---|
| Design stages | `IVDR_SOFTWARE_LIFECYCLE.md` §2 |
| Manufacturing process | `MANUFACTURING_TEST.md` + ISO 13485 QMS (external) |
| Suppliers + critical subcontractors | hardware BOM (TBD) |
| Sites of manufacturing | per CM contract |

### §4 General safety and performance requirements (GSPR)

| Required | Phoenix artefact |
|---|---|
| GSPR conformity demonstration | `IVDR_GSPR_CHECKLIST.md` |

### §5 Benefit-risk analysis and risk management

| Required | Phoenix artefact |
|---|---|
| Risk management documents per ISO 14971 | `IVDR_RISK_FILE.md` |

### §6 Product verification + validation

| Required | Phoenix artefact |
|---|---|
| Pre-clinical, including analytical performance | `IVDR_SOFTWARE_VALIDATION_PLAN.md` §3 |
| Biocompatibility | external lab report (TBD) |
| Electrical safety + EMC | external test report (TBD) |
| Software verification + validation | `IVDR_SOFTWARE_VALIDATION_PLAN.md` |
| Cybersecurity | `IVDR_CYBERSECURITY.md` |
| Usability | `IVDR_USABILITY.md` |
| Stability + transport | TBD |
| Performance evaluation report | `CLINICAL_STUDY_PROTOCOL.md` (per assay) |

### §7 Other information

Sample IFU, marketing materials, certificates — collected at the
project level.

---

## Annex III — Technical Documentation on Post-Market Surveillance

### §1 Post-market surveillance plan

| Required | Phoenix artefact |
|---|---|
| PMS plan | `IVDR_POST_MARKET_SURVEILLANCE.md` |

### §2 Periodic Safety Update Report (PSUR)

| Required | Phoenix artefact |
|---|---|
| PSUR template | `IVDR_PSUR_TEMPLATE.md` (TBD) |

### §3 Post-market performance follow-up (PMPF)

| Required | Phoenix artefact |
|---|---|
| PMPF plan | within PMS plan §4 |

### §4 Trend reporting (Article 83)

| Required | Phoenix artefact |
|---|---|
| Trend report procedure | within `IVDR_VIGILANCE.md` |

### §5 Vigilance system

| Required | Phoenix artefact |
|---|---|
| Vigilance procedure | `IVDR_VIGILANCE.md` |

### §6 FSCA (Field Safety Corrective Action)

| Required | Phoenix artefact |
|---|---|
| FSCA procedure | within `IVDR_VIGILANCE.md` §3 |

### §7 EUDAMED registration

| Required | Phoenix artefact |
|---|---|
| UDI / EUDAMED plan | `IVDR_UDI_EUDAMED_PLAN.md` |

---

## Companion Documentation

These artefacts are not part of the formal Annex II / III submission
but are produced and maintained by the Phoenix project.

| Artefact | Purpose |
|---|---|
| `CLEAN_ROOM_RULES.md` | Binding development rules |
| `CLEAN_ROOM_DEFENSE_BINDER.md` | IP defensibility evidence |
| `COORDINATION.md` | Two-LLM + human coordination trail |
| `PROTOCOL_CONTRACT.md` | Wire protocol contract |
| `CARTRIDGE_METADATA_SPEC.md` | Cartridge data layout |
| `OTA_FLOW_SPEC.md` | Update flow + state diagram |
| `LED_EFFECT_SPEC.md` | Status indication taxonomy |
| `CALIBRATION_SPEC.md` | Optical calibration math |
| `DEVICE_API_RECONSTRUCTION.md` | Original API surface analysis |
| `FIRMWARE_BRINGUP_REQUIREMENTS.md` | Hardware bring-up checklist |
| `HANDOFF_TO_CODEX.md` / `HANDOFF_FROM_CODEX.md` | Collaboration evidence |
| `SBOM.md` | Software bill of materials |
| `HARDWARE_SPECIFICATION.md` | Hardware spec |
| `MANUFACTURING_TEST.md` | EOL production test |
| `SERVICE_MANUAL.md` | Field service procedure |

---

## Submission Bundle

For Notified Body submission, package the following in this order:

1. Cover letter + applicant declaration
2. Annex II §1 → `HARDWARE_SPECIFICATION.md` + `OPERATOR_IFU_TEMPLATE.md` + `IVDR_RISK_FILE.md`
3. Annex II §2 → `OPERATOR_IFU_TEMPLATE.md`
4. Annex II §3 → `IVDR_SOFTWARE_LIFECYCLE.md` + `MANUFACTURING_TEST.md`
5. Annex II §4 → `IVDR_GSPR_CHECKLIST.md`
6. Annex II §5 → `IVDR_RISK_FILE.md`
7. Annex II §6 → `IVDR_SOFTWARE_VALIDATION_PLAN.md` + `IVDR_CYBERSECURITY.md` + `IVDR_USABILITY.md` + `CLINICAL_STUDY_PROTOCOL.md` + external test reports
8. Annex II §7 → marketing + certificates
9. Annex III → `IVDR_POST_MARKET_SURVEILLANCE.md` + `IVDR_VIGILANCE.md` + `IVDR_UDI_EUDAMED_PLAN.md`
10. SBOM + Defense binder as appendices
