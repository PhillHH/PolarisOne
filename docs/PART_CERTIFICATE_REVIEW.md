# DX365 Part Certificate Review

Review date: 2026-05-28

Source folder reviewed:

- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/05_IGLOO_BOM_LIEFERANTEN/lieferanten_zertifikate`

Cross-check sources:

- `Certificate of Analysis Igloo Parts[81].docx`
- `Copy of Purchase.xlsx`
- `Supplier list(3).pdf`
- `Product_Specification.pdf`
- Supplier certificate PDFs/JPGs/DOCX/XLSX/TXT files in the folder above
- Text extraction plus image previews for scanned files in `analysis/certificate_review`

## Inventory Result

The supplier certificate area contains 278 files. After SHA-256 de-duplication
there are 103 unique files.

File types found:

| Type | Count |
| --- | ---: |
| PDF | 218 |
| XLSX | 28 |
| PNG | 8 |
| DOCX | 7 |
| JPG | 7 |
| TXT | 4 |
| JPEG | 4 |
| ZIP | 2 |

There are 53 duplicate file groups. The largest duplicate sets are repeated
copies of material regulatory data sheets, A&S Power battery specs, display
datasheets, Supertek camera docs, and 3M tape docs. The duplicate folders named
`Technikal Zertifaction`, `Technikal Zertifaction 2`, and
`Technikal Zertifaction 3` mostly contain repeated copies rather than new
certificate evidence.

## Bottom Line

The folder is useful for selecting parts and understanding supplier history,
but it is not enough for a production-ready clone certification package.

What is usable:

- ESP32-S3-WROOM-1 has CE and FCC modular approval files.
- Espressif ISO 9001 appears current through 2027-04-29.
- ARRK ISO 14001 appears current through 2026-12-21.
- Battery safety evidence exists for an A&S/Dongguan AS18650-class cell/pack and
  for EEMB/Shuda alternatives.
- Several plastics, tapes, screws, and labels have RoHS/REACH or regulatory data
  evidence.

Main gaps:

- No final device CE/RED/EMC/safety certificate for the clean-room clone.
- No transferable medical/IVDR approval for a new firmware/hardware clone.
- Many supplier ISO certificates are expired as of 2026-05-28.
- Several files are datasheets or internal QC documents, not certificates.
- Battery, camera, display, PCB, USB cable, and material compliance must be
  re-confirmed against the exact final production part numbers and batches.

## Certificate Matrix

| Part / group | BOM or candidate item | Evidence found | Status on 2026-05-28 | Risk / action |
| --- | --- | --- | --- | --- |
| MCU / radio module | ESP32-S3-WROOM-1 | CE certificate, FCC grant, Wi-Fi certification, Espressif ISO 9001 | Strong module evidence. Espressif ISO valid to 2027-04-29. | Final product still needs EMC/RED/FCC integration assessment, especially antenna, enclosure, cabling, and coexistence. |
| Older MCU reference | ESP32-WROOM-32D | CE/FCC/Wi-Fi certificates | Not applicable for the two ESP32-S3-WROOM design unless the part changes. | Do not count WROOM-32D certificates for an S3 design. |
| Display module | QT021WVC02-B1323A / ER-TFT021 family | Production specification and EastRising/LilyGo datasheets | Useful specification only; no independent current product certificate confirmed. | Request current RoHS/REACH, display module CoC, and supplier ISO for exact panel and touch variant. |
| Camera module | Supertek SHWX01 / OV2686-family candidate | Module drawing, quality control document, manufacturer agreement, Supertek/Caiyun ISO 9001 image | ISO certificate found is expired; drawing/QC docs are not compliance certificates. | Request current ISO 9001, RoHS/REACH, optical/electrical spec, and batch CoC. Also resolve OV2686 vs OV9281 conflict before PCB lock. |
| Battery current BOM | AS-18650-2600-119, 3.7 V, 2600 mAh, 9.62 Wh | A&S spec dated 2024-05-06, CB/IEC 62133 certificate for AS18650-class cell/pack, A&S/Dongguan Data ISO 9001 | Product safety evidence exists; A&S/Dongguan ISO appears expired on 2025-11-28. | Get current IEC 62133/CB, UN38.3, MSDS/SDS, transport declaration, and ISO for the exact protected pack with NTC and cable. |
| Battery alternatives | EEMB LIR18650-PCM-NTC-LD-A14525, Shuda INR18650-32E | CB, IEC 62133 reports, UN38.3 reports, MSDS/IATA files | Good alternative evidence, but not automatically valid for the selected AS Power pack. Some reports are old. | Use only if the final BOM changes to the exact certified pack/cell. Refresh shipping docs before transport. |
| Charger / power IC | BQ24296/BQ24297-style charger inferred from firmware/source evidence | No dedicated part certificate package found in supplier cert folder | Missing as a part package. | Need exact IC part number, datasheet, RoHS/REACH, and supplier declaration if used on final PCB. |
| Main display PCBA | DXR.004.20.00 AS MAIN DISPLAY PCBA-B, FR4, PCBWay | PCBWay/JDB/Jiechuang ISO 9001 and ISO 13485 images/PDFs | Key certificates appear expired: ISO 13485 entries expire 2025-12-11 or 2026-04-25; ISO 9001 entries expire 2024-11-08 or 2025-11-28. | Request renewed PCBWay/JDB/Jiechuang ISO 9001/13485 and board-level CoC for final production run. |
| Flexible PCB | DXR-EG-004 FLEXIBLE PCB-A, polyimide, PCBWay | Same PCBWay/JDB/Jiechuang supplier certificates | Same as PCB group. | Request flex-specific material stack, UL flammability, RoHS/REACH, IPC class, and production CoC. |
| Bottom PCBA | DXR.005.00.AS BOTTOM PCBA-B, FR4, PCBWay | Same PCBWay/JDB/Jiechuang supplier certificates | Same as PCB group. | Request current ISO, full assembly CoC, RoHS/REACH, and test report for the final assembly. |
| Enclosure top / bottom | ALBIS ALCOM PWL material via ARRK | TDS/material documents; ARRK ISO 9001 and ISO 14001 | ARRK ISO 9001 expired on 2024-08-11. ARRK ISO 14001 valid to 2026-12-21. Material certificates incomplete. | Request current ARRK ISO 9001 plus current material RoHS/REACH/SVHC and batch CoC. |
| Aperture / chassis plastic | Sabic Cycoloy C1200HF PC+ABS via ARRK | Regulatory Data Sheet, material docs, ARRK ISO files | Material regulatory evidence found; supplier ISO 9001 expired. | Refresh Sabic RDS/RoHS/REACH/SVHC and ARRK ISO 9001 for production. |
| LED ring plastic | CHI MEI WONDERLITE PC-110 | TDS, RoHS test report, restricted substance self declaration, SVHC bulletin, SDS | Evidence exists but some files are from 2022 and SVHC bulletin was time-limited. | Request current RoHS/REACH/SVHC declaration and batch material CoC. |
| Anti-slider silicone | Wynca XHG silicone, 55 Shore A | TDS/material sheet with RoHS-related text | Weak certificate evidence. | Request current RoHS/REACH/SVHC, biocompatibility if applicable, and batch CoC. |
| 3M double coated tape | 3M 9731 | Product data sheet, regulatory data sheet, 3M ISO 9001 files | Regulatory data useful; 3M ISO certificates found are expired in 2020/2021. | Request current 3M ISO/cert package and current RDS for exact tape. |
| 3M VHB tape | 3M GPH-060GF | Product data sheet, regulatory data sheet, 3M ISO files | Same as 3M group. | Refresh RDS and supplier certification for final batch. |
| Color chart adhesive | 3M 93020LE / 468MP references | Product data and regulatory sheets | Useful, but exact adhesive choice must be locked. | Request current RoHS/REACH/SVHC and batch CoC for exact adhesive. |
| Label | Brady B-423 / THT-19-423-1 | Technical data and RoHS list references | Useful material evidence; not a final label CoC. | Request exact label stock CoC, RoHS/REACH, and print process compatibility. |
| Screws | Screwerk STP/STM screw references | RoHS/REACH declarations dated 2020 | Evidence exists but old, and some suffixes differ from BOM variants. | Verify exact screw part number suffix and request current declaration. |
| Metal weight | DC01 + ZE 50/50 P DIN EN10152, Severstal | EN 10204:2004 2.2 quality/test certificate, date 2019-02-27 | Old batch certificate, useful historical evidence only. | Request current material certificate for the final batch and coating. |
| Color chart plates | Quantes package / color charts | Quantes ISO 9001 certificate, product/color chart docs | Quantes ISO 9001 certificate expired on 2020-12-31. | Request current ISO and batch-specific color chart calibration/traceability data. |
| USB cable | Saiqiao / generic data line | CE EMC certificate dated 2019-05-15, RoHS attestation dated 2017-12-21, FC/FCC-style image | Generic and old; may not match final cable. | Select exact USB-C cable and request current CE/RoHS/REACH. Do not rely on generic old "data line" certificates. |
| Assembly tools | HOTO / screwdriver files | Tool certificates | Not a device component certificate. | Keep separately for factory equipment records only. |
| STMicroelectronics components | STMicro ISO 9001 file | ST ISO 9001 valid 2021-08-21 to 2024-08-20 | Expired and only supplier-level. | Only relevant if ST parts are in final BOM; request current certs through distributor. |

## Expired Or Stale Items To Refresh First

Highest priority refresh list:

1. PCBWay/JDB/Jiechuang ISO 9001 and ISO 13485 certificates.
2. A&S Power / Dongguan Data ISO 9001 and exact battery pack safety/shipping
   documents.
3. Supertek/Caiyun ISO 9001 plus exact camera module RoHS/REACH and CoC.
4. Quantes ISO 9001 and color chart traceability/calibration package.
5. ARRK ISO 9001 and exact molded-part batch CoCs.
6. 3M current ISO/regulatory sheets for exact adhesive/tape part numbers.
7. USB cable current CE/RoHS/REACH for the exact cable in the final kit.

## Not Certificates

The following document types appear in the folder and are helpful, but should
not be treated as certification evidence by themselves:

- Datasheets and production specifications
- Product drawings
- Supplier agreements
- Internal QC instructions
- SIP/SOP process sheets
- Purchase spreadsheets
- Packaging drawings/specifications
- Screenshots or marketing copies without certificate number, issuer, scope,
  issue date, and validity

## Certification Implication For A Clone

These files do not let a new DX365-compatible clone inherit the original
product certification. A clean-room clone with new firmware, changed PCBs, new
module integration, changed enclosure routing, or changed LED/camera/display
implementation must be validated as its own product.

Minimum expected certification work for a serious clone:

- EMC and radio testing for the complete device.
- RED/FCC integration review for the ESP32-S3-WROOM modules.
- Electrical safety review for charging, battery, USB-C, insulation, and thermal
  behavior.
- Battery transport package review with UN38.3/MSDS/IATA documents for the exact
  pack.
- RoHS/REACH/SVHC supplier declarations for every final BOM item.
- If positioned as an IVD/medical device: independent IVDR/quality/regulatory
  work for the new product identity, firmware, risk file, validation, labeling,
  and manufacturing process.

## Recommended Production Certificate Checklist

Before buying or building final clone hardware, lock every final BOM line and
request this package per part:

- Exact manufacturer name, exact part number, and revision.
- Certificate number, issuer, issue date, and validity date.
- RoHS 2011/65/EU plus amendments, REACH/SVHC current list declaration.
- Batch CoC or CoA for production lots.
- ISO 9001 certificate for supplier/manufacturer; ISO 13485 if claiming medical
  manufacturing relevance.
- Safety or transport test reports where applicable: IEC 62133, UN38.3, MSDS/SDS,
  IATA/air transport for batteries.
- Material or flammability information for plastics, tapes, labels, and PCB
  laminates.
- Final device test reports after assembly: EMC, RED/radio, safety, thermal, USB
  power, and battery charge/discharge validation.

## Practical Conclusion

The certificate folder is good enough to support a prototype sourcing plan and
to identify historical DX365 supplier choices. It is not good enough as a
current compliance package for production in 2026.

For firmware development, these certificates do not block prototype bring-up.
For sales, clinical use, or shipment as a finished device, the clone needs a new
certification and supplier-document refresh.
