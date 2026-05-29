# Phoenix Reader — Training Material Outline

**Status:** Outline / curriculum design.
**Audience:** Training-content developer + clinical educator.
**Linked:** `OPERATOR_IFU_TEMPLATE.md`, `IVDR_USABILITY.md`,
`SERVICE_MANUAL.md`.

## 1. Training Audiences

| Audience | Format | Duration | Pass criterion |
|---|---|---|---|
| Operator (clinical) | E-learning + on-site demo | 30 min + 30 min | Quiz 80%, 3 supervised runs |
| Lab supervisor | E-learning + admin module | 60 min | Quiz 80%, can configure cloud + audit dump |
| Service technician | In-person + workshop | 2 days | Pass mock FRU replacement + post-service self-test |
| Sales / Application | Slide deck + lab tour | 4 hours | Slide-deck competence |
| Customer service / first-line support | E-learning + complaint role-play | 2 hours | Role-play scoring |
| Distributor (Article 14) | Compliance briefing | 90 min | Article 14 quiz |
| Internal RA / PRRC | Annual refresher | 4 hours | Annual sign-off |

## 2. Operator Curriculum

### Module 1 — Safety (5 min)

- Purpose of the Device + intended use
- Sample handling per IFU
- Biohazard disposal
- Electrical + battery safety

### Module 2 — Setup (5 min)

- Unboxing
- First-charge
- Wi-Fi setup (BLE provisioning OR host tool)
- Cloud opt-in

### Module 3 — Running a test (10 min)

- Cartridge identification + insertion
- Sample application
- Start measurement
- Reading the result
- Cartridge ejection + disposal

### Module 4 — Error handling (5 min)

- Common error messages
- Re-run guidance
- Service contact path

### Module 5 — Quality control (5 min)

- QC cartridge run
- Audit-log basic interpretation
- Calibration verification

### Assessment

- 10-question quiz (mixed multiple-choice + short-answer)
- 3 supervised cartridge runs (passing QC)
- Issue training certificate

## 3. Lab Supervisor Add-on

- Cloud dashboard configuration
- User-account management
- Audit-log export + interpretation
- Software-update policy
- Wi-Fi roaming + cloud failover

## 4. Service Technician Curriculum

### Day 1 — Theory + safe disassembly

- ESD safety
- Battery safety
- Tooling
- Component overview
- Disassembly sequence

### Day 2 — Repair workflows + recovery

- FRU replacement procedures per `SERVICE_MANUAL.md` §5
- Firmware recovery via UART debug fixture
- Calibration after service
- Return-to-customer checklist
- Documentation + audit-log entry

### Workshop assessment

- Mock FRU replacement on a training unit
- Successful self-test after replacement
- Cloud upload of service record

## 5. Sales Curriculum

- Phoenix value proposition
- Target market segmentation
- Competitive landscape
- IVDR readiness story
- Clean-room defensibility story
- Lab integration approach
- Pricing tiers (per `HARDWARE_SPECIFICATION.md` §8)
- Objection handling

## 6. Customer Service Curriculum

- Phoenix portfolio overview
- Common complaint patterns
- Escalation paths
- Reporting obligations (vigilance forwarding)
- Tone + empathy training for clinical contexts

## 7. Distributor Compliance Briefing

- IVDR Article 14 walkthrough
- Documentation handover at sale
- Storage + transport conditions
- Vigilance forwarding obligation
- 5-year traceability requirement
- UK + Switzerland equivalents (if applicable)
- Annual refresher

## 8. RA / PRRC Refresher

- Regulation updates (EU + UK + US)
- Phoenix dossier changes
- Notified Body interaction summary
- PMS metrics
- Vigilance case summary
- Cybersecurity update
- ISO 13485 audit prep

## 9. Delivery Mechanisms

| Mechanism | Use case |
|---|---|
| Self-paced e-learning (LMS) | Operator, supervisor, customer service |
| Webinar | Sales, distributor briefings |
| In-person workshop | Service technician, deep clinical training |
| Application note + video | Asynchronous reference |
| Annual conference / seminar | RA / PRRC + lab supervisor refresh |

## 10. Records

| Record | Retention |
|---|---|
| Training enrollment + completion | per training validity + 3 years |
| Quiz scores | same |
| Certificates issued | same |
| Trainer qualifications | indefinite |

## 11. Material Quality + Validation

- Each module reviewed for clinical accuracy by Phoenix clinical lead
- Each module reviewed for regulatory accuracy by PRRC
- Annual content review for current regulation + product version
- Translated per `IVDR_USABILITY.md` §5.4 locales

## 12. Open Items

- [ ] Select LMS platform
- [ ] Produce first-cut e-learning videos
- [ ] Identify in-person trainer roster
- [ ] Define certification badge design
- [ ] Schedule first service-tech bootcamp
