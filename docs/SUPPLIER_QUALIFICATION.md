# Phoenix Reader — Supplier Qualification Checklist

**Standard:** ISO 13485:2016 §7.4 (Purchasing).
**Status:** Template — instantiate per supplier.

## 1. Purpose

Phoenix ensures that purchased products and services that affect
device safety or performance comply with applicable specifications.
This procedure documents how suppliers are evaluated, selected,
monitored, and re-evaluated.

## 2. Scope

Applies to all suppliers providing:

| Category | Examples |
|---|---|
| Critical components | ESP32-S3, OV9281, ST7701S, BQ24296, NFC frontend, battery cell |
| Critical materials | PCB substrate, plastic enclosure, optical glass |
| Critical services | Contract manufacturing, sterilization, EMC test, clinical CRO |
| Software components | SOUP per `LICENSES.md` |
| Calibration equipment | Reference standards, color charts |

Excluded: office supplies, generic IT, non-product-impacting services.

## 3. Supplier Classification

| Class | Definition | Qualification depth |
|---|---|---|
| A | Critical: failure could compromise device safety or performance | Full audit + agreement + change-notification clause |
| B | Important: failure causes production delay but not safety risk | Documented evaluation + quality agreement |
| C | Standard: commodity / interchangeable | Catalog purchase only |

## 4. Initial Qualification — Class A Suppliers

| # | Requirement | Status | Evidence |
|---|---|---|---|
| 1 | ISO 9001 or ISO 13485 certification | y/n | certificate copy |
| 2 | Quality manual + relevant SOPs | y/n | on file |
| 3 | Manufacturing site audit (on-site or remote) | y/n | audit report |
| 4 | Sample qualification — incoming inspection | pass/fail | inspection report |
| 5 | Product specifications agreed (drawings + tolerances) | y/n | spec document |
| 6 | Quality Agreement signed | y/n | agreement |
| 7 | Change-notification clause | y/n | within agreement |
| 8 | Conflict materials declaration (3TG) | y/n | declaration |
| 9 | RoHS / REACH compliance | y/n | declaration |
| 10 | Cybersecurity questionnaire (for software/firmware components) | y/n | filled |
| 11 | Trade-compliance + sanctions screening | y/n | screening report |
| 12 | Insurance certificate (product liability) | y/n | certificate |
| 13 | Right-to-audit clause | y/n | within agreement |
| 14 | Sub-supplier control | y/n | listed in agreement |
| 15 | Subscription to security advisories (chip vendors) | y/n | confirmation |

Pass criterion: all 15 must be "y" for Class A suppliers before
production purchase.

## 5. Quality Agreement Content (minimum)

| Clause | Description |
|---|---|
| Scope | Components/services covered |
| Specifications | Product specifications by part number |
| Quality requirements | Defect rate thresholds, AQL |
| Inspection + acceptance | At Phoenix incoming + supplier outgoing |
| Non-conformance handling | Notification + corrective action |
| Change notification | ≥ 90 days for material / process / location changes |
| Records retention | ≥ 10 years (Class B/C devices) |
| Right to audit | Phoenix + Notified Body |
| Confidentiality | NDA terms |
| Termination | Conditions + transition period |
| Sub-supplier control | Cascade requirements |
| Cybersecurity (software suppliers) | Vulnerability disclosure + patch SLAs |
| Liability | Insurance + indemnification |

## 6. Ongoing Monitoring

| KPI | Frequency | Target |
|---|---|---|
| Incoming-inspection defect rate | per lot | ≤ 0.5% |
| Late delivery rate | monthly | ≤ 5% |
| Non-conformance count | quarterly | trend down |
| Quality agreement compliance | annual review | 100% |
| CVE response time (software) | per incident | ≤ supplier SLA |

## 7. Re-qualification

| Trigger | Action |
|---|---|
| Annual | Documented review |
| Major non-conformance | Immediate audit |
| Process / location change | Re-audit + sample re-qualification |
| Ownership change | Risk assessment + agreement reaffirmation |
| Performance below threshold | Improvement plan + escalation |

## 8. Phoenix Supplier Roster (template, populate per project)

| Supplier | Class | Components | Audit date | Status |
|---|---|---|---|---|
| Espressif Systems | A | ESP32-S3-WROOM-1 | [____] | active |
| OmniVision (camera distributor) | A | OV9281 module | [____] | TBD |
| ST7701S display partner | A | display panel | [____] | TBD per A-01 |
| NXP / ST (NFC frontend) | A | PN5180 / ST25R3916 | [____] | TBD per A-03 |
| TI authorized distributor | A | BQ24296 + fuel gauge | [____] | TBD |
| Battery cell supplier | A | Li-ion 3000 mAh single-cell | [____] | TBD |
| Contract manufacturer | A | PCB assembly + final | [____] | TBD |
| EMC test lab | A | IEC 60601-1-2 testing | [____] | TBD |
| Clinical CRO (per assay) | A | Performance study | [____] | TBD |
| Calibration adapter supplier | B | PHX-CAL-001 | [____] | TBD |
| Plastic enclosure supplier | B | molded parts | [____] | TBD |
| Sticker / label printer | C | labels + cartons | [____] | TBD |

## 9. Records

- Supplier qualification dossier per Class A supplier
- Quality Agreements (signed copies)
- Audit reports + corrective action records
- Incoming inspection records
- Non-conformance records + investigations
- Re-qualification minutes

Retention: ≥ 10 years per `QMS_ISO_13485_SUMMARY.md` §7.

## 10. Open Items

- [ ] Engage first Class A suppliers per outstanding A-questions
- [ ] Sign first Quality Agreements
- [ ] Conduct first incoming-inspection AQL trial
- [ ] Identify CM partner + factory audit
- [ ] Set up supplier KPI dashboard
