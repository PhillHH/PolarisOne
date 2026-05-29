# Polaris One — Analytical Performance Validation Plan (Template)

**Document id:** PO-APV-001
**Date:** 2026-05-29
**Status:** Template for sign-off; numeric acceptance criteria are
per-assay and filled in with the cartridge developer.
**Regulatory basis:** IVDR (EU) 2017/746 Annex I §9.1 (analytical
performance) and Annex XIII Part A §1.2; methods follow public CLSI
Evaluation Protocols (EP05/EP06/EP07/EP09/EP15/EP17).

> Scope boundary: analytical performance is a property of the **assay +
> cartridge + Polaris One reader** system. This plan covers the parameters
> the reader/measurement chain influences and the per-assay studies needed
> to claim a measuring range. It is distinct from — and cross-references —
> `CLINICAL_STUDY_PROTOCOL.md` (clinical performance),
> `STABILITY_STUDY_PROTOCOL.md` (shelf/in-use stability) and
> `IVDR_SOFTWARE_VALIDATION_PLAN.md` (IEC 62304 software).
>
> Clean-room: original template built from public IVDR/CLSI standards.

---

## 1. Objectives

Establish, per quantitative assay, the analytical performance claims:

1. Limit of Blank / Detection / Quantitation (LoB / LoD / LoQ).
2. Precision (repeatability and within-laboratory / intermediate).
3. Linearity and the analytical measuring range (AMR).
4. Trueness / bias (recovery vs. reference material or method).
5. Analytical specificity — interference and cross-reactivity.
6. High-dose hook (prozone) behaviour for sandwich immunoassays.
7. Reader-to-reader reproducibility and lot-to-lot consistency.
8. Sample-type / matrix equivalence.

For qualitative assays, replace 1–4 with C50/cutoff agreement, LoD at the
cutoff, and positive/negative percent agreement.

## 2. Reader-side contributions to validate

The Polaris One measurement chain feeds these claims; map each to the
firmware that must be locked first (see `REQUIREMENTS_TRACEABILITY.yaml`):

| Reader contribution | Module | Req |
|---|---|---|
| Signal→concentration transform (5PL + inverse) | phx_concentration | PO-REQ-002/003 |
| Multi-stage calibration correction | phx_cal_correct | PO-REQ-004 |
| Baseline/smoothing/deconvolution of the line signal | phx_signal_filters, phx_deconv | PO-REQ-005/006 |
| ROI auto-location | phx_roi_detect | PO-REQ-007 |
| Optical colour calibration + drift gate | phx_color_chart | PO-REQ-008 |
| Frame-quality rejection (prevents bad-frame results) | phx_image_quality | PO-REQ-009 |

These must be frozen (version-pinned) for the duration of a validation
run; any firmware change to a value-influencing module invalidates the
affected studies.

## 3. Study designs

### 3.1 LoB / LoD / LoQ — CLSI EP17
- **LoB:** ≥ 60 blank measurements across ≥ 4 reagent lots / ≥ 3 days;
  LoB = 95th percentile of blank signal (parametric or non-parametric).
- **LoD:** low-level samples near the expected LoD, ≥ 60 results;
  LoD = LoB + 1.645·SD(low).
- **LoQ:** lowest concentration meeting a predefined total-error /
  imprecision goal (e.g. CV ≤ 20 %). Confirm LoQ ≥ LoD.
- Acceptance: LoD ≤ [assay claim]; LoQ ≤ lowest reportable value.

### 3.2 Precision — CLSI EP05-A3
- Design: 20 days × 2 runs/day × 2 replicates, ≥ 3 concentration levels
  (low near LoQ, medium near cutoff/medical decision point, high).
- Report repeatability (within-run) and within-laboratory SD/CV with
  variance components (day, run, replicate).
- Acceptance: CV ≤ [assay goal] at each level (e.g. ≤ 10 % at medical
  decision points; ≤ 20 % near LoQ).

### 3.3 Linearity & measuring range — CLSI EP06
- ≥ 5 (preferably 7–9) levels spanning the claimed AMR, made by admixing
  high + low pools; 3–4 replicates each.
- Fit observed vs. expected; assess best-fit polynomial order; deviation
  from linearity within allowable error.
