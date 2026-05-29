# Phoenix Reader — Vigilance and Field Safety Corrective Action Procedure

**Regulation:** EU 2017/746 (IVDR) Articles 82–87.
**Status:** Template / skeleton.

## 1. Scope

This procedure defines how Phoenix detects, evaluates, reports, and
acts on:
- Serious incidents (Article 82)
- Trend reports (Article 83, Annex III)
- Field Safety Corrective Actions (Article 84)
- Periodic Summary Reports (Article 87)

## 2. Definitions

| Term | Definition (per IVDR Article 2) |
|---|---|
| Serious incident | Any malfunction/deterioration that has led, may lead, or might have led to death, serious deterioration of health, serious public health threat |
| FSCA | Action by Phoenix to reduce risk of death/serious deterioration in connection with the use of the device |
| Reporting authority | Competent authority of the Member State where the incident occurred |
| EUDAMED | EU database for medical devices |

## 3. Workflow

### 3.1 Detection

A potential serious incident is detected via any of:
- Customer or distributor complaint
- Service technician report
- Cloud telemetry alarm
- Trend report breach
- Authority enquiry

The receiver opens a **vigilance case** in the QMS within 24 hours.

### 3.2 Initial Assessment (within 48 hours)

A multidisciplinary review (PRRC + engineering + clinical advisor)
decides:
- Is the event a serious incident? (Y/N)
- Is the device the root cause? (Y/N/Unknown)
- Is an FSCA needed? (Y/N/Pending)

### 3.3 Reporting Timeline (Article 82)

| Severity | Report to authority within |
|---|---|
| Death or serious deterioration | 10 days |
| Serious public health threat | 2 days |
| Other serious incident | 15 days |
| FSCA initiation | Without delay, prior to action |

Reports are filed via EUDAMED. A copy goes to Phoenix RA archive.

### 3.4 Investigation

Phoenix engineering performs:
- Reproduction attempt (in-lab + cloud data replay)
- Root cause analysis per ISO 14971
- Risk re-assessment
- Determination of impact on other devices

Outcome: investigation report attached to the vigilance case.

### 3.5 Corrective Action

If FSCA required:
- Draft Field Safety Notice (FSN) per MEDDEV 2.12-1 (or successor)
- Submit FSCA + FSN to all affected competent authorities
- Notify all affected customers in the language(s) of the country
- Execute the action (recall, firmware update, IFU update, retrofit)
- Track completion device-by-device via UDI

### 3.6 Closure

Vigilance case closed when:
- Authority acknowledgement received
- All affected devices addressed
- CAPA actions completed
- Effectiveness verification (≥ 6 months observation)

## 4. Periodic Summary Reporting

For frequent, well-known, low-severity events Phoenix may use the
PSR mechanism per Article 87 with prior authority agreement.

## 5. Roles and Responsibilities

| Role | Responsibility |
|---|---|
| PRRC (Person Responsible for Regulatory Compliance, Article 15) | Vigilance ownership, authority interface |
| Engineering lead | Root-cause analysis, design corrections |
| Clinical advisor | Clinical impact assessment |
| Customer service | First-contact documentation |
| Quality assurance | CAPA execution + effectiveness verification |
| Authorized representative (Article 11) | EU-based liaison |

## 6. Records

All vigilance records retained for the lifetime of the device plus
10 years, accessible to authorities on request.

## 7. Training

Personnel in the above roles complete:
- Initial vigilance training (≥ 4 h)
- Annual refresher
- Documented competence per Phoenix QMS

## 8. Related Procedures

- `IVDR_POST_MARKET_SURVEILLANCE.md` — Trend detection feed
- `IVDR_RISK_FILE.md` — Risk re-assessment input
- `IVDR_SOFTWARE_VALIDATION_PLAN.md` — Verification of CAPA actions
- `SERVICE_MANUAL.md` — Field corrective execution
- `OPERATOR_IFU_TEMPLATE.md` — FSN dissemination channel

## 9. Open Items

- [ ] EUDAMED account setup
- [ ] Authorized rep contract
- [ ] PSR agreement application
- [ ] CAPA tool selection
