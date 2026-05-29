# Reader QC Procedure + KIWA Review

Date: 2026-05-29

Inputs reviewed:

- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/06_IGLOO_ASSEMBLY_VIDEOS/Reader QC procedure.mov`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/04_IGLOO_HARDWARE/DXD_display_drawings/DXD-DV-100-00-QC-TOOLS-INSTRUCTION.pdf`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/08_IGLOO_PRODUCTION/polnische_techpack/Technical Package/01. Igloo Reader Pro - general documents/Assembly and QC instructions/03. DXD-DV-100-00-Device QC-INSTRUCTION.pdf`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/06_IGLOO_ASSEMBLY_VIDEOS/Instruction for periodic quality control .pdf`
- KIWA / Telefication reports under `07_IGLOO_IVDR_CERTIFICATION/` and copied production packs.
- Internal QC cartridge certificates under `08_IGLOO_PRODUCTION/qc_zertifikate_intern/`.

## Video Facts

`Reader QC procedure.mov` is 4:27.8, 2058 x 1156, H.264, created 2023-04-03.
The UI title is `QC tool for DX365 reader 1.0`. The video shows a PyCharm/Python
station app controlling a reader over USB while the operator inserts adapters,
flips USB-C, presses buttons, and confirms visual checks.

Temporary review frames were extracted to `/private/tmp/dx365_qc_frames/`. The
existing repo frame set also contains `analysis/video_review/frames/Reader_QC_proceduremov_*.jpg`.

## Filmed QC Tool Steps

| # | Tool row / observed action | Evidence from MOV | Polaris firmware status |
|---|---|---|---|
| 1 | Scan bar code on bottom PCB | Text field filled, checkbox passes | Gap: no factory session model for PCB barcodes yet |
| 2 | Scan bar code on top PCB | Same barcode field style, checkbox passes | Gap: no top/display PCB serial binding |
| 3 | Scan bar code on camera PCB | Third barcode field, checkbox passes | Gap: no camera PCB serial binding |
| 4 | Go to reader assembly step | Separator/instruction row before firmware upload | Gap: host tool should preserve operator-gated assembly checkpoints |
| 5 | Reader firmware upload / top PCB upload | Button `Reader firmware upload`; terminal shows erase/write/hash verify and `Reader firmware uploaded successfully` | Partial: OTA/upload architecture exists; not packaged as a one-click factory-flash step, display-side upload not clearly separated |
| 6 | Insert white side of adapter | Terminal: insert calibration cartridge with White plate, wait for cartridge, progress reaches 100% | Partial: calibration path exists, but runtime still uses defaults/stubs until real image capture is wired |
| 7 | Insert coloured side of adapter | Terminal: Multi-coloured plate, progress bars, chart images/geometry vectors/R2 values | Partial: `phx_color_chart` solver exists; factory flow does not yet capture/solve/store real adapter metrics |
| 8 | Check all LED on ring are white | Reader ring glows white; checkbox later passes; terminal `LED ring is OK` | Partial: LED engine exists; real GPIO/current-driver config and operator confirmation still need final factory wiring |
| 9 | Start flipped over USB test | Tool instructs `Turn USB-C cable and take it back`; operator disconnects/reconnects; terminal `USB is OK` | Gap: no host-guided USB-C flip/reconnect test in factory state machine |
| 10 | Start upper button test | Tool instructs `Push upper button`; terminal `upper button is OK` | Gap: upper-button event test not in `phx_factory` |
| 11 | Start reset button test | Tool instructs `Push reset button`; terminal `reset button ok` | Gap: reset-button/boot-reason test not production-complete |
| 12 | Read bar code from sticker | Final sticker barcode field after reset test | Gap: final UDI/sticker scan + NVS/OTP/SPIFS-style storage not wired |
| 13 | Last reader check / Next reader | Button `Do last check`, then `Next reader`; video ends after completion slide | Partial: `phx_factory` final summary exists; no QC report bound to UDI/operator/station yet |

## SOP vs Video Differences

The 2024 13-step PDF SOP overlaps with the video but is not identical:

- PDF explicitly says upload main firmware and upload display firmware as separate
  steps; the video UI shows a single visible firmware-upload action.
- PDF step 4 requires a 10-second long press on the bottom power button; the video
  focuses on the already-connected unit and does not clearly isolate this as a row.
