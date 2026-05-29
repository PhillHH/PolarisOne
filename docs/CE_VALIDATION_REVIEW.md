# DX365 CE Validation Folder Review

Review date: 2026-05-28

Reviewed source folder:

- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/07_IGLOO_IVDR_CERTIFICATION/ce_mark_releases`

Generated analysis files:

- `analysis/ce_validation_review/ce_validation_inventory.csv`
- `analysis/ce_validation_review/ce_validation_inventory.json`
- `analysis/ce_validation_review/ce_validation_text_samples.json`
- `analysis/ce_validation_review/ce_validation_keyword_hits.json`
- `analysis/ce_validation_review/previews/`

## Inventory

The CE validation folder contains 112 files, 110 unique by SHA-256. The folder
size is about 137 MB.

| Type | Count |
| --- | ---: |
| PDF | 87 |
| DOCX | 7 |
| DOC | 4 |
| XLSX | 4 |
| MHT | 3 |
| ZIP | 2 |
| PNG | 1 |
| JPG | 1 |
| MP4 | 1 |
| XLS | 1 |
| no extension | 1 |

Top-level areas:

| Area | File count |
| --- | ---: |
| Reader Validation | 39 |
| Documents shared | 20 |
| Release 1 v 1 - 1.0.0 Documents | 15 |
| Release 1 v 3 - 1.1.0 Documents | 9 |
| Release 1 v 4 - 1.1.1 AB Documents | 8 |
| Release 1 v 5 - 1.2.0 AC Documents | 7 |
| Risk Management | 5 |
| IVDR | 3 |
| Other root files and single releases | 6 |

Only two duplicate groups were found:

- `Reader Validation/RED/KIWA 190200160 002 ver 1.00.pdf` duplicates
  `Reader Validation/RED/KIWA 190200160 001 Ver 3.00.pdf`.
- `Reader Validation/RED/ManualREDCertificationfile.pdf` duplicates the RED
  application package manual.

## Main Conclusion

This folder is a real historical CE/validation package for the original Igloo
R1.0 reader family. It contains useful declarations, test reports, software
validation reports, risk-management files, performance evaluation, and authority
registration evidence.

It does not certify a clean-room clone.

The original validation evidence is tied to the original legal manufacturer,
original hardware versions, original firmware/software, original antenna/layout
implementation, and original battery/safety configuration. Our planned
dual-ESP32-S3-WROOM architecture is a new product from a compliance point of
view.

## Legal Declarations Found

### IVDD Declaration Of Conformity

File:

- `Release 1 v 1 - 1.0.0. Documents/ExperimentX - Igloo R1.0 - Declaration of Conformity - v1.0 - 2 July 2020 (2).pdf`

Key content:

- Product: `Igloo R1.0`, including `dxCare` and `dxStudio`.
- Legal manufacturer: Experiment X Germany GmbH, Berlin.
- Directive: `98/79/EC` In Vitro Diagnostic Medical Devices.
- Classification: General IVD Medical Device, Agglutination Assay Digital
  Imaging Reader/Analyser IVD.
- GMDN code: `64179`.
- Standards listed: `EN ISO 13485:2016`, `EN ISO 14971:2012`,
  `IEC 62304:2006+A1:2015`, `ISO 15223-1:2016`.
- CE mark first affixed: July 2020.
- Signed: 2020-07-02.

Assessment:

- Useful as historical evidence of the original product's IVDD self-declaration.
- Not directly usable for a 2026 clone, especially under IVDR and with changed
  hardware/firmware.

### RED Declaration Of Conformity

File:

- `Release 1 v 3 - 1.1.0 Documents/ExperimentX - Igloo R1.0 - RED Declaration of Conformity - v1.0 - 17 Sep 2020.pdf`

Key content:

- Product: `Igloo R1.0`.
- Directive: `2014/53/EU` Radio Equipment Directive.
- Standards listed:
  - Draft `EN 300 328 v2.2.0:2017`
  - `EN 300 330 v2.2.1:2017`
  - `EN 301 489-1 v2.2.2:2019`
  - `EN 301 489-3 v2.1.1:2019`
  - Draft `EN 301 489-17 v3.2.0:2017`
  - `EN 62311:2020`
  - `IEC 61010-1`
- Notified Body: Telefication B.V., NB `0560`.
- EU-type examination certificate: `192140407/AA/00`.
- Signed: 2020-09-17.

Assessment:

- Strong evidence for the original radio implementation.
- Not transferable to a clone with different ESP32 module, antenna, PCB, flex
  cable, clocking, enclosure, firmware, or radio behavior.

## RED / Radio Validation

### EU-Type Examination Certificate

File:

- `Reader Validation/RED/RF EU type Examination/192140407AA00_final.pdf`

Key content:

- Certificate number: `192140407/AA/00`.
- Date in annex pages: 2020-11-03.
- Notified Body: Telefication, NB `0560`.
- Product description: Lateral flow test reader.
- Trademark/type: `IGLOO`, `IGLOO Reader`.
- Serial: `E0AA1912160001 FAF-191205 ES0022`.
- Hardware version: `E0AA`.
- Directive: `2014/53/EU`.
- Annex 1 verdicts:
  - Article 3.1(a), health/safety: conform.
  - Article 3.1(b), EMC: conform.
  - Article 3.2, spectrum: conform.
- The certificate states it remains valid only while the stated product remains
  compliant and equal to the assessed product.
- It also states that withdrawn/superseded standards can require investigation
  by Telefication.

Important hardware condition:

- The product contains an `ESP32-WROOM-32D` Wi-Fi/Bluetooth module certified
  under certificate `192140262/AA/00`.
- That module was excluded from some assessment because it was already
  certified.

Radio features listed:

- NFC: 13.56 MHz, maximum field strength `-12.6 dBuA/m @ 10 m`.
- Bluetooth: 2402-2480 MHz, max output `2.7 dBm EIRP`, antenna gain `3.7 dBi`.
- BLE: 2402-2480 MHz, max output `2.7 dBm EIRP`, antenna gain `3.7 dBi`.
- Wi-Fi 802.11b/g/n: 2412-2472 MHz, max output `19.9 dBm EIRP`, antenna gain
  `3.7 dBi`.

Clone impact:

- Our two-ESP32-S3-WROOM plan does not match this certificate. The old
  certificate can guide the test plan, but cannot be used as the clone's RED
  approval.

### ETSI Radio Test Report

File:

- `Reader Validation/RED/KIWA 190200160 001 Ver 3.00.pdf`

Key content:

- Test report number: `190200160 001 Ver 3.00`.
- Product: `IGLOO`.
- Applicant: Experiment X Ltd.
- Standards:
  - `EN 300 330 v2.1.1`
  - `EN 300 328 v2.2.0`, spurious emission clauses.
- Tested EUT:
  - Model: `IGLOO Reader`
  - Software: `IGLOO FW #0.15.0.900 + BL 8.1.0 + ESP 1.0.5`
  - Hardware: `E0AA`
  - Date of receipt: 2019-03-04
