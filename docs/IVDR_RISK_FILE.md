# Phoenix IVD Reader — Risk Management File

**Status:** Skeleton / Template (not for regulatory submission yet).
**Regulation:** EU 2017/746 (IVDR), ISO 14971:2019, IEC 62304.
**Prepared by:** Phoenix engineering team.

## 1. Scope

This document is the entry point of the Phoenix IVD Reader Risk
Management File per ISO 14971. It identifies hazards arising from the
intended use of the device, estimates their probability and severity,
documents risk-control measures, and confirms residual-risk
acceptability.

## 2. Intended Use

The Phoenix IVD Reader is a portable in-vitro diagnostic instrument
intended to read disposable single-use cartridges for quantitative or
qualitative analyte detection in capillary, venous, urine, or saliva
samples in **professional point-of-care settings**. The reader does not
contact patient samples directly — the cartridge is the contact
component.

Phoenix is **not** intended for at-home self-testing in the current
classification.

## 3. Classification (Article 47, Annex VIII IVDR)

| Component | Class | Rationale |
|---|---|---|
| Phoenix Reader (hardware) | A or B (depending on assay) | Reader alone is general-purpose laboratory equipment; classification follows the highest-class cartridge it is sold with |
| Cartridges (separate documents) | varies (B–D) | Determined per assay, e.g. troponin = C, CRP = B, infectious-disease screening = C/D |

## 4. Hazards Inventory (clean-room template)

The hazard list below is a starting point. Each hazard must be assessed
against IEC 60601-1-2 (EMC) and ISO 14971 criteria. Probability ×
severity scores are placeholders.

| # | Hazard | Source | Initial sev. | Initial prob. | Mitigation | Residual sev. | Residual prob. |
|---|---|---|---|---|---|---|---|
| H-01 | Incorrect concentration reading | Calibration drift | High | Medium | NVS-stored calibration + periodic QC + audit log | High | Low |
| H-02 | Result reported for wrong patient | Operator error | High | Medium | Mandatory operator/patient ID entry + audit log | High | Low |
| H-03 | Device boots with corrupted firmware | OTA / power loss | Medium | Low | Secure boot + dual-bank OTA + signature verification | Medium | Very low |
| H-04 | Cartridge mis-detection (wrong assay) | NFC tag damage | Medium | Low | CRC + version check + visual confirmation in UI | Low | Low |
| H-05 | False negative due to expired cartridge | User negligence | High | Medium | Cartridge metadata expiration check + block | High | Very low |
| H-06 | Cross-contamination | Reusable contact surface | Medium | Low | Cartridge enclosed sample path; reader does not touch sample | Low | Very low |
| H-07 | Battery thermal event | Cell defect / abuse | Critical | Very low | BQ24296 NTC monitoring + thermal regulation + over-voltage / over-current cutoff | Critical | Very low |
| H-08 | RF interference disrupts measurement | EMC environment | Low | Low | EMC Class B compliance (IEC 60601-1-2) | Low | Very low |
| H-09 | Loss of clinical data | Storage failure | Medium | Low | NVS triple-backup + cloud export | Low | Very low |
| H-10 | Unauthorized firmware modification | Adversary | Critical | Very low | Secure boot + manifest signature + audit log | Critical | Very low |

## 5. Risk-Control Measures Verification

Each mitigation links to a verification document:

- Calibration store integrity → tests/host/test_calibration_store.c
- OTA signature verification → tests/host/test_signature_verify.c (TODO)
- Cartridge expiration check → integration test (TODO)
- EMC compliance → external test report (Notified Body)
- Battery thermal cutoff → bench measurement record (board-bring-up)

## 6. Risk-Benefit Analysis

The intended clinical benefit of the Phoenix Reader is to provide
laboratory-quality immunoassay results in non-laboratory settings,
reducing time to diagnosis for time-critical conditions (e.g.
cardiac markers, sepsis screening). The residual risks listed in §4
are mitigated to "Low" or "Very low" by the controls in §5 and are
outweighed by the diagnostic benefit when used per the intended use.

## 7. Production and Post-Production

- Manufacturing per ISO 13485:2016 QMS.
- Field complaints feed PRRC trends report quarterly.
- Software faults flagged by audit log are exported via
  `phx_logs_export` to the manufacturer's vigilance system.
- Field corrective actions (FSCA) follow Regulation 2017/745 Article
  87.

## 8. Open Items

- [ ] Bind specific cartridge assays to specific risk classes.
- [ ] Add usability engineering hazards per IEC 62366-1.
- [ ] Add cyber-security risk per IMDRF/N60.
- [ ] Notified-Body pre-submission meeting record (when scheduled).