- Output: the AMR endpoints and the dilution protocol for over-range
  samples. Cross-check against the on-device 5PL inverse domain (signals
  above the upper asymptote return the `above_curve` sentinel).

### 3.4 Trueness / bias — CLSI EP15 / EP09
- Where a certified reference material or higher-order method exists:
  recovery study + bias estimate with confidence interval.
- Where none exists: method comparison (§3.7) supplies trueness evidence.

### 3.5 Interference — CLSI EP07
- Endogenous: haemoglobin, bilirubin (conjugated/unconjugated),
  triglycerides/lipemia, total protein, at clinically relevant spiked
  levels; paired-difference design, interference flagged at > allowable
  bias.
- Exogenous: common drugs / additives relevant to the analyte and sample
  matrix (e.g. anticoagulants EDTA/heparin/citrate).
- Reader note: the hemoglobin/colour references from the 11-strip chart
  (phx_color_chart, PO-REQ-008) support flagging optical interference.

### 3.6 Cross-reactivity / analytical specificity
- Structurally related analytes, isoforms, and high-prevalence
  co-analytes spiked at high physiological levels; report % cross-reaction.

### 3.7 Method comparison — CLSI EP09
- ≥ 40 (preferably ≥ 100) patient samples spanning the AMR vs. a
  predicate / reference method.
- Passing-Bablok regression + Bland-Altman bias plot; report slope,
  intercept, and bias at medical decision points with CIs.

### 3.8 High-dose hook (prozone)
- For sandwich-format assays: a dilution series well above the AMR to
  confirm signal does not fold back into the reportable range, or that
  the firmware flags suspected hook. Mandatory before release.

### 3.9 Reader-to-reader & lot-to-lot
- ≥ 3 reader units × ≥ 3 cartridge lots × ≥ 3 levels; nested ANOVA for
  reader and lot variance components.
- Acceptance: added imprecision from reader/lot within the total-error
  budget. Lot-specific calibration enters via phx_cal_correct /
  cartridge-metadata 5PL.

### 3.10 Sample-type / matrix equivalence
- If multiple matrices are claimed (serum, plasma, venous/capillary whole
  blood): paired comparison across matrices; define matrix-specific claims
  or equivalence.

### 3.11 Carryover / robustness (reader/optics)
- LFT cartridges are single-use, so sample carryover is N/A; instead
  verify **optical carryover / drift**: repeated high-then-low cartridge
  reads with the color-chart drift gate (phx_color_chart) staying within
  its 10 % limit. Include vibration/orientation and ambient-light
  robustness checks tied to the image-quality gate (phx_image_quality).

## 4. General requirements

- **Samples:** prefer native patient samples; spiked/contrived only where
  native low/high levels are unobtainable, documented as such.
- **Lots:** ≥ 3 reagent/cartridge lots for claims that support release.
- **Environment:** per the operating range (5–35 °C); include a
  temperature-edge subset.
- **Firmware:** record the exact reader firmware version + calibration
  IDs with every dataset (audit log, phx_audit_log, supports this).
- **Data integrity:** results captured via the host envelope / logs export
  (`phx_logs_export`), timestamped against a valid RTC (phx_rtc).

## 5. Statistical & acceptance framework

- Pre-define total allowable error (TEa) per assay; derive imprecision and
  bias budgets from it.
- All claims reported with 95 % confidence intervals.
- A study fails if the lower bound of the claim CI crosses the acceptance
  threshold; re-run only with a documented root cause.

## 6. Deliverables

- One **Analytical Performance Report** per assay, feeding IVDR Annex II
  technical documentation §6.1 (performance evaluation).
- Raw datasets + analysis scripts retained per `RECORDS_RETENTION_SCHEDULE.md`.

## 7. Open items

- [ ] Per-assay TEa and numeric acceptance criteria (with cartridge dev).
- [ ] Predicate/reference method selection per assay (§3.7).
- [ ] Reference materials availability (§3.4).
- [ ] Sample-matrix claims to support at launch (§3.10).
- [ ] Cannot start until A-02 (camera) is confirmed and a real capture
      path replaces the synthetic frame — analytical data must come from
      real optics on final hardware.
