# Phoenix Reader — Post-Market Surveillance Plan

**Regulation:** EU 2017/746 (IVDR) Articles 78–80, Annex III.
**Status:** Template / skeleton.

## 1. Purpose

This document defines how Phoenix collects, analyses, and acts on
post-market data from Phoenix Readers in the field. The output feeds
the Periodic Safety Update Report (PSUR), Vigilance, and Field Safety
Corrective Actions (FSCA).

## 2. Sources of Post-Market Data

| Source | Data type | Frequency |
|---|---|---|
| Cloud telemetry (`phx_cloud`) | Heartbeat, fault, audit summary | continuous |
| User feedback (complaint hotline) | Free-text complaint | as received |
| Authorized service repairs | FRU replacement, root cause | per RMA |
| Distributor reports | Sales + complaints | quarterly |
| Notified body audits | Compliance findings | annually |
| Competent authority vigilance | Mandatory incidents | as triggered |
| Literature surveillance | Scientific publications mentioning Phoenix | quarterly |
| Cartridge manufacturer feedback | Cross-product safety issues | per arrangement |

## 3. Data Capture Channels

- **Device audit log** exported via `phx_logs_export` and pushed to
  the cloud over MQTT (`phx/<deviceid>/audit`).
- **Cloud dashboard** aggregates per-device fault rates and OTA
  success rates.
- **Customer complaint database** (CRM) tagged with device serial.
- **Service ticketing system** linked to RMA process.

All channels feed a single PMS database with structured fields:
device serial, UDI-DI, software version, hardware lot, observation
date, severity, category, narrative, action taken.

## 4. Indicators Tracked

| Indicator | Definition | Action threshold |
|---|---|---|
| Fault rate | `PHX_AUDIT_FAULT` events / 100 devices / month | > 1% triggers review |
| OTA failure rate | failed OTAs / total OTAs / month | > 2% triggers review |
| Field complaint rate | complaints / 1000 cartridges sold | > 0.5% triggers review |
| Battery thermal events | per million device-hours | any event triggers FSCA review |
| Wrong-result complaints | per 1000 tests | > 0.1% triggers urgent review |
| Cyber incidents | per quarter | any incident → vigilance |
| Cartridge mis-detect | per 1000 inserts | > 0.5% triggers review |

## 5. Periodic Safety Update Report (PSUR)

| Item | Schedule | Owner |
|---|---|---|
| Class A devices | every 5 years | PRRC |
| Class B devices | every 2 years | PRRC |
| Class C devices | annually | PRRC |
| Class D devices | annually + electronic submission | PRRC |

Phoenix Reader is **Class B/C** (depending on assay). PSUR content per
IVDR Annex III §2:

- Conclusions of benefit-risk determination
- Findings of PMPF
- Volume of sales + estimated user population
- Trend analyses

## 6. Post-Market Performance Follow-Up (PMPF)

Specific PMPF activities:

- Quarterly real-world performance analysis comparing reader output to
  laboratory reference method (sampled per assay).
- Annual independent re-calibration audit on a sample of returned
  units.
- User questionnaire on usability per IEC 62366-2 (annual).
- Cloud-driven A/B comparison of consecutive firmware versions for
  measurement stability.

## 7. Trend Reporting (Article 83)

Any statistically significant increase in occurrence of
**non-serious** incidents or expected undesirable side effects is
reported within 15 days of detection. Threshold + statistics method
documented in the PMS database SOP.

## 8. Decision Workflow

```
   Post-market data ingest
            ↓
       Trend analysis
            ↓
   ┌────────┴────────┐
   │                 │
 Below            Above
 thresholds       thresholds
   │                 │
 Routine          Risk review
 reporting        per ISO 14971
                       ↓
            ┌──────────┴──────────┐
            │                     │
          Update                  FSCA / vigilance
          (firmware / IFU)        per IVDR Article 82
                                  + Article 84
```

## 9. PMS Review Cadence

| Review | Frequency | Attendees |
|---|---|---|
| Operational review | weekly | PMS analyst |
| Risk review | monthly | PMS + PRRC + engineering |
| Management review | quarterly | C-level + PRRC |
| Regulatory review | annually | PRRC + RA + Notified Body |

## 10. Documentation

All PMS activities documented in:
- PMS report (rolling)
- PSUR (per schedule)
- Vigilance reports (per incident)
- Trend reports (as triggered)
- Management review minutes

All records retained per QMS retention policy (≥ 10 years for active
devices, ≥ 15 years for implants — not applicable here).

## 11. Open Items

- [ ] PMS database tooling selection
- [ ] PSUR template
- [ ] CAPA process integration
- [ ] PMPF protocols per assay