- Frequencies:
  - NFC: 13.56 MHz
  - BLE: 2400-2483.5 MHz
  - 802.11b/g/n: 2400-2483.5 MHz
- Antennas:
  - NFC PCB loop antenna
  - BLE L-shaped PCB antenna
  - Wi-Fi meandering PCB antenna
- Result summary: all listed clauses passed.
- Conclusion: no non-compliances.

Important modification:

- The manufacturer lowered controller clock speed to reduce radiated spurious
  emissions.
- The manufacturer added a ferrite ring around the flex cable connecting top and
  bottom PCB.

Clone impact:

- These modifications are a big warning. The original product needed specific
  clocking and ferrite/layout treatment to pass radio spurious testing. A
  dual-ESP32-S3 layout must be pre-scanned early.

### ETSI EMC Radio Report

File:

- `Reader Validation/RED/KIWA 190200160 002 Ver 2.00.pdf`

Key content:

- Test report number: `190200160 002 v2.00`.
- Product: `IGLOO`.
- Standards:
  - Final Draft `EN 301 489-1 V2.2.2`
  - `EN 301 489-3 V2.1.1`
  - Draft `EN 301 489-17 V3.2.0`
- Tested EUT:
  - Model: `IGLOO Reader`
  - Software: `IGLOO FW #0.15.0.900 + BL 8.1.0 + ESP 1.0.5`
  - Hardware: `E0AA`
  - Date of receipt: 2019-11-07
- Test results:
  - Radiated immunity: pass.
  - ESD immunity: pass.
- Conclusion: no non-compliances.

Clone impact:

- Useful acceptance pattern, not transferable certification.

## EMC Validation

### DARE EMC Report 1

File:

- `Reader Validation/EMC/DareEMCreport1.pdf`

Key content:

- Final electromagnetic compatibility test report.
- Product: Immunoassay Reader Igloo.
- Customer: ExperimentX Ltd.
- Test plan: `DXR.VAL1: EMC lab testing`.
- Standards:
  - Emission `EN 61326-1:2013`, Class B: pass.
  - Immunity `EN 61326-1:2013`, 3 Vrms / 3 V/m: pass.
  - `EN 61000-3-2:2014`: not applicable.
  - `EN 61000-3-3:2013`: not applicable.
