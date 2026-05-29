# Phoenix Project — Quality Management System Summary

**Standard:** ISO 13485:2016 — Medical devices — Quality management systems.
**Scope:** Design, development, production, and post-market support of
the Phoenix IVD Reader by Polaris Diagnostics Europe GmbH.
**Status:** Template / skeleton.

## 1. QMS Scope

| Aspect | Inclusion |
|---|---|
| Reader hardware design + manufacture | yes |
| Software design + maintenance | yes |
| Cartridge design | per cartridge family |
| Distribution of third-party IVD products | covered by separate distributor SOP per `IVDR_DISTRIBUTOR_OBLIGATIONS.md` |
| Service + repair | yes |
| Cloud + data services | yes |
| Clinical performance studies | yes (sponsor role) |

## 2. ISO 13485 Clause Map (with Phoenix artefacts)

### Clause 4 — Quality management system

| Sub-clause | Phoenix artefact |
|---|---|
| 4.1 General requirements | This summary |
| 4.1.6 Software validation | `IVDR_SOFTWARE_VALIDATION_PLAN.md` |
| 4.2 Documentation requirements | `IVDR_TECHNICAL_DOC_INDEX.md` |
| 4.2.3 Medical device file | Per device variant; index in tech-doc |
| 4.2.4 Control of documents | Git + commit signing + review SOP |
| 4.2.5 Control of records | NVS-based audit log + QMS database |

### Clause 5 — Management responsibility

| Sub-clause | Phoenix artefact |
|---|---|
| 5.1 Management commitment | Quality policy + management review minutes |
| 5.5.2 Management representative | PRRC — `IVDR_PRRC_ROLE.md` |
| 5.6 Management review | Quarterly cadence per PMS plan |

### Clause 6 — Resource management

| Sub-clause | Phoenix artefact |
|---|---|
| 6.2 Human resources | Training records + competence matrix |
| 6.3 Infrastructure | CM facility audit + Polaris office |
| 6.4 Work environment + contamination control | per CM contract |

### Clause 7 — Product realization

| Sub-clause | Phoenix artefact |
|---|---|
| 7.1 Planning of product realization | Project plan + Git roadmap |
| 7.2 Customer-related processes | Sales SOP + complaint procedure |
| 7.3 Design + development | `IVDR_SOFTWARE_LIFECYCLE.md` + `IVDR_SOFTWARE_ARCHITECTURE.md` |
| 7.3.7 Design + development changes | Git PR review + Codex/Claude review trail in `COORDINATION.md` |
| 7.4 Purchasing | Supplier qualification + audit per critical component |
| 7.5 Production + service provision | `MANUFACTURING_TEST.md` + `SERVICE_MANUAL.md` |
| 7.5.3 Identification + traceability | UDI per `IVDR_UDI_EUDAMED_PLAN.md` |
| 7.5.6 Control of monitoring equipment | calibration adapter lifecycle |
| 7.6 Calibration | Reader internal calibration store + external metrology |

### Clause 8 — Measurement, analysis, improvement

| Sub-clause | Phoenix artefact |
|---|---|
| 8.2.1 Feedback | Cloud telemetry + complaint hotline |
| 8.2.3 Reporting to regulatory authorities | `IVDR_VIGILANCE.md` |
| 8.2.4 Internal audit | Annual audit plan |
| 8.2.5 Monitoring + measurement of processes | KPI dashboard |
| 8.2.6 Monitoring + measurement of product | EOL test + cloud telemetry |
| 8.3 Control of nonconforming product | NCR + CAPA process |
| 8.4 Analysis of data | PMS analyst monthly |
| 8.5.2 Corrective action | CAPA tool |
| 8.5.3 Preventive action | CAPA tool |

## 3. Document Hierarchy

```
   Quality Manual (this document is a precursor)
                ↓
   Standard Operating Procedures (SOPs)
                ↓
   Work Instructions (WIs)
                ↓
   Forms + Records
```

Phoenix uses Git as the primary source of truth for design + technical
documentation. SOPs are in a separate confidential repo.

## 4. Roles + Responsibilities

| Role | Phoenix mapping |
|---|---|
| Top management | Polaris Diagnostics Europe GmbH leadership |
| Management representative | PRRC (Article 15) — `IVDR_PRRC_ROLE.md` |
| Design + development | Engineering team + Phoenix LLM-assisted development |
| Regulatory affairs (RA) | Polaris RA — IVDR + ISO 13485 + cybersecurity |
| Quality assurance (QA) | Polaris QA — audits + CAPA |
| Clinical | Phoenix clinical lead + external CROs |
| Customer service | Polaris customer service |
| Manufacturing operations | Contract manufacturer (CM) under quality agreement |

## 5. Software Considerations

ISO 13485:2016 §4.1.6 requires validation of computer software used in
the QMS. Phoenix QMS software:

| Tool | Use | Validation status |
|---|---|---|
| Git | Source control | validated per QMS SOP |
| GitHub Actions CI | Build + test | validated per QMS SOP |
| ESP-IDF | Firmware build | TBD per release |
| QMS database (vendor TBD) | Records + CAPA | TBD |
| Cloud MQTT broker | Telemetry | TBD |
| EUDAMED submission tools | Regulatory | external validated by EU |

## 6. Outsourced Processes

Phoenix outsources:
- PCB assembly + final assembly (CM)
- Some electrical / EMC testing (external lab)
- Some clinical sites for performance studies (CROs)
- Authorized Representative (per Article 11, see `IVDR_AUTHORIZED_REP.md`)

Each outsourced process has a quality agreement, supplier audit, and
sampling-based incoming inspection.

## 7. Records Retention

| Record class | Retention |
|---|---|
| Design history files | ≥ 10 years from last device shipped |
| Manufacturing records | ≥ 10 years |
| Service records | ≥ 10 years from last service |
| Audit + complaint records | ≥ 10 years |
| Training records | per training validity + 3 years |
| Management review minutes | indefinite |

## 8. Certifications

| Certification | Status |
|---|---|
| ISO 13485:2016 (Polaris) | TBD — pending certification audit |
| ISO 14001 (environmental) | TBD |
| IVDR Annex IX QMS audit | TBD |
| GDPR DPO appointment | yes |

## 9. Open Items

- [ ] Select QMS database tool
- [ ] Schedule ISO 13485 stage-1 audit
- [ ] Draft full Quality Manual
- [ ] Complete supplier qualification per critical component
- [ ] Define KPI dashboard targets