- PDF requires three calibration adapter steps: white side, colorimetric side,
  fluorescent adapter. The video UI rows show white and coloured adapter; sampled
  frames also show a dark/monochrome chart-like image after the colour chart, so
  the tool may run an internal fluorescence/black-frame phase without a distinct
  visible row.
- PDF step 8 writes calibration after the three calibration phases; the video
  terminal shows `Reader is calibrated`, but there is no separate visible button
  labelled `Write calibration`.
- PDF step 10 is display/touch visual inspection; the video UI emphasizes USB,
  upper-button and reset tests instead.

Older/internal `QC procedure description.docx` adds a performance check with low
and high concentration test cartridges. The later short PDF/video evidence
focuses more on factory flashing/calibration/hardware checks. For Polaris One,
keep both as requirements: factory EOL needs hardware/calibration checks, and
periodic/service QC needs known cartridge measurement checks.

## Periodic QC Requirements

`Instruction for periodic quality control` states:

- Recommended interval: weekly or as needed.
- Igloo A: colorimetric QC cartridge only.
- Igloo / Igloo Pro: colorimetric QC cartridge, then fluorescent QC cartridge.
- Timer must be switched off.
- Successful QC appears as `Positive`; out-of-limit appears as `Negative`.
- Reliability interval uses 99% coverage / +/-3 sigma; the example maps 20 ng/ml
  to 18.2...21.8 ng/ml, based on 3% inter-reader CV.
- Limits are encoded in cartridge metadata.

QC cartridge certificates reviewed:

- Colorimetric QC cartridge: `QC-C-01`, serial `DX-MT-QC-C-02`, manufactured
  2024-05-05, expires 2025-05-05, one-year function, no calibration required.
- Fluorescent QC cartridge: `QC-F-01`, serial `DX-MT-QC-F-02`, manufactured
  2024-05-05, expires 2025-05-05, one-year function, no calibration required.

Firmware implication: periodic QC should be a first-class run type, not just a
normal patient measurement. It needs QC cartridge recognition, expiry handling,
metadata limit enforcement, result history/export, and a non-reportable QC flag.

## KIWA / RED / EMC Findings

### KIWA Primara IEC 61010-1 draft

File: `07_IGLOO_IVDR_CERTIFICATION/kiwa_emc/Kiwa_IGLOO_21PP599_01-0-draft-1.pdf`

- Report number `21PP599-01_0-DRAFT`, 93 pages, issued 2022-04-25.
- Product: Dx365 Reader, lateral flow test reader, 5 V DC / 1400 mA.
- Safety standards: IEC 61010-1:2010 + AMD1:2016 and EN 61010-1:2010/A1:2019.
- Result summary says the test item passes the listed specification.
- Class III equipment, internally powered, approved battery, SELV only.
- External power supply is outside test scope.
- Normal operating environment: 5...40 C, 20...80% RH non-condensing, 2000 m max.
- Portable, continuous operation, IP20, approximately 87 x 87 x 87 mm, 0.28 kg.
- Battery reference: EEMB LIR18650-PCM-NTC.LD, 3.7 V, 2000 mAh.

Important caveat: this is marked draft and includes the usual statement that it
is not a valid CB report unless signed and tied to a CB certificate. Treat it as
design evidence, not a transferable certificate for Polaris One.

### KIWA Nederland 2024 EMC / ETSI report

File: `08_IGLOO_PRODUCTION/.../KIWA ETSI TEST.pdf`

- Report `P000399369 001 Ver 1.0`, released 2024-09-11.
- Product: Igloo Reader Pro; variants: Igloo Reader, Igloo Reader Plus, Igloo
  Reader Pro.
- Tested serial: `010417000014122821E`.
- Software version: `1_7_21`; hardware version: `R-DA`.
- Standards: EN 301 489-1 V2.2.3 and EN 301 489-17 V3.2.4.
- Verdicts: radiated emission PASS, conducted emission PASS, radiated immunity
  PASS, electrostatic discharge immunity PASS.
- Radio specs shown: Wi-Fi/BLE 2400...2483.5 MHz; MIFA / L-shaped PCB antennas.
- Modification: USB-C to USB-A cable with ferrites on both ends was supplied to
  meet radiated emissions.
- Conclusion: no non-compliances to the tested specifications.

Firmware/hardware implication: the final Polaris One EMC configuration must be
tested as the shipped combination. If a ferrite cable is needed, it becomes part
of the controlled accessory set. Firmware must keep EMC test modes stable and
preserve state/log data under radiated immunity and ESD exposure.

