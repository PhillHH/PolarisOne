# Phoenix Reader — General Safety & Performance Requirements (GSPR) Checklist

**Regulation:** EU 2017/746 (IVDR) Annex I.
**Status:** Template — populate compliance evidence per device variant.

## Chapter I — General Requirements

| GSPR | Requirement | Phoenix evidence | Status |
|---|---|---|---|
| 1 | Risk-benefit acceptable | `IVDR_RISK_FILE.md` §6 | template |
| 2 | Risks reduced as far as possible | RCM in risk file | template |
| 3 | Risk management throughout lifecycle | `IVDR_SOFTWARE_LIFECYCLE.md` | template |
| 4 | Performance characteristics preserved | `IVDR_SOFTWARE_VALIDATION_PLAN.md` | template |
| 5 | Performance characteristics not adversely affected by transport/storage | stability study (TBD) | open |
| 6 | Benefit-risk ratio remains acceptable in normal conditions | UE file + PMS plan | template |
| 7 | Operating life claims justified | reliability test plan (TBD) | open |
| 8 | Risks of single-fault conditions controlled | risk file H-03, H-07 | template |

## Chapter II — Requirements for Design + Manufacturing

### 2.1 Performance, design and manufacturing

| GSPR | Requirement | Phoenix evidence |
|---|---|---|
| 9.1 | Analytical performance per intended use | `CLINICAL_STUDY_PROTOCOL.md` §4 |
| 9.2 | Clinical performance per intended use | `CLINICAL_STUDY_PROTOCOL.md` §4 |
| 9.3 | Performance characteristics linked to intended user / use environment | `IVDR_USABILITY.md` §2 |
| 9.4 | Performance verification methods documented | `IVDR_SOFTWARE_VALIDATION_PLAN.md` §3 |

### 2.2 Chemical, physical and biological properties

| GSPR | Requirement | Phoenix evidence |
|---|---|---|
| 10.1 | Compatibility of materials | hardware material BOM (TBD) |
| 10.2 | Toxic substances minimised | RoHS / REACH declaration (TBD) |
| 10.3 | Cross-contamination | enclosed cartridge sample path |
| 10.4 | Biological safety of biocompatible materials | ISO 10993 file (TBD) |

### 2.3 Infection and microbial contamination

| GSPR | Requirement | Phoenix evidence |
|---|---|---|
| 11 | Risk to patients, users, third parties from infection minimised | enclosed disposable cartridge + cleaning procedure |
| 11.1 | Reusable reader cleanable per IFU | `OPERATOR_IFU_TEMPLATE.md` §7 |
| 11.2 | Single-use cartridges disposable per biohazard regs | IFU §11 |

### 2.4 Devices incorporating substances

Not applicable — Phoenix Reader is not a device that incorporates a
medicinal substance.

### 2.5 Devices incorporating materials of biological origin

Not applicable — reader hardware. Cartridge files cover this per
cartridge.

### 2.6 Construction of devices and interaction with their environment

| GSPR | Requirement | Phoenix evidence |
|---|---|---|
| 14.1 | Compatibility with intended environment | `HARDWARE_SPECIFICATION.md` §7 |
| 14.2 | Risk of accidental damage during use | mechanical FAI (TBD) |
| 14.3 | Risk from EMI to other equipment | EMC test plan (TBD) |
| 14.4 | Devices with measuring function: accuracy traceable | calibration store + factory cal |
| 14.5 | Risk from radiation | LED safety per IEC 62471 (TBD for UV channel) |
| 14.6 | Device + accessories combination | accessory list per IFU |

### 2.7 Devices with diagnostic / measuring function

| GSPR | Requirement | Phoenix evidence |
|---|---|---|
| 15.1 | Measurement performance per claims | `CLINICAL_STUDY_PROTOCOL.md` §4 |
| 15.2 | Errors documented | error envelope codes per `PROTOCOL_CONTRACT.md` |
| 15.3 | Result presentation unambiguous | `IVDR_USABILITY.md` §5.1 |

### 2.8 Protection against radiation, electrical hazards, mechanical hazards

| GSPR | Requirement | Phoenix evidence |
|---|---|---|
| 16 | Protection against electric shock | LDO + battery protection circuit |
| 17.1 | Mechanical risks | drop / vibration test (TBD) |
| 17.2 | Heat / temperature | thermal monitoring via BQ24296 NTC |
| 17.3 | Vibration / noise | not applicable |
| 17.4 | Energy supply | battery charger BQ24296 + cell PCM |

### 2.9 Active devices

| GSPR | Requirement | Phoenix evidence |
|---|---|---|
| 18.1 | Programmable systems IEC 62304 + ISO 14971 | this documentation set |
| 18.2 | Operating life | TBD |
| 18.3 | Battery indication | low-battery audit + UI warning |
| 18.4 | Single fault conditions | risk file H-03 / H-07 |
| 18.5 | Alarm systems | IEC 60601-1-8 (TBD) |
| 18.6 | Connection to information systems | `phx_cloud` MQTT + TLS |
| 18.7 | Reliability of measuring function | calibration + QC cartridge run |
| 18.8 | Cybersecurity | `IVDR_CYBERSECURITY.md` |

## Chapter III — Information Supplied with the Device

| GSPR | Requirement | Phoenix evidence |
|---|---|---|
| 20.1 | Labels in official language(s) | `IVDR_USABILITY.md` §5.4 + `phx_i18n` |
| 20.2 | Symbols per ISO 15223-1 | `OPERATOR_IFU_TEMPLATE.md` §3 |
| 20.3 | UDI present | barcode/QR + plain text |
| 20.4 | Instructions for use | `OPERATOR_IFU_TEMPLATE.md` |
| 20.4.1 | Manufacturer + authorized rep contact | IFU §12 |
| 20.4.2 | Intended use | IFU §1 |
| 20.4.3 | Intended user | IFU §2 |
| 20.4.4 | Performance characteristics | IFU + cartridge data sheet |
| 20.4.5 | Contraindications + warnings | per cartridge IFU |
| 20.4.6 | Installation + maintenance | IFU §4 + §6 |
| 20.4.7 | Operating instructions | IFU §5 |
| 20.4.8 | Disposal | IFU §11 |

## Compliance Summary

| Chapter | Items addressed | Items open |
|---|---|---|
| I — General | 5 | 3 |
| II.1 — Performance | 4 | 0 |
| II.2 — Materials | 1 | 3 |
| II.3 — Infection | 2 | 0 |
| II.6 — Construction | 4 | 2 |
| II.7 — Measuring function | 3 | 0 |
| II.8 — Protection | 4 | 2 |
| II.9 — Active devices | 7 | 1 |
| III — Information | 8 | 0 |

## Notes

- Open items track hardware decisions (A-01 / A-02 / A-03) and
  external test reports (EMC, biocompatibility, drop, stability).
- Phoenix continuously updates this checklist as evidence becomes
  available.
- This checklist is the IVDR Notified Body's primary gating document.
