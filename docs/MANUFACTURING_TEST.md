# Phoenix Reader — Manufacturing Test Procedure (MTP)

**Status:** Template / skeleton.
**Audience:** Contract Manufacturer (CM) production line operators.
**Linked firmware:** `phx_factory.c` end-of-line state machine.

## 1. Test Goals

End-of-line (EOL) verification that:

- All electrical subsystems power up correctly.
- The shared I2C bus is enumerable.
- The camera responds with correct sensor ID.
- The LED ring lights every channel.
- The display + touch panel respond.
- The cartridge metadata codec round-trips through NFC mock.
- The battery charger is configured for the target cell chemistry.
- Calibration values are written to NVS.
- The reader passes all `SELFTEST` probes.

Total target time per unit: **≤ 4 minutes**.

## 2. Test Fixture

| Item | Description |
|---|---|
| Test bed | Pogo-pin contact array against bottom PCB test points |
| Power supply | 5 V / 3 A bench |
| Host PC | Connected via USB-C to the device under test (DUT) |
| Calibration adapter | PHX-CAL-001 (color chart + white reference) |
| QC cartridge | PHX-QC-001 (known-positive control assay) |
| QR scanner | For DUT serial entry |
| Test station SW | `host_tools/phoenix_host.py` driving the
                    `phx_factory_start` command |

## 3. Test Sequence (12 steps from `phx_factory`)

The firmware sequence is defined in
`firmware/reader_esp32s3/main/phx_factory.c`. Each step emits an audit
log entry; the station SW captures the JSON envelope output and
records pass/fail. **Any step FAIL = unit rework**.

| # | Step name | Firmware check | Pass criterion |
|---|---|---|---|
| 1 | boot_integrity | calibration store presence + protocol version | both present |
| 2 | i2c_scan | `phx_battery_probe()` returns part_rev | ESP_OK |
| 3 | camera_probe | `phx_camera_probe_id()` returns 0x9281 | hi == 0x92, lo == 0x81 |
| 4 | led_ring_test | engine cycles all 12 pixels through 4 colors | operator confirm |
| 5 | measurement_led_pulse | each illumination channel triggers ≥ 100 mA | bench measurement |
| 6 | display_pattern | display draws white/black/RGB bars | operator confirm |
| 7 | touch_corners | operator taps 4 corners in sequence | all 4 events received |
| 8 | camera_capture_chart | calibration adapter capture | residual RMS ≤ 4.0 |
| 9 | cartridge_roundtrip | metadata encode/decode via NFC mock | ESP_OK |
| 10 | battery_state | `phx_battery_read_status` REG08 non-zero | charging or done state |
| 11 | factory_calibration | `phx_calibration_store_save` | ESP_OK |
| 12 | final_summary | aggregate pass/fail logged to audit | failed == 0 |

## 4. Data Capture

The station SW captures per unit:

```json
{
  "device_serial": "PHX-2026-000123",
  "udi_di": "01098765432109876543",
  "test_start": "2026-05-29T14:23:01Z",
  "test_end":   "2026-05-29T14:26:48Z",
  "operator":   "OP-042",
  "station":    "EOL-3",
  "steps": [ /* 12 entries with pass/fail */ ],
  "final": "pass",
  "calibration_residual_rms_x100": 230,
  "firmware": "0.3.0",
  "audit_log_dump": "..."
}
```

Data is uploaded to the manufacturing MES at end of shift.

## 5. Quality Hold Triggers

A unit is placed on quality hold (no shipment) if any of:

- Any of the 12 steps reports FAIL or SKIP (skip is only allowed in
  rev-A engineering builds).
- Calibration residual RMS > 6.0.
- Audit log shows any `PHX_AUDIT_FAULT` entry during the test.
- Battery initial voltage < 3.3 V or > 4.3 V.
- Final boot takes > 8 seconds.

Hold units are routed to engineering review; per-FRU replacement
decisions per `SERVICE_MANUAL.md` §4.

## 6. First-Article Inspection (FAI)

Before any production lot:

- 1 unit fully assembled per BOM.
- Full IEC 60601-1 dielectric strength test.
- Full IEC 60601-1-2 EMC pre-scan.
- Drop test (1 m × 6 sides).
- Storage life (oven 50 °C × 7 days, then re-run §3).
- Sign-off by engineering before mass production starts.

## 7. Process Statistics

Track per shift:

- First-pass yield (FPY) per step.
- Mean test time per unit.
- Cumulative defect rate per FRU.

Target FPY ≥ 98% by end of production ramp.

## 8. Calibration Adapter Lifecycle

The PHX-CAL-001 adapter has a finite service life:

- Initial verification by Phoenix engineering before deployment.
- Re-verification every 30 days against a reference standard.
- Mandatory replacement after 5000 measurements.

A station alert fires when the count approaches limits via the test
SW's local counter.

## 9. Open Items

- [ ] Test bed Gerber + pogo-pin map
- [ ] MES integration spec
- [ ] Operator screen-flow mockups
- [ ] First-Article test report template
