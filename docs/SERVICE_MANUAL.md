# Phoenix Reader — Service & Repair Manual

**Status:** Template / skeleton.
**Audience:** Authorized service technicians only.
**Confidential:** This document is not intended for end users.

## 1. Safety

- Disconnect mains power and USB before opening.
- Wear ESD wristband; the camera and main MCU are ESD-sensitive.
- Lithium cells: never short-circuit, never deform. Dispose of damaged
  cells per local battery regulations.
- After any service action, run the full self-test
  (`SELFTEST` over USB) before returning to customer.

## 2. Tooling

| Tool | Used for |
|---|---|
| Torx T6 / T8 | Enclosure screws |
| ESD wristband | Mandatory |
| USB-C cable + host PC | Self-test + calibration verification |
| Calibration adapter (Phoenix part QC-001) | Re-calibration |
| Multimeter | Voltage / current diagnosis |
| Optical reference card | Camera focus check |
| OTA debug fixture | Forced firmware re-flash via UART |

## 3. Diagnostic Flow

```
       Customer complaint
              ↓
   Run `SELFTEST` over USB-CDC
              ↓
  ┌──────────┴──────────┐
  │                     │
  Probes pass?      Probes fail?
  │                     │
  Run measurement     Replace failed
  on QC cartridge     module (table §4)
  │                     │
  Pass?            Re-run SELFTEST
  │
  Ship back to customer
```

## 4. Field-Replaceable Units (FRU)

| FRU | Phoenix part | Replace if |
|---|---|---|
| Battery pack | PHX-BAT-001 | Charge cycles > 500 OR fault detected |
| Display module | PHX-DSP-001 | Touch unresponsive / panel cracked |
| Camera + optical block | PHX-CAM-001 | Camera SCCB probe fails OR focus drifted |
| Main board | PHX-MB-001 | Other faults after isolation |
| Status ring LED PCB | PHX-LED-001 | LED test fails |
| USB-C connector | PHX-USB-001 | Mechanical wear |

## 5. Common Repair Procedures

### 5.1 Battery replacement

1. Open back panel (4 T6 screws).
2. Disconnect battery JST-PH connector.
3. Note serial number of removed cell for traceability.
4. Insert replacement cell (PHX-BAT-001).
5. Re-attach connector.
6. Close back panel.
7. USB-C self-test + battery state read.

### 5.2 Display module replacement

1. Open front panel.
2. Disconnect display FPC from Display MCU board.
3. Replace display assembly (PHX-DSP-001).
4. Re-attach FPC, verify ZIF latched.
5. Power on, run `LED_TEST` and touch corner-tap test.

### 5.3 Camera + optical block

1. Remove the cartridge slot trim.
2. Disconnect camera ribbon.
3. Replace optical block + camera assembly (PHX-CAM-001).
4. Run **full color-chart calibration** with the calibration adapter
   in firmware factory mode (`phx_factory`).
5. Verify residual RMS error reported by `phx_color_chart_solve_matrix`
   is below 4.0 before closing.

### 5.4 Firmware recovery

If the device is bricked (no USB-CDC response):

1. Connect USB-UART debug fixture to TX/RX pads on the main board.
2. Run `esptool.py --chip esp32s3 erase_flash`.
3. Flash bootloader, partition table, reader binary, OTA data via
   `idf.py -p <port> flash`.
4. Power-cycle; verify boot via UART log.
5. Replay any audit log dump from service backup if available.

## 6. Calibration After Service

After any of:
- Camera replacement
- Display replacement that exposed the optical bench
- Board replacement

The full calibration sequence must run:

```
LED_TEST → factory color-chart capture → phx_color_chart_calibrate
→ write to NVS via phx_calibration_store_save
→ verify with SELFTEST + QC cartridge run
```

Log calibration result in audit log:
`phx_audit_append(PHX_AUDIT_CALIBRATION_DONE, INFO, residual_rms_x100, "post_service")`.

## 7. Return to Customer Checklist

- [ ] SELFTEST all green
- [ ] At least one QC cartridge measurement within spec
- [ ] Battery charge cycle test (>= 80% capacity)
- [ ] Audit log entry for the service action
- [ ] Cleaning per OPERATOR_IFU_TEMPLATE §7
- [ ] Original packaging or RMA box
- [ ] Service report attached

## 8. Traceability

Every service action must:

1. Reference the customer ticket number
2. Record reader serial + UDI
3. Record FRU part replaced with serial
4. Log the service technician ID
5. Audit-log entry `PHX_AUDIT_SERVICE` (TODO: add to enum)
6. Cloud-push the audit slice if device is online

## 9. Service Personnel Training

Technicians must complete:
- ESD awareness training
- Phoenix electrical safety briefing
- Phoenix service procedure module (this document)
- Successful repair of 3 supervised units

Re-training every 24 months.
