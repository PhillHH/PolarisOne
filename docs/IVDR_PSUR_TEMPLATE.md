# Phoenix Reader — Periodic Safety Update Report (PSUR) Template

**Regulation:** EU 2017/746 (IVDR) Article 81, Annex III §2.
**Status:** Template — populate per device variant + reporting period.
**Cadence:** Class A = 5y; Class B = 2y; **Phoenix Class B/C = annual**.

---

## PSUR Cover Page

| Field | Value |
|---|---|
| Document title | PSUR — Phoenix IVD Reader |
| Device(s) | Phoenix Reader [model + variant] |
| Basic UDI-DI | [____] |
| Manufacturer | Polaris Diagnostics Europe GmbH |
| PRRC | [name, signature, date] |
| Report period | [from] – [to] |
| Submission date | [____] |
| Notified Body | [name + number, if Class B/C/D] |

## 1. Summary

A short narrative summary of the most important findings during the
period, key trends, any safety signals, and any corrective actions
taken.

## 2. Scope

| Item | Value |
|---|---|
| Devices covered | [list UDI-DIs] |
| Software versions during period | [____] |
| Hardware revisions during period | [____] |
| Markets covered | [EU member states + UK + others] |
| Cumulative units placed on market | [number] |
| Units in active use (estimated) | [number] |
| Customer / clinic base | [number of sites] |

## 3. Benefit–Risk Determination (Annex III §2(a))

Statement that the benefit-risk profile per `IVDR_RISK_FILE.md`
remains acceptable.

- New hazards identified during the period: [____]
- Changes to existing hazard probability or severity: [____]
- Updated risk-benefit conclusion: [acceptable / acceptable with conditions / no longer acceptable]

If "no longer acceptable" → immediate FSCA per `IVDR_VIGILANCE.md`.

## 4. PMPF Findings (Annex III §2(b))

Summary of Post-Market Performance Follow-up activities during the
period:

- Real-world performance studies completed
- Lab-vs-Phoenix comparison results
- Re-calibration audit findings
- Usability questionnaire results
- A/B firmware comparison findings

## 5. Sales Volume and User Population (Annex III §2(c))

| Field | Value |
|---|---|
| Total units sold during period | [____] |
| Cumulative units sold | [____] |
| Units in use (estimated) | [____] |
| Cartridges consumed during period | [____] (per assay) |
| Patient tests performed (estimated) | [____] |
| Geographic distribution | [Member State : units] |

## 6. Trend Analysis

For each KPI from `IVDR_POST_MARKET_SURVEILLANCE.md` §4:

| KPI | This period | Previous period | Trend | Comment |
|---|---|---|---|---|
| Fault rate | [____] | [____] | up/down/flat | [____] |
| OTA failure rate | [____] | [____] | | |
| Complaint rate | [____] | [____] | | |
| Battery thermal | [____] | [____] | | |
| Wrong-result rate | [____] | [____] | | |
| Cyber incidents | [____] | [____] | | |
| Cartridge mis-detect | [____] | [____] | | |

Any indicator above threshold triggers an attached root-cause memo.

## 7. Complaint Analysis

Number, classification, root cause clusters, and resolution status of
complaints received during the period.

## 8. Vigilance Reports

List of vigilance cases reported during the period:

| Case # | Date | Severity | Status | Outcome | FSCA? |
|---|---|---|---|---|---|
| [____] | [____] | [____] | [____] | [____] | yes/no |

## 9. FSCAs

Field Safety Corrective Actions initiated, completed, or in progress.

## 10. Software Changes

| Version | Release date | Change summary | Risk class change? | Notified Body informed? |
|---|---|---|---|---|
| [____] | [____] | [____] | yes/no | yes/no |

## 11. Cybersecurity Events

Summary of cybersecurity advisories, patches issued, and incident
response activities per `IVDR_CYBERSECURITY.md`.

## 12. Regulatory Updates

Changes to regulation affecting Phoenix (EU, UK, US, others).

## 13. Updates to Technical Documentation

List of `IVDR_TECHNICAL_DOC_INDEX.md` artefacts that were updated
during the period.

## 14. Conclusions and Actions

- Overall safety profile assessment
- Actions planned for next period
- Recommendations to top management
- Sign-off by PRRC

## 15. Annexes

- Audit log statistical extract
- Complaint database extract (anonymized)
- Vigilance report copies
- Software changelog
- Updated risk file (if changed)

---

## Submission

PSUR submitted to:
- Notified Body (for Class C/D)
- Made available via EUDAMED
- Retained per QMS retention schedule (≥ 10 years)

## Open template items

- [ ] Define PSUR analytics tooling
- [ ] Lock PSUR template version with Notified Body
- [ ] Define escalation triggers per KPI
