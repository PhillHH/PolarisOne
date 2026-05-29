# Phoenix Reader — GDPR Data Protection Impact Assessment (DPIA)

**Regulation:** GDPR (EU) 2016/679 Article 35.
**Standard guidance:** EDPB WP248 + Article 29 WP guidelines.
**Status:** Template / skeleton.

## 1. Need-for-DPIA Assessment

Per Article 35(1) Phoenix Reader processes **health data** (Article 9
special category) systematically. A DPIA is therefore **mandatory**.

## 2. Description of Processing

| Field | Value |
|---|---|
| Purpose | In-vitro diagnostic measurement of patient samples + secondary purpose: clinical decision support |
| Nature | Reader captures cartridge metadata + measurement result; optionally a sample image is retained for QC |
| Scope | All patients tested with a Phoenix Reader at participating sites |
| Context | Professional point-of-care or laboratory settings |
| Data subjects | Patients (primary); operators (secondary, log-in only) |
| Data categories | Result value, assay type, sample type, anonymized device ID, timestamp; **no name, DOB, or identifier is stored on the reader** by default |
| Recipients | Clinic LIMS (via host integration); Phoenix manufacturer cloud (PMS data, anonymized) |
| Retention | On device: rolling 64-event audit log + last measurement; in clinic LIMS: per clinic policy; in manufacturer cloud: minimum required for PMS |
| Cross-border transfers | TBD per cloud region; standard contractual clauses if outside EU/UK |

## 3. Necessity and Proportionality

| GDPR principle | Phoenix application |
|---|---|
| Lawfulness | Article 9(2)(h) — necessary for medical diagnosis |
| Fairness | Patient informed by clinic per local consent procedure |
| Transparency | `OPERATOR_IFU_TEMPLATE.md` discloses cloud-integration option |
| Purpose limitation | Measurement + PMS only |
| Data minimization | No PII on device by default; only measurement + UDI + timestamp |
| Accuracy | Calibration + QC processes |
| Storage limitation | Rolling ring buffer + cloud retention schedule |
| Integrity + confidentiality | TLS + signed firmware + secure boot + secure wipe |
| Accountability | Audit log + manufacturer PRRC |

## 4. Stakeholder Consultation

| Stakeholder | Consultation method |
|---|---|
| Patients | Indirectly via clinic consent forms |
| Clinicians | Usability study (per `IVDR_USABILITY.md`) |
| Data Protection Officer | Internal review at each major release |
| Privacy regulator | Engaged if residual high risk remains |

## 5. Risks to Data Subjects

| ID | Risk | Likelihood | Severity | Mitigation |
|---|---|---|---|---|
| P-01 | Cloud breach exposes measurement results | low | high | TLS + WPA3 + secure boot + ECDSA-signed firmware |
| P-02 | Device loss exposes audit log | low | medium | Rolling 64 events only; secure wipe procedure for decommissioning |
| P-03 | Cross-patient confusion (wrong sample) | medium | high | Operator workflow + mandatory patient ID entry per clinic SOP |
| P-04 | Telemetry includes PII unintentionally | low | high | Pseudonymization gate at reader before cloud push |
| P-05 | Unauthorized firmware modification leaks audit | very low | high | Secure boot + signature verification |
| P-06 | Cyber attack to alter result | very low | critical | TLS + signing + audit log + intrusion detection |
| P-07 | Operator data (login) leaked | low | medium | NVS encrypted partition for credentials |

## 6. Mitigation Measures

Already implemented in firmware:

- `phx_audit_log` ring buffer with CRC + integrity check
- `phx_sig_verify` ECDSA-P256 manifest authentication
- `phx_secure_wipe` end-of-life cleanup
- Settings + cloud credentials in encrypted NVS partition
- `phx_cloud` uses `mqtts://` with TLS 1.2+ minimum
- Default-no-PII telemetry payloads
- No measurement result is uploaded to cloud unless customer opts in
  per site configuration

Procedural:

- DPA between Phoenix manufacturer and customer per
  `IVDR_VIGILANCE.md` integration
- Sub-processor list maintained
- Annual privacy training for manufacturer staff
- DPO appointment (Polaris)

## 7. Residual Risk Assessment

After mitigations:

| ID | Residual | Acceptable? |
|---|---|---|
| P-01 | low | yes |
| P-02 | low | yes |
| P-03 | medium → policy mitigation by clinic | yes (transferred) |
| P-04 | low | yes |
| P-05 | very low | yes |
| P-06 | very low | yes |
| P-07 | low | yes |

Residual risk acceptable — no Article 36 consultation required.

## 8. Privacy Notice Snippet (for IFU + cloud)

> Phoenix Reader processes anonymized measurement data for diagnostic
> purposes and, optionally, sends pseudonymized telemetry to the
> manufacturer for post-market surveillance. No patient name, date of
> birth, or other directly identifying information is stored on the
> reader by default. Your clinic remains the data controller for any
> linkage between a measurement result and your identity. Contact your
> clinic's Data Protection Officer for access, rectification, or
> erasure requests.

## 9. Review Cadence

- Annual DPIA review
- Re-assessment on any of:
  - New data category processed
  - New data recipient added
  - Major firmware feature affecting data flow
  - Cross-border transfer change

## 10. Open Items

- [ ] Formal DPO appointment
- [ ] Sub-processor list
- [ ] Standard contractual clauses templates per cloud region
- [ ] Clinic-facing DPA template
- [ ] Privacy training plan
