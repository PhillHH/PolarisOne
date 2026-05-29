# Phoenix Reader — Patent Freedom-to-Operate (FTO) Analysis Template

**Status:** Template — populate with actual patent landscape analysis.
**Owner:** Polaris IP counsel + Phoenix engineering.

## 1. Purpose

FTO analysis verifies that Phoenix's design can be commercialized in
the target markets without infringing third-party patents in force.
Combined with the `CLEAN_ROOM_DEFENSE_BINDER.md`, the FTO supports:

- Pre-commercialization risk assessment
- Investor due-diligence
- Litigation defense
- IP strategy (file own / license / design around)

This template is **not** a substitute for actual patent counsel
opinion. It is the structured artefact in which that opinion is
documented.

## 2. Scope

| Dimension | Value (template) |
|---|---|
| Product | Phoenix IVD Reader (hardware + firmware) |
| Target markets | EU + UK + USA + Switzerland |
| Time horizon | 5 years from commercial launch |
| Technology areas analyzed | LFT imaging, lateral-flow analysis, ESP32-S3-based diagnostic instruments, NFC cartridge ID, 5PL math, time-resolved fluorescence, kinetic LFT, IVD measurement pipelines, optical calibration, OTA secure update |

## 3. Search Strategy

| Step | Action | Database |
|---|---|---|
| 1 | Define search keywords | Internal |
| 2 | Search by classification | CPC: G01N33/543, G01N21/01, G01N21/27, G01N21/64 |
| 3 | Search by IPC | IPC: G01N |
| 4 | Search by assignee (key players) | Espressif, OmniVision, Sitronix, NXP, Roche, Abbott, Siemens Healthineers, Quidel, Sysmex, Tigsun, etc. |
| 5 | Forward + backward citation analysis | Espacenet + Patentscope + USPTO |
| 6 | Filter active vs expired | Confirm grant + maintenance + jurisdiction |
| 7 | Score relevance | Per claim mapping |

## 4. Claim Mapping Worksheet

For each potentially relevant patent, document:

| Field | Value |
|---|---|
| Patent number | [e.g. EP1234567B1] |
| Title | [____________________] |
| Priority date | [____________________] |
| Expiry date | [____________________] |
| Jurisdiction(s) | [EU / UK / US / DE / etc.] |
| Assignee | [____________________] |
| Independent claim(s) reviewed | Claim 1, 8, 15 |
| Phoenix feature analyzed | e.g. "ROI-based peak detection" |
| Mapping result | (1) Not infringed (feature absent) / (2) Possibly infringed (need design-around or license) / (3) Clearly infringed |
| Recommended action | [Avoid / License / Design-around / Challenge validity] |
| Counsel opinion ref | [memo + date] |

## 5. Known Patent Landscape (preliminary, non-exhaustive)

(Below is **illustrative** — replace with real search output.)

| Area | Likely active assignees |
|---|---|
| Lateral-flow image analysis | Becton Dickinson, Abbott, Siemens Healthineers |
| Quantitative LFT readers | Quidel, Cellmic, Sysmex |
| NFC-tagged disposable cartridges | Roche, Siemens, Hach |
| 5PL fitting in immunoassay readers | several academic + industry (mostly off-patent, the math itself is public domain) |
| TRF lanthanide fluorimetry | Wallac (PerkinElmer) — many patents now expired |
| Kinetic LFT (real-time) | newer entries — careful review needed |
| ESP32-S3 + camera | Espressif's own platform; no IVD-specific blocking patents expected |
| Cartridge metadata + cloud audit | several IT-platform patents — design-around feasible |

## 6. Phoenix Mitigation Strategies

| Risk type | Strategy |
|---|---|
| Pre-grant published applications | Monitor weekly; oppose if relevant |
| Granted patent in EU | Counsel opinion → design-around or seek license |
| Granted patent in US (large market) | Same as EU |
| Standard-essential patents | FRAND license via standards consortium |
| Expired patents | No action; document expiration |

## 7. Phoenix Own Patents Strategy

Phoenix may file its own patents on novel contributions, including:

- ROI-based control/test peak detection with rolling-baseline correction
- 5-stage measurement-LED illumination sequence with synchronized
  camera trigger
- Clean-room methodology process (potentially as trade secret only)
- Cartridge metadata V4 binary schema (likely trade secret)
- Reader-display dual-MCU OTA protocol with DXIM framing

For each candidate, run a novelty + inventive-step assessment before
filing.

## 8. FTO Review Cadence

- **Quarterly** patent landscape monitoring (Polaris IP counsel)
- **Pre-release** full FTO opinion before each major product release
- **Pre-investment** FTO disclosure to investors / partners
- **Pre-export** confirm FTO in any new target market

## 9. Investor / Due-Diligence Disclosure

A summary FTO report (anonymized) is included in the investor data
room. The summary states:

- Search scope + date
- Counsel name + qualifications
- Number of patents analyzed
- Categorical conclusion: clear / clear-with-conditions / requires action
- Outstanding risk items + mitigation status

## 10. Records

- FTO search records: ≥ 10 years
- Counsel opinions: per attorney-client privilege rules
- Design-around documentation: integrated into design history file
- License agreements: indefinite

## 11. Open Items

- [ ] Engage external patent counsel
- [ ] Conduct first comprehensive search
- [ ] Document baseline FTO opinion
- [ ] Set up quarterly monitoring tool
- [ ] Define Phoenix patent-filing strategy
- [ ] Decide trade-secret vs patent for cartridge schema