- Tests include conducted emission, radiated emission, ESD, radiated immunity,
  EFT, surge, conducted immunity, voltage dips/interruptions.
- Conclusion: the reader meets Class B emission limits and immunity levels.
- The report states this gives presumption of conformity with EMC Directive
  `2014/30/EU` for the tested sample.

### DARE EMC Report 2

File:

- `Reader Validation/EMC/DareEMcReport2.pdf`

Key content:

- Final EMC report for radio EMC standards.
- Standards:
  - Emission `EN 301 489-1 V2.1.1`, Class B: pass.
  - Immunity `EN 301 489-17 V2.2.1`, 3 Vrms / 3 V/m: pass.
  - Basic standards include `EN 55032:2015 + AC:2016` and IEC 61000-4 tests.
- Product details:
  - Model: Igloo reader.
  - Serial: `42008500 02815648 53564952`.
  - Rating: 100-240 V through supply context in report setup.
- Conclusion: the reader meets EN 301 489-1 and EN 301 489-17 if the report's
  modifications are applied.

### Failed Quick Scan

File:

- `Reader Validation/EMC/DareQuickScanfailed.pdf`

Key content:

- Pre-compliance quick scan, not a final compliance report.
- Customer: Unitron Systems B.V.
- Product named: In Vitro scanner.
- Standard: `EN 60601-1-2:2007 + AC:2010`.
- Result: radiated emission failed.
- Report notes this was a quick scan and does not cover full compliant EMC
  testing.

Assessment:

- This is an early failed design-stage scan, not the final Igloo pass evidence.
- It is still valuable because it shows the product family had radiated emission
  risk around design iteration.

### Russian/GOST EMC Protocols

File:

- `Reader Validation/EMC/Протоколы испытаний IGLOO_reader.pdf`

Key content:

- Prototype `IGLOO_reader`.
- Protocol 1 date: 2018-12-28.
- Protocol 2 date: 2019-01-09.
- Test references include GOST/CISPR and IEC 61000-4-3-related methods.
- One extracted result states `Соответствует` (conforms).

Assessment:

- Useful historical regional EMC evidence.
- Not a substitute for EU CE testing for a clone.

## Safety Validation

### IEC 61010-1 Test Report

File:

- `Reader Validation/Safety test/60335470-001_Igloo Reader_iec61010_1.pdf`

Key content:

- Test report number: `60335470 001`.
- Issue date: 2020-03-23.
- Test lab: TÜV Rheinland LGA Products GmbH.
- Applicant: Experiment X Ltd.
- Product: electronic mobile device for professional use reading colorimetric
  in-vitro lateral flow tests.
- Trademark/model: `IGLOO`, `IGLOO Reader`.
- Rating: 5 V DC / 1400 mA.
- Standard: `IEC 61010-1:2010`.
- Test procedure: CB Scheme.
- Summary: test item passes the test specification.
- Overall size: 87 mm x 87 mm x 87 mm.
- Mass: 0.28 kg.
- Classification: Class III, internal battery or external SELV 5 V supply.
- External power supply was not included in the test scope.

Important battery note:

- The report references an approved battery:
  `EEMB Energy Power LIR 18650-PCM-NTC.LD`, 3.7 V, 2000 mAh.
- It cites CB certificate `SG PSB-BT-01184` dated 2019-04-04 and CB test report
  `211-282190069-000` dated 2019-03-28.

Clone impact:

- Our current candidate battery from the BOM/certificate review is A&S
  `AS-18650-2600-119`, 3.7 V, 2600 mAh. That is not the same safety-tested
  battery configuration as this 2020 safety report.

### IEC 61010-2-101 Test Report

File:

- `Reader Validation/Safety test/60335470-001_Iglo Reader_Attachment 3_iec61010_2_101c_2018-08-30.pdf`

Key content:

- Attachment 3 to report `60335470-001`.
- Issue date: 2020-03-23.
- Standard: `IEC 61010-2-101:2015` with `IEC 61010-1:2010`.
- Scope: particular safety requirements for IVD medical equipment.
- Product/model: `IGLOO Reader`.

### TÜV Certificates

Scanned certificates reviewed visually:

- `AK 60147962.pdf`
- `AK 60148191._0001.pdf`
- `DE_2027085.pdf`
- `DE_2027136.pdf`

Key content:

