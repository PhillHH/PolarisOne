# Phoenix Reader — UDI and EUDAMED Registration Plan

**Regulation:** EU 2017/746 (IVDR) Annex VI + Article 24–28.
**Status:** Template / skeleton.

## 1. Unique Device Identifier (UDI)

The UDI consists of two parts:

| Component | Purpose | Carrier |
|---|---|---|
| UDI-DI | Static device identifier (product-version specific) | Barcode + plain text |
| UDI-PI | Dynamic production identifier (serial, lot, expiry) | Barcode + plain text |

### 1.1 Phoenix UDI scheme

| Field | Source | Example |
|---|---|---|
| UDI-DI (Basic UDI-DI) | Phoenix-assigned GS1 / HIBCC / IFA | Phoenix to register |
| Serial number | Manufacturing system | PHX-2026-000123 |
| Manufacturing date | EOL test record | 2026-05-29 |
| Expiration | Not applicable for reader hardware (lifetime per spec) | — |
| Lot number | Manufacturing record | LOT-2026-W22 |

### 1.2 UDI Issuing Entity

Phoenix selects one of:
- GS1 (most common for IVD)
- HIBCC
- IFA / ICCBBA

Decision: **TBD** — recommendation is GS1 due to existing US FDA UDI
infrastructure alignment.

### 1.3 UDI Placement

| Location | Format |
|---|---|
| Device housing (bottom plate) | Engraved + barcode sticker (UDI-DI + serial) |
| Outer packaging | 1D + 2D (Data Matrix) barcode |
| Inner packaging | Plain text |
| IFU | Plain text reference |
| Cloud dashboard | Linked to device serial |

## 2. EUDAMED Modules

| Module | Used by Phoenix? | Owner |
|---|---|---|
| Actor registration | Yes — Polaris as manufacturer | RA |
| UDI / Devices | Yes — Phoenix reader + cartridge variants | RA |
| Notified Body certificates | Yes — once issued | RA |
| Clinical investigations + performance studies | Yes — per assay | Clinical lead |
| Vigilance + post-market surveillance | Yes — vigilance cases | PRRC |
| Market surveillance | Read-only access | RA |

## 3. Registration Sequence

```
   Establish Polaris as IVDR economic operator
                ↓
   Obtain Single Registration Number (SRN)
                ↓
   Assign Basic UDI-DI per device variant
                ↓
   Generate UDI-DI per (product, version)
                ↓
   Submit device data to EUDAMED UDI module
                ↓
   Wait for EUDAMED validation
                ↓
   Issue UDI-PI per manufactured unit at EOL
```

## 4. Manufacturing-Side Integration

- The EOL test station (`phx_factory` SW) writes the UDI-DI into NVS
  via `phx_settings_store` (advanced namespace, key `udi_di`).
- Device responds to `phx_device_status` with the UDI-DI in the
  envelope `meta.deviceId` field.
- Audit log includes UDI-DI in every event.
- Outer packaging barcode is printed by the CM line printer driven by
  the MES record per §1.1.

## 5. Updating UDI

A new UDI-DI is required when any of the following changes:
- Intended use
- Software version (major)
- Hardware revision
- Sterilization method (not applicable)
- Sterilization status (not applicable)
- Need to be relabeled

A new UDI-PI is required per production lot or serial.

## 6. Class-D Specific Requirements

Not applicable — Phoenix Reader hardware is Class A/B. (Class D applies
to specific high-risk cartridges that may be sold with the device.)

## 7. UDI Database Storage

Phoenix retains for each UDI-DI:

- Device data (Annex VI Part B)
- Software version
- Date of manufacture
- Reference to clinical performance file (per cartridge)
- Reference to certificates
- Reference to most recent CER / PER

Storage: dedicated UDI database with versioning; backups per QMS.

## 8. Cross-Reference to Other Documents

- `OPERATOR_IFU_TEMPLATE.md` §10 references UDI placement
- `MANUFACTURING_TEST.md` §4 captures UDI assignment
- `SERVICE_MANUAL.md` §8 includes UDI in repair records
- `IVDR_VIGILANCE.md` traces incidents by UDI

## 9. Timeline

| Milestone | Target |
|---|---|
| Pick issuing entity | within 30 days of project go-decision |
| Apply for SRN | within 60 days |
| Assign Basic UDI-DI | before first prototype submission |
| Assign UDI-DI per device variant | before pilot manufacturing |
| EUDAMED submission | before CE-mark application |

## 10. Open Items

- [ ] Select UDI issuing entity (recommend GS1)
- [ ] Obtain SRN
- [ ] Set up UDI database tool
- [ ] Define UDI-DI numbering convention
- [ ] Train EOL operators on UDI assignment
- [ ] EUDAMED user-account application
