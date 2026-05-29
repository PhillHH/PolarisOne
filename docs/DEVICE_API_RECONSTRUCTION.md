# Clean-Room Device API Reconstruction

Date: 2026-05-28

This note summarizes what can be learned from the Dx Studio and Dx Care source
trees without copying proprietary firmware or private native driver code.

## Source Surface

The TypeScript applications expose a useful host/device API shape, but the
actual native module is not present in source form. Both apps import an external
module named `dx-device-addon`; the available code wraps that module, subscribes
to events, and builds request payloads.

Useful local sources:

- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/03_IGLOO_SOFTWARE_SOURCE/dx_care_windows/apps/common/iglooDriver/IglooDriverAbstract/index.ts`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/03_IGLOO_SOFTWARE_SOURCE/dx_care_windows/apps/common/iglooDriver/IglooDriverMain/index.ts`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/03_IGLOO_SOFTWARE_SOURCE/dx_care_windows/apps/common/iglooDriver/DxDeviceAddon/consts.ts`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/03_IGLOO_SOFTWARE_SOURCE/dx_care_windows/app/store/reducers/devices/actions.ts`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/03_IGLOO_SOFTWARE_SOURCE/dx_care_windows/app/main/conrollers/firmwareUpdateManager/index.ts`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/03_IGLOO_SOFTWARE_SOURCE/dx_care_windows/app/utils/metadataJsonToBinaryV4.ts`

## Driver Methods

The wrapper exposes these high-value calls:

- Device selection: `selectDevice`, `unselectDevice`
- Firmware update: `readVersionOfFirmwareUpdate`, `readVersionOfFirmwareUpdateNew`, `makeFirmwareUpdate`, `makeFirmwareUpdateNew`, `applyFirmware`, `readStatusUpdate`, `getReleaseNotes`
- Calibration and imaging: `getCalibrateInfo`, `getImage`, `setMeasurementParams`, `getCropedImageByParameters`
- Result computation: `getConcentration`, `getPLRatio`
- Cartridge metadata: `writeNFCLFT`, `readNFCLFT`, `lftInfoStorageStoreBinary`, `lftInfoStorageClearAll`
- Device UX/settings: `indicationRequest`, `sendResetToFactoryCommand`, `getUserSettings`, `setUserSettings`, Wi-Fi methods, `downloadLogs`

The async pattern is request/response by `reqId`: app code sends params with a
generated `reqId`, subscribes to a matching event, and optionally tracks progress.

## Events

Important events observed in the wrapper:

- `onDeviceConnectionChanged`
- `onBatteryStateReady`
- `onCartridgeStatusChanged`
- `onCalibrateReady`
- `onImageReady`
- `onMeasurementsReady`
- `onCropedImageByParametersReady`
- `onConcentrationReady`
- `onWriteNfcLftReady`
- `onReadNfcLftReady`
- `onWriteFileToSdCardReady`
- `onApplyFirmware`
- `onReleaseNotesReady`
- `onReadStatusUpdate`
- `onDownloadLogsReady`

## Measurement Flow

Dx Care builds measurement parameters from project ROI data and device
calibration:

- ROI millimeter coordinates are converted to device pixels using `xBias`,
  `yBias`, and `scaleFactor`.
- Pixel dimensions are rounded down to even numbers.
- Control and test marker lines are separated and transformed into the active
  calibration coordinate system.
- Output paths are prepared for `cropped_image.bmp`, `cropped_image_raw.bmp`,
  `full_image.bmp`, `full_image_raw.bmp`, and `color_chart_info.csv`.
- `setMeasurementParams` receives `typeMeasurement`, `typeCartridge`,
  `stripCount`, strip rectangle, control markers, assays, and test markers.
- `getConcentration` later returns ordered concentration values and marker
  statuses. Control markers are validated before a test can succeed.

This clone now mirrors that surface at bring-up level with `CALIBRATE`,
`CAPTURE`, `MEASURE`, `NFC_READ`, `BATTERY`, and `SELFTEST` commands.

## Cartridge Metadata

`metadataJsonToBinaryV4.ts` reveals a versioned cartridge metadata payload:

- Version byte is `4`.
- Length and numeric fields are little-endian.
- Header includes ID, name, manufacturer reference, lot, ref number, expiration,
  camera brightness, and strip count.
- Strip data includes position, threshold, control markers, assay count, and
  test markers.
- Assay data encodes algorithm type, signal type, channel flags, five 32-bit
  float coefficients, interpretation ranges, and units.
- Payload is closed with a CRC16/XMODEM checksum.

Clean-room firmware decision: keep USB JSON/CBOR metadata available before NFC
hardware is fixed, then add an NFC backend that stores and reads an equivalent
versioned schema.

## Firmware Update Flow

Dx Care and Dx Studio use a two-stage update pattern:

- Query update/version information.
- Upload firmware using `makeFirmwareUpdateNew` with progress subscription.
- Call `applyFirmware` with either immediate or delayed install intent.
- Poll `readStatusUpdate` until `SUCCESS`, `PROGRESS`, `DELAYED`, or `FAIL`.
- Fetch release notes for the installed version.

Clean-room firmware decision: implement OTA later with signed images and a
simple explicit status state machine. The current clone intentionally exposes no
binary-compatible update protocol.

## Clone Command Mapping

| Clone command | Originating need | Current status |
|---|---|---|
| `STATUS` | device state, calibration, profile | implemented |
| `SELFTEST` | factory/QC checks | implemented with hardware-driver stubs |
| `BATTERY` | battery state event | implemented with BQ24296/BQ24297 placeholder |
| `CALIBRATE` | calibration adapter/color chart flow | implemented as sequenced stub |
| `CAPTURE` | image capture path | implemented as metadata stub |
| `MEASURE` | concentration pipeline | implemented as deterministic stub |
| `NFC_READ` | cartridge metadata read | implemented as optional-hardware stub |
| `LED_TEST` | QC/status ring check | implemented as display/status stub |

## Hard Limits From The Folder

The folder is enough to reconstruct architecture, API intent, data shapes,
calibration requirements, and factory workflow. It is not enough by itself to
finish production firmware because these items still need physical validation:

- Exact camera sensor and pinout.
- Exact display/touch pinout and initialization sequence for the purchased panel.
- LED driver topology and channel current limits.
- Battery charger/fuel-gauge I2C address and register map on the final board.
- NFC module part, transport, and antenna tuning.
- Optical calibration values measured on our own assembled hardware.