- TÜV Rheinland Certificate of Conformity:
  - `AK 60147962 0001`, report `60335470 001`, dated 2020-03-19.
  - `AK 60148191 0001`, report `60335470 001`, dated 2020-03-25.
- IECEE CB certificates:
  - `DE 2-027085`, dated 2020-03-19.
  - `DE 2-027136`, dated 2020-03-25.
- Product: Igloo Reader.
- Rating: 5 V DC, 1400 mA.
- Standards: `IEC 61010-1:2010`, `IEC 61010-2-101:2015`;
  certificate images also mention `EN 61010-1:2010` and
  `EN 61010-2-101:2017`.

Assessment:

- Strong historical safety evidence for the original Igloo Reader.
- Not valid for changed power architecture, changed battery pack, changed PCB,
  changed charger, changed enclosure, or changed production factory without
  engineering review and likely retesting.

## Hardware Configuration In The CE Package

The latest hardware PRS in the CE release area is:

- `Release 1 v 5 - 1.2.0 AC Documents/Product Requirements Specification (Hardware AC)-v2-20201215_142803.pdf`

Important old architecture details:

- Device type: Igloo Reader.
- Classification statement: IVD device, Class A via IVDR Rule 5 if embedded
  software does not interpret results in a way that changes classification.
- Battery: Li-ion 2000 mAh in the document body.
- USB-C input: 5 V, 1400 mA.
- Wireless/data: USB, Wi-Fi, Bluetooth, NFC.
- Main MCU: `STM32F446ZET6`.
- Wi-Fi/BLE module: `ESP32-WROOM-32D`.
- Camera: `SHWX01`.
- Battery fuel gauge/state of charge IC: `STC3100IST`.
- Battery charger: `BQ24296MRGER`.
- NFC IC: `ST25R95-VMD5T`.
- USB-C connector: Molex `2012670005`.
- RGB LED indication: `SK6812-RGBW-NW`.
- The hardware requirements explicitly call out compliance with:
  - RoHS
  - UL 94 material flammability for plates/PCBs
  - `EN/IEC 61010-1:2010`
  - `EN 61010-2-101:2017`
  - EMC Directive `2014/30/EU`
  - RED `2014/53/EU`
  - LVD `2014/35/EU`
  - `EN 61326-1:2013`
  - `EN 61000-3-2:2014`
  - `EN 61000-3-3:2013`
  - `EN 301 489-1 V2.1.1`
  - `EN 301 489-17 V2.2.1`
  - `EN 62311:2008`
  - `EN 300 330 v2.1.1`
  - `EN 300 328 v2.2.0`

Clone impact:

- This confirms that the old CE file is for an STM32 + ESP32-WROOM-32D reader,
  not for a two-ESP32-S3-WROOM reader.

## Software Validation

Software validation reports exist for:

- Release 1 v1: Dx Studio 1.0.0, Dx Care 1.0.0, Igloo Firmware 1.0.0.
- Release 1 v2: Dx Studio 1.0.1, Dx Care 1.0.1, Igloo Firmware 1.0.1.
- Release 1 v3: Dx Studio 1.1.0, Dx Care 1.1.0, Igloo Firmware 1.2.5.
- Release 1 v4: Dx Studio 1.1.1, Dx Care 1.1.1, Igloo Firmware 1.2.7.
- Release 1 v5: Dx Studio 1.2.0, Dx Care 1.2.0, Igloo Firmware 1.3.0.

The v5 validation report includes a requirements traceability matrix and test
summary. It reports:

- 2704 tests passed in the main summary.
- Covered areas include:
  - Power on/off.
  - Battery low handling.
  - USB connectivity.
  - Wi-Fi connectivity.
  - BLE pairing.
  - NFC read/write.
  - Firmware update.
  - Rollback/factory reset.
  - Self-test.
  - Factory control procedure.
  - Measurement flow.
  - Calibration flow.
  - Export/reporting.
  - Logs.

Assessment:

- This is excellent as a clean-room requirements checklist.
- It cannot validate our new firmware. The clone needs its own traceability
  matrix, tests, validation evidence, risk controls, and release records.

## Performance Evaluation

File:

- `Reader Validation/Performance Evaluation/20200617_Performance-Evaluation-ExpX.pdf`

Key content:

- Performance Evaluation Report, IGLOO reader / Experiment X.
- Date in revision table: 2020-06-26.
- Coordinator: fzmb GmbH.
- Standard reference: `EN ISO 13612:2002`.
- Device: electronic portable IVD medical device for professional use.
- The report evaluates whether the Igloo Reader performs as claimed.
- Material/equipment includes 3 Igloo readers from 3 different batches and
  comparison to Qiagen ESEQuant.