### Older Telefication / KIWA RED reports

Files:

- `Reader Validation/RED/KIWA 190200160 001 Ver 3.00.pdf`
- `Reader Validation/RED/KIWA 190200160 002 Ver 2.00.pdf`

Findings:

- Product: older `IGLOO` / `IGLOO Reader`, software `IGLOO FW #0.15.0.900 + BL
  8.1.0 + ESP 1.0.5`, hardware `E0AA`.
- EN 300 330 / EN 300 328 report passes NFC 13.56 MHz operating range,
  modulation bandwidth, H-field, spurious emissions, Wi-Fi/BLE TX/RX spurious.
- EN 301 489 report passes radiated immunity and ESD immunity.
- NFC used a PCB loop antenna; BLE and WLAN were 2.4 GHz.
- Modifications: controller clock speed was lowered and a ferrite ring was added
  around the flex cable between top and bottom PCB to reduce radiated emissions.
- NFC had test-mode firmware; BLE/WLAN were tested in real-life connection
  modes because the manufacturer could not set those radios into formal test mode.

Implication: Polaris One should preserve explicit RF/EMC service modes for NFC,
Wi-Fi and BLE where possible. The dual-board flex/UART/display link is an EMI
risk and should be treated as a hardware + firmware clocking/layout control.

## Gap Against Current Firmware

Current `phx_factory` has a useful 12-step skeleton, but it is not yet the filmed
DX365 factory process. Main gaps:

1. PCB barcode/session storage for bottom PCB, top/display PCB, camera PCB, final
   sticker/UDI, operator, station and timestamps.
2. One-click factory flash workflow for reader and display firmware, with retry
   and board-reject policy.
3. Explicit operator-gated 10 s power-on and assembly checkpoint handling.
4. Real white/color/fluorescent calibration sequence with captured images,
   geometry, R2/residual metrics, color matrix/lens data and persisted result.
5. LED ring white check with real GPIO/current driver plus operator confirmation.
6. Display/touch visual test and touch-event test.
7. USB-C flip/reconnect test.
8. Upper-button and reset-button/boot-reason tests.
9. Low/high QC cartridge performance check from internal QC procedure.
10. QC report generation bound to UDI and audit log export.
11. Periodic QC workflow using colorimetric + fluorescent QC cartridges and
    metadata-encoded limits.
12. KIWA-supporting service modes: stable RF test modes, EMC-safe radio states,
    and proof that settings/calibration/audit survive immunity events.

## Implemented in C-138 (factory + periodic QC workflow)

The QC workflow layer is now in `firmware/reader_esp32s3/main/phx_factory_qc.{h,c}`
(pure, host-tested in `tests/host/test_factory_qc.c`). It implements items 1–4
below as a deterministic, hardware-free evaluator:
- session types `FACTORY_FINAL` / `PERIODIC` / `SERVICE` with a per-session
  required/optional step matrix;
- the filmed step sequence (PCB + sticker barcodes, reader/display FW capture,
  calibration write, white reference, colorimetric & fluorescent QC, LED ring,
  USB-C flip, upper/reset buttons, display/touch) with PASS/WARN/FAIL/SKIP, a
  hint and an error code per step, and a timestamp/counter placeholder;
- **fail-closed** on any missing required step; periodic = colorimetric always,
  fluorescent only on Pro-class (`fluorescent_required`);
- QC tolerances are supplied from cartridge metadata (`set_qc_value(value,low,
  high)`) — **no clinical cut-offs are hard-coded**;
- a result object (session, serial/UDI, operator, station, FW versions,
  calibration version/hash placeholders, counts, failed-required count, verdict)
  with a **patient-data-free** JSON export, flagged non-reportable.
Remaining: the host CLI/report driver (item 3) and the real hardware probes /
factory jig that feed the step inputs; RED/EMC service-mode (item 5).

## Recommended Next Implementation

1. Replace/extend `phx_factory` step names to mirror the filmed QC tool and PDF
   SOP, while keeping hardware-dependent steps fail-closed in production mode.
2. Add a factory session store with barcodes, UDI, firmware versions, operator,
   station, timestamps, step results, calibration metrics and report id.
3. Add host CLI/report support so the desktop factory tool can drive each step
   and export a QC report.
4. Add periodic QC run type and result policy: colorimetric and fluorescent QC
   cartridges are non-patient control runs, stored/exported separately.
5. Add RED/EMC service-mode requirements to the hardware bring-up guide and
   validation plan.
