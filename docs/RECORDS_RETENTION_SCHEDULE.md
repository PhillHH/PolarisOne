# Phoenix Reader — Records Retention Schedule

**Standards:** ISO 13485:2016 §4.2.5 + IVDR Article 10(8) + GDPR Art 5(1)(e).
**Owner:** Polaris QA + RA.

## 1. Scope

This schedule defines the **minimum** retention period for every
record category maintained by the Phoenix project, including
documentation, source code, manufacturing data, clinical data, and
legal records.

Records may be retained longer if required by:
- Active litigation hold
- Investor agreement
- Tax or accounting law
- Insurance terms

## 2. Retention Table

### 2.1 Engineering + Software

| Record | Format | Retention | Source location |
|---|---|---|---|
| Source code (Git) | Git repo + commit signing | indefinite | `firmware/`, `host_tools/`, `tools/`, `tests/` |
| Build artifacts (firmware images) | binary | ≥ 10 years from last device shipped | CI artifact storage |
| SBOM per release | CycloneDX JSON | ≥ 10 years | CI artifacts |
| CI logs | text | ≥ 2 years | GitHub Actions |
| Specifications + design docs | Markdown | ≥ 10 years from EoL | `docs/` |
| Coordination + task trail | Markdown | indefinite (legal evidence) | `COORDINATION.md` |
| Clean-room defense binder | Markdown | indefinite | `docs/CLEAN_ROOM_DEFENSE_BINDER.md` |

### 2.2 Regulatory (IVDR + ISO 13485)

| Record | Retention | Standard reference |
|---|---|---|
| EU Declaration of Conformity | ≥ 10 years from last device placed on market | IVDR Art 10(8) |
| Technical documentation | ≥ 10 years | IVDR Art 10(8) |
| Notified Body certificates | indefinite | per NB |
| Risk management file | ≥ 10 years | ISO 14971 |
| Software lifecycle records | ≥ 10 years | IEC 62304 |
| Clinical performance evaluation report | ≥ 10 years from last device | IVDR Annex XIII |
| PMS reports + PSURs | ≥ 10 years | IVDR Art 78 |
| Vigilance reports + FSCAs | ≥ 10 years from incident | IVDR Art 87 |
| UDI database records | ≥ 10 years | IVDR Annex VI |
| GSPR conformity records | ≥ 10 years | IVDR Annex I |

### 2.3 Manufacturing + Quality

| Record | Retention |
|---|---|
| Device History Record (DHR) per unit | ≥ 10 years from manufacturing |
| Calibration adapter usage log | ≥ 10 years |
| First-Article Inspection report | indefinite |
| Process qualification records | indefinite |
| Supplier qualification dossier | ≥ 10 years from last purchase |
| Supplier audit reports | ≥ 10 years |
| Quality Agreements (signed) | ≥ 10 years after termination |
| Non-conformance reports + CAPA | ≥ 10 years |
| Internal audit reports | ≥ 10 years |
| Management review minutes | indefinite |

### 2.4 Clinical

| Record | Retention |
|---|---|
| Clinical study protocol + amendments | ≥ 25 years (per ISO 14155 §6.8) |
| Clinical study report | ≥ 25 years |
| Source documents (anonymized) | ≥ 25 years |
| Clinical Performance Evaluation Report | ≥ 10 years from last device |
| Stability study reports | ≥ 10 years from last lot expiry |

### 2.5 Service + Field

| Record | Retention |
|---|---|
| Service ticket + RMA | ≥ 10 years from last service |
| FRU replacement records | ≥ 10 years |
| Field calibration records | ≥ 10 years |
| Customer complaint records | ≥ 10 years |
| Field Safety Notices issued | ≥ 10 years |

### 2.6 GDPR + Privacy

| Record | Retention |
|---|---|
| DPIA + reviews | indefinite (key compliance evidence) |
| Subject access request log | ≥ 3 years per local law |
| Data breach register | indefinite |
| Sub-processor list (versions) | indefinite |
| Consent records (clinic-side, not on device) | per clinic policy |
| Anonymized telemetry | ≥ 5 years for trend analysis, then aggregate-only |

### 2.7 Cybersecurity

| Record | Retention |
|---|---|
| CVE response records | ≥ 10 years |
| Penetration test reports | ≥ 10 years |
| Security incident reports | ≥ 10 years |
| Signing key generation / rotation logs | indefinite |
| Audit log dumps (cloud-side) | ≥ 7 years |

### 2.8 Legal + Corporate

| Record | Retention |
|---|---|
| Founding documents | indefinite |
| Shareholder + cap table records | indefinite |
| Investor agreements | indefinite |
| Distribution agreements | indefinite |
| Employment contracts | per local labour law (≥ 10 years post-termination typical) |
| Litigation files | indefinite or per counsel |
| Insurance policies | ≥ 10 years after expiry |
| Tax records | per local tax law (≥ 10 years typical) |

### 2.9 Adriano-specific (litigation-hold candidates)

| Record | Retention reason |
|---|---|
| Employment contract with goodscare | Defense evidence |
| Termination notice | Establish timeline |
| Polaris UK distribution agreement | Establish scope |
| All correspondence relating to disputes | Standard hold |
| Snapshots of repository at significant dates | Defense evidence (hash + notarize) |
| LLM session transcripts (if available) | Audit trail |

## 3. Storage and Access Controls

- Source code: Git server with commit signing + access controls
- Regulatory documents: QMS database (TBD) with versioning
- Manufacturing records: MES database (per CM)
- Clinical data: 21 CFR Part 11-compliant repository (if applicable)
- Cybersecurity: SIEM + immutable log store
- Financial/legal: separate locked repository

## 4. Disposal

When the retention period ends:

- Electronic records: secure deletion per NIST SP 800-88 Rev 1
- Paper records: cross-cut shredding
- Backup tapes: overwritten or destroyed
- Disposal logged in the QMS

## 5. Litigation Hold

When a litigation hold is in force (per counsel notice):

- **No record under the hold may be deleted** until hold release.
- Routine retention countdowns are paused.
- Hold scope is defined in writing by counsel + acknowledged by
  Adriano and Polaris QA.

## 6. Review

This schedule is reviewed annually by Polaris RA and updated for:

- Regulation changes
- New record categories introduced
- Audit findings
- Litigation outcomes

## 7. Open Items

- [ ] Select QMS database tool
- [ ] Configure record-retention engine
- [ ] Acknowledge active litigation holds
- [ ] Annual schedule review entry
