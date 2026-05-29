# Phoenix IVD Reader — Clinical Performance Study Protocol (Template)

**Status:** Template — instantiate per assay before submission.
**Regulation:** IVDR (EU) 2017/746 Article 56 + Annex XIII.
**Standard reference:** ISO 20916:2019 (Clinical performance studies).

## 1. Background

The Phoenix Reader is a clean-room successor instrument to legacy
optical immunoassay readers. Per-assay clinical performance must be
established under IVDR before placing each cartridge product on the
EU market.

## 2. Objectives

### Primary

Establish, for the specified assay, the following clinical performance
characteristics:

- **Sensitivity (LoD, LoQ)** per CLSI EP17-A2.
- **Linearity** across the claimed measuring range per CLSI EP06-A.
- **Precision (repeatability + intermediate)** per CLSI EP05-A3.
- **Trueness (bias vs reference method)** per CLSI EP09-A3.
- **Reference interval** in the intended population, per CLSI EP28-A3c.
- **Interference** per CLSI EP07-A3.
- **Diagnostic sensitivity + specificity** vs gold-standard reference.

### Secondary

- Stability of reagents under transport and storage conditions.
- Lot-to-lot consistency over ≥ 3 manufacturing lots.
- Operator variability (intended-use environment).

## 3. Study Design

| Parameter | Value (template) |
|---|---|
| Design | Prospective, multi-center, single-arm (compared to reference method) |
| Sites | ≥ 3 EU clinical sites |
| Subjects | ≥ 200 (assay-dependent; calculate via power analysis) |
| Inclusion | Patients clinically indicated for this analyte |
| Exclusion | Hemolyzed/lipemic/icteric samples beyond declared interference limits |
| Reference method | Established CE-IVD comparator (specify) |
| Blinding | Operator blinded to reference method result |
| Duration | ≥ 90 days enrollment + 60 days data lock |

## 4. Study Endpoints

### Primary endpoint

Agreement between Phoenix result and reference at the clinical decision
point, expressed as:
- For quantitative: bias ≤ pre-defined acceptance criterion + Passing-Bablok regression.
- For qualitative: positive percent agreement (PPA) ≥ 95%, negative percent agreement (NPA) ≥ 95% with 95% CI.

### Secondary endpoints

- Within-run CV ≤ X%
- Between-run CV ≤ Y%
- LoB / LoD / LoQ as per claim
- Linearity slope between 0.95 and 1.05 with R² ≥ 0.95

## 5. Data Capture

- Patient demographics (de-identified per GDPR)
- Sample collection metadata
- Cartridge lot, serial, expiration
- Reader serial (Phoenix UDI)
- Audit log dump per measurement (`phx_logs_export`)
- Raw images stored for later re-analysis (anonymized)
- Reference method result + timestamp

All Phoenix raw data is archived per ISO 14155 §6.8.

## 6. Statistical Analysis Plan

Document a separate SAP with:
- Sample-size calculation
- Pre-specified statistical methods
- Handling of missing data
- Interim analysis rules

## 7. Adverse Events

Track per ISO 14155 §7.5. Any adverse device effect linked to a Phoenix
result triggers immediate root-cause analysis using:
- Audit log of the affected measurement
- Cartridge metadata (lot, expiration)
- Calibration history from NVS
- Firmware version embedded in audit event

## 8. Quality Management

- Sponsor: Phoenix manufacturer (Polaris Dx).
- CRO (if engaged): TBD per assay.
- Monitoring: 100% source-data verification on safety-relevant data, sampling on others.
- Audit: Independent QA at study start, mid-point, and database lock.

## 9. Submission Strategy

Per-assay clinical performance evaluation report (CPER) feeds into the
IVDR Technical Documentation Section 14 + Notified Body submission.

## 10. Open Items

- [ ] Identify lead clinical sites + investigator agreements
- [ ] Lock reference method per assay
- [ ] Define IRB / Ethics Committee submission timeline
- [ ] Define data management vendor / database
- [ ] Define statistical analysis vendor (if external)
