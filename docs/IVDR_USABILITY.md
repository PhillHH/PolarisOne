# Phoenix Reader — Usability Engineering File

**Standard:** IEC 62366-1:2015 + IEC 62366-2:2016 guidance.
**Status:** Template / skeleton.
**Linked:** `IVDR_RISK_FILE.md`, `OPERATOR_IFU_TEMPLATE.md`.

## 1. Intended Users

| User group | Description | Skill |
|---|---|---|
| Clinical lab technician | Runs tests in a hospital or POC lab | Trained operator |
| Physician (POC) | Reads results at point of care | Read-only |
| IT operator | Manages cloud / OTA / Wi-Fi config | Tech-savvy |
| Patient | **Not an intended user** (no self-test mode) | — |
| Service technician | Repairs / calibrates the device | Trained per SERVICE_MANUAL |

## 2. Intended Use Environment

| Environment | Considered |
|---|---|
| Clinical laboratory | yes |
| Hospital ward | yes |
| Outpatient clinic | yes |
| Pharmacy | partial (depends on cartridge IVDR class) |
| Mobile health unit | yes (transportable) |
| Patient home | no |

Ambient: 18–28 °C operating, room lighting, professional workflow.

## 3. Primary Operating Functions

Per IEC 62366-1 §5.4:

| Function | User interaction |
|---|---|
| Power on | side button |
| Boot self-test | automatic, status ring shows progress |
| Wi-Fi setup | BLE provisioning OR host tool |
| Cartridge insert | mechanical slot |
| Sample application | per cartridge IFU |
| Start measurement | button on display OR host command |
| View result | display panel + audit log |
| Eject cartridge | eject button |
| Cleaning | wipe with disposable cloth |
| Firmware update | automatic if cloud-managed, otherwise via host tool |

## 4. Hazard-Related Use Scenarios

| ID | Scenario | Hazard link | Mitigation |
|---|---|---|---|
| U-01 | Operator misreads result | H-01 | Large clear text on display + ranges in IFU |
| U-02 | Wrong cartridge inserted | H-04 | NFC metadata read + assay name display |
| U-03 | Expired cartridge used | H-05 | Auto-detection + display warning |
| U-04 | Sample not applied / too little | H-01 | Control-line check + clear error message |
| U-05 | Result for wrong patient | H-02 | Mandatory patient ID entry per workflow |
| U-06 | Battery dies during test | H-09 | Low-battery warning at 20%, prevent start at 10% |
| U-07 | Reader dropped | H-08 | Drop test + IPX rating + service indicator |
| U-08 | Wi-Fi credentials leaked | H-10 | BLE provisioning gated + WPA3 minimum |
| U-09 | Untrained operator | training | First-use guided setup + training acknowledgement |

## 5. User Interface Specifications

### 5.1 Visual

- Status ring: 12-LED RGB; states defined in `LED_EFFECT_SPEC.md`.
- Display: 480×480 round IPS; minimum text height 6 mm for results.
- High contrast palette; black-on-white default.
- Color blindness: never use color as the only signal (always paired with shape/text).

### 5.2 Tactile

- Cartridge insertion confirmed by mechanical latch.
- Side button: distinct travel + click feedback.
- Touch screen: optional, not required for primary functions.

### 5.3 Auditory

- Beep on test complete (single).
- Distinct error beep (3 short).
- Mute available per user setting; never silences low-battery warning.

### 5.4 Language Support

Firmware locales: en, de, fr, es, it, pt, nl, pl, cs, sk, sl, hr, hu, ro,
bg, el, da, sv, fi, et, lv, lt, ga, mt, no, is, uk, ru, tr, sr, sq, mk,
zh, ar. `phx_i18n` wraps operator-visible firmware strings. Locale,
date format, time format, decimal style, sound, brightness, and QC date are
selectable through persisted settings. Arabic is marked right-to-left; CJK,
Cyrillic, Greek, and Arabic release builds require matching display fonts
and human translation review before market release.

## 6. Training Materials

| Material | Format | Audience |
|---|---|---|
| Quick start card | A5 card, ~6 illustrations | Operator |
| Operator IFU | This repository's IFU template | Operator |
| Online training | 10 minutes video + 5-question quiz | Operator |
| Service training | In-person + service manual | Service tech |

## 7. Formative Evaluation

Before market release Phoenix conducts:

- **Heuristic evaluation:** 3 human-factors experts using
  Nielsen heuristics.
- **Cognitive walkthrough:** End-to-end workflow with 6 representative
  users.
- **Iterative testing:** ≥ 2 rounds with prototypes; each round drives
  UI fixes.

## 8. Summative Evaluation

Final summative usability study before submission:

- Target: 15 representative users per user group.
- Tasks: all primary operating functions per §3.
- Pass criterion: 0 critical use errors; ≤ 1 minor use error per task.
- Report archived per IEC 62366-1 §5.7.

## 9. Open Items

- [ ] Recruit user-research vendor
- [ ] Finalize quick-start card design
- [ ] Locale validation by native speakers
- [ ] Formative evaluation Round 1 schedule
- [ ] Summative evaluation protocol sign-off