- Parameters include:
  - Comparison to CE-marked lateral flow assay reader.
  - Matrix effects.
  - Linearity and detection limit.
  - Intra-reader CV.
  - Inter-reader lot CV.
  - Maintenance and cleaning.
- Requirement setpoints include `R^2 >= 0.95` and CV `<= 10%`.
- Extracted result: inter-reader CV of peak height was below 10%; reported max
  real value was 9.1%.
- Cleaning/disinfection evaluation found the tested disinfectants effective for
  the tested bacteria and surfaces.

Assessment:

- Useful as a performance-validation template.
- Not reusable as proof for new optics, LEDs, camera, firmware algorithms,
  adapter geometry, or calibration method.

## Risk Management And Authority Records

Found evidence:

- Risk Management Plan.
- Risk Management Report.
- Risk Log.
- Risk Evaluation spreadsheet.
- DIMDI authority activation/registration notice.
- GMDN membership certificate.
- IVDR document matrix.

Key details:

- DIMDI customer number: `XH0000000008715`.
- DIMDI form number: `00265311`.
- DIMDI code: `DE / 0000048912`.
- GMDN Agency membership certificate for ExperimentX Germany GmbH was valid
  until 2021-07-02.
- IVDR matrix treats professional-use Class A IVD reader as self-declaration,
  while home-use and device+test combinations require more documentation and in
  some cases notified-body involvement.

Assessment:

- The records support the original technical file.
- They do not register or certify a clone, and the GMDN membership evidence is
  expired as of 2026-05-28.

## What Transfers To A Clone

Useful for engineering:

- Test plan structure.
- Standards list.
- Acceptance criteria examples.
- EMC/RED pitfalls and mitigations.
- Safety report structure.
- Software requirements and validation matrix.
- Factory QC requirements.
- Performance evaluation protocol style.
- Risk-management categories.

Not transferable as compliance proof:

- Declaration of Conformity.
- EU-type examination certificate.
- TÜV/CB safety certificates.
- EMC/RED pass results.
- Performance evaluation results.
- Software validation results.
- DIMDI registration.
- GMDN membership.

## Main Gaps For The Dual-ESP32-S3 Clone

The planned clone differs in the exact areas that matter most for CE:

- MCU/radio architecture changes from `STM32F446ZET6 + ESP32-WROOM-32D` to two
  `ESP32-S3-WROOM` modules.
- RF module certificate basis changes.
- Antenna placement, antenna count, PCB routing, enclosure, flex cables, and
  clock emissions change.
- Original RED report relied on lowered controller clock speed and ferrite on
  the top/bottom PCB flex cable.
- Original safety report used an EEMB 3.7 V 2000 mAh battery, while the current
  BOM direction uses an A&S 3.7 V 2600 mAh protected pack.
- Charger/fuel-gauge/power-path implementation may change.
- Camera, illumination LEDs, display, and optical path affect performance and
  validation.
- Firmware, update logic, measurement algorithm, metadata parser, calibration,
  and logs will be new.
- IVDD `98/79/EC` is historical; a 2026 product must be considered under current
  IVDR expectations.

## Recommended Clone CE Plan

1. Freeze intended use and claims.
2. Decide regulatory route before marketing: research/lab tool, professional
   IVD accessory, standalone IVD reader, or reader+test system.
3. Lock exact BOM, PCB layout, antennas, battery pack, charger IC, display,
   camera, cable, enclosure, and ferrites.
4. Build a CE technical file from scratch under the clone identity.
5. Use current harmonized RED/EMC standards, not only the 2019/2020 standard
   versions in the old folder.
6. Run early EMC/RED pre-scan on the dual-ESP32-S3 hardware.
7. Repeat or justify safety testing for IEC 61010-1 and IEC 61010-2-101 if the
   device is positioned as IVD/lab equipment.
8. Use the exact final battery pack for IEC 62133/UN38.3/MSDS/SDS/shipping
   evidence and charger safety review.
9. Create clone firmware requirements, risk controls, traceability, test cases,
   and validation report.
10. Re-run performance evaluation with the new camera, illumination, optics,
    firmware, calibration method, adapters, and color charts.

## Practical Verdict

For reverse engineering and clean-room product development, the CE validation
folder is extremely valuable. It tells us what the original product had to prove
and where the difficult areas were.

For legal CE marking of a clone, the folder is reference material only. The
clone needs its own RED/EMC/safety/performance/software/risk evidence before it
can be sold or used clinically as a finished device.
