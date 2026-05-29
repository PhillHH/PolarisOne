# Phoenix Cartridge Stability Study Protocol

**Standards:** CLSI EP25-A, ISO 23640, IVDR Annex I §1, §6.
**Status:** Template — instantiate per cartridge family.

## 1. Purpose

Determine the **claimed shelf-life** of Phoenix cartridges under
normal and accelerated storage / transport conditions. Stability
results support:

- Expiration date on cartridge label
- Storage condition labeling per IVDR Annex I §20
- Transport condition labeling
- In-use stability (after opening or reconstitution)
- On-board stability if the cartridge is multi-use (not applicable to
  Phoenix's single-use cartridges)

## 2. Cartridge Variants Covered

| Variant | Assay | Storage temp claim | Transport temp claim |
|---|---|---|---|
| [____] | [CRP / TSH / PSA / ...] | 2–8 °C / 18–25 °C | per spec |

## 3. Study Design

### 3.1 Real-time Stability

| Parameter | Value |
|---|---|
| Storage condition | per labeling (e.g. 4 °C) |
| Time points | 0, 1, 3, 6, 9, 12, 18, 24 months (extend per planned shelf-life) |
| Sample size | ≥ 5 lots × 3 cartridges per time point |
| Acceptance | All performance characteristics within spec at endpoint |

### 3.2 Accelerated Stability

| Parameter | Value |
|---|---|
| Storage condition | 30 °C / 60% RH (ICH Q1A model) |
| Time points | 0, 1, 3, 6 months |
| Sample size | ≥ 3 lots × 3 cartridges per time point |
| Acceptance | Used for shelf-life prediction; Arrhenius extrapolation per CLSI EP25-A |

### 3.3 Transport Stability

| Parameter | Value |
|---|---|
| Conditions | Per IATA/ADR cold-chain profile + thermal cycling |
| Time | Simulation of 5-day transport in cold + 5-day at ambient |
| Sample size | ≥ 3 lots × 3 cartridges per condition |
| Acceptance | No change in performance characteristics |

### 3.4 In-use Stability

| Parameter | Value |
|---|---|
| Condition | Pouch opened, cartridge held at ambient for 1 / 4 / 8 / 24 h before use |
| Sample size | ≥ 3 lots × 3 cartridges per time point |
| Acceptance | Performance within spec |

### 3.5 Stress

Optional stress conditions to characterize failure modes:

- Freeze-thaw cycles (3, 5 cycles)
- High humidity (40 °C / 75% RH)
- Light exposure (per ICH Q1B if photosensitive)

## 4. Performance Characteristics Measured at Each Time Point

| Characteristic | Method | Acceptance criterion |
|---|---|---|
| Result accuracy | Compare to reference sample | within ±X% of t=0 |
| Precision | Within-run + between-run CV | within ±Y% of t=0 |
| Control line intensity | Reader-internal measurement | within ±Z% of t=0 |
| Cartridge NFC readability | Reader-internal | 100% success |
| Visual inspection | Manual | no leaks / no discoloration |

## 5. Data Analysis

- Plot performance vs time per lot
- Linear regression to estimate degradation slope
- Shelf life defined as the time when degradation crosses acceptance
  boundary (per CLSI EP25-A)
- Arrhenius extrapolation from accelerated to real-time

## 6. Reporting

- Stability report per cartridge family
- Submitted as part of `IVDR_TECHNICAL_DOC_INDEX.md` Annex II §6
- Updated when new lot manufacturing changes are introduced

## 7. Quality Control

- Reference sample sets traceable to international units
- Reader used for testing is from production, not engineering
- Same operator (or balanced rotation) across time points
- Blinded labelling of samples

## 8. Roles

| Role | Responsibility |
|---|---|
| Study director | Phoenix clinical lead |
| Statistician | per study size; external if needed |
| Test laboratory | Internal QC lab or accredited external |
| QA | Polaris QA sign-off |
| PRRC | Final sign-off + Annex II submission |

## 9. Records

- Raw data per time point
- Statistical analysis output
- Study report (signed)
- Retention per QMS schedule (≥ 10 years from last lot expiry)

## 10. Open Items

- [ ] Identify reference samples per assay
- [ ] Select stability storage facility (own / external)
- [ ] Lock test method per characteristic
- [ ] First-lot stability start date
- [ ] Statistician engagement
