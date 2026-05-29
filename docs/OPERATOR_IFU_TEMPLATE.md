# Phoenix IVD Reader — Operator Instructions for Use (Template)

**Per IVDR Annex I §20 (Information supplied by the manufacturer).**
**Template — instantiate per device variant.**

## 1. Intended Use

The Phoenix Reader is a portable in-vitro diagnostic instrument
intended for **professional point-of-care use only**. It reads
disposable single-use cartridges to detect specified analytes in
human samples.

**Not intended for** at-home self-testing, blood-gas analysis, or any
use outside the cartridge labeling.

## 2. Intended Operator

Healthcare professionals or trained laboratory personnel. Training
materials are provided at first installation.

## 3. Safety Symbols (per ISO 15223-1)

| Symbol | Meaning |
|---|---|
| CE / IVDR | EU IVDR conformity |
| UDI-DI | Unique Device Identifier |
| ⚠ | Caution, see instructions |
| ☼ Sun | Keep away from sunlight |
| 🜂 Snowflake | Temperature limits |
| 📅 | Use-by date (cartridge) |
| 🔬 | In-vitro diagnostic medical device |

## 4. Setup

1. Unbox the reader, verify accessories per packing list.
2. Charge the device for ≥ 2 hours before first use.
3. Power on by holding the side button for 2 seconds.
4. Connect to Wi-Fi via:
   - Phoenix BLE provisioning (recommended), or
   - USB host tool `phoenix_host.py phx_wifi_credentials_set`.
5. Verify the device serial matches the box label.
6. Run factory self-test from menu → Service → Self-test.

## 5. Running a Test

1. Verify the cartridge is not expired and is the correct assay.
2. Insert the cartridge until the reader auto-detects it
   (status ring transitions yellow → green).
3. Apply sample per cartridge IFU.
4. Press "Start" or use host command `phx_measurement_run`.
5. Wait for the result — average measurement time depends on the
   assay (see per-assay catalog entry).
6. Read or export the result.
7. Eject the cartridge using the eject button.
8. Dispose of the cartridge per local biohazard regulations.

## 6. Maintenance

- **Daily:** Visual inspection of the optical window.
- **Weekly:** Run the QC cartridge supplied with the reader.
- **Monthly:** Clean the exterior with non-alcohol wipes per §7.
- **Yearly:** Full calibration check at the manufacturer's service
  center or via the cloud-managed recalibration workflow.

## 7. Cleaning + Disinfection

- Wipe the exterior with disposable wipes containing 70% isopropyl
  alcohol or quaternary ammonium disinfectant.
- **Do not** immerse the reader.
- **Do not** spray cleaning solution directly onto the device.
- After cleaning, allow to air-dry for 5 minutes before the next
  cartridge.

## 8. Storage + Transport

- Storage temperature: 5°C to 35°C.
- Storage humidity: 20%–80% RH non-condensing.
- Transport: keep in original packaging; protect from shock.

## 9. Troubleshooting

| Symptom | Likely cause | User action |
|---|---|---|
| Status ring red, "error" | Self-test failure | Power-cycle; if persists, contact service |
| Cartridge rejected | Expired, wrong assay, damaged tag | Discard, use a fresh cartridge |
| Result reads "no control" | Sample did not flow correctly | Re-run with a fresh cartridge |
| Wi-Fi not connecting | Wrong credentials | Re-enter via BLE provisioning |
| Display dark | Battery depleted | Charge for ≥ 30 min, then retry |
| Firmware update fails | Power loss during update | Reader auto-reverts; retry after recharge |

## 10. Symbols on the device

| Where | Meaning |
|---|---|
| Bottom plate UDI sticker | Device serial + UDI-DI |
| Cartridge slot icon | Insertion direction |
| Battery icon | Charge status |
| Cloud icon | Wi-Fi / cloud status |

## 11. Disposal

- Reader: WEEE Directive 2012/19/EU — return to manufacturer or local
  e-waste collection.
- Battery: separate collection per Directive 2006/66/EC.
- Cartridges (used): biohazard waste per local regulations.

## 12. Manufacturer Contact

Polaris Diagnostics Europe GmbH — Phoenix Project
Contact details to be inserted per CE-mark documentation.

## 13. Date and Version

- IFU Version: 0.1 Template
- Manufacturer: Polaris Diagnostics Europe GmbH
- Device firmware version range covered: 0.3.x onward
