# Calibration Spec

Date: 2026-05-28

This spec captures the calibration math and measurement setup needed by Phoenix.
It is based on host behavior, color chart files, video/QC notes, and existing
clean-room reviews.

## Core Calibration Values

The host and cartridge metadata use:

- `xBias`: x-axis pixel origin offset.
- `yBias`: y-axis pixel origin offset.
- `scaleFactor`: millimeters per pixel.

Point conversion:

- pixels to millimeters:
  - `x_mm = (x_px - xBias) * scaleFactor`
  - `y_mm = (yBias - y_px) * scaleFactor`
- millimeters to pixels:
  - `x_px = even_floor(x_mm / scaleFactor + xBias)`
  - `y_px = even_floor(yBias - y_mm / scaleFactor)`

Rectangle conversion:

- pixel rectangle to millimeters:
  - convert the top-left point with the point formula.
  - `w_mm = w_px * scaleFactor`
  - `h_mm = h_px * scaleFactor`
- millimeter rectangle to pixels:
  - convert the top-left point with the point formula.
  - `w_px = even_floor(w_mm / scaleFactor)`
  - `h_px = even_floor(h_mm / scaleFactor)`

`even_floor` means floor to the nearest lower even integer.

## Measurement Setup

Before measurement, the host transforms project ROI and marker definitions into
the calibrated coordinate space:

1. Convert ROI from millimeters to device pixels.
2. Force ROI x, y, width, and height to even pixel values.
3. Split line definitions into control markers and test markers.
4. Convert line x/width from the project ROI scale to the current calibration
   scale:
   - `target_left = source_left * source_scale / target_scale`
   - `target_width = source_width * source_scale / target_scale`
5. Force line left and width to even pixel values.
6. Set search deviation to approximately `1.5 * target_width`, also even.
7. Send measurement parameters with output paths for crop, raw crop, optional
   full frame, optional raw full frame, and color chart CSV.

Control markers must be evaluated before test markers.

## Image Outputs

Phoenix should support these capture artifacts:

- calibrated cropped image.
- raw cropped image.
- full image when requested.
- raw full image when requested.
- color chart info CSV.

The color chart CSV should use:

```csv
x,y,w,h,r,g,b
```

The reviewed DX365 material has 10 measured rows in clinical examples, while one
drawing labels "10 color strips" and indexes areas from 0 to 10. Phoenix should
store expected patch count in the calibration profile instead of hard-coding it.

## Color Calibration

Store:

- chart profile id.
- expected patch count.
- detected patch rectangles.
- raw RGB means for each patch.
- exposure and LED channel settings.
- 3x3 color correction matrix.
- white/black reference values.
- lens/shading compensation data, if available.
- timestamp and firmware version.

Firmware should be able to run in three modes:

- raw capture only.
- lens/shading corrected capture.
- lens/shading plus color matrix capture.

## Cartridge Modes

Phoenix should support these measurement families:

- cassette/lateral-flow colorimetric.
- cassette/lateral-flow fluorescence.
- time-resolved fluorescence.
- dipstick.
- dry chemistry.

Dry chemistry has special marker encoding in NFC/storage metadata and may use a
two-stage measurement flow. Keep it separate in code and tests.

## Failure Rules

A measurement must fail cleanly when:

- calibration is missing.
- calibration values are out of range.
- ROI is outside image bounds.
- ROI or marker coordinates are odd after conversion and cannot be corrected.
- no control marker is found.
- control marker status is invalid.
- capture failed.
- color chart detection failed when color correction is required.
- cartridge metadata and requested measurement type conflict.

## Driver Interfaces For Claude

Recommended reader modules:

- `calibration_store`: save/load calibration profiles.
- `geometry`: coordinate and even-pixel conversion helpers.
- `color_chart`: chart detection and CSV export.
- `image_pipeline`: raw/corrected/cropped frame generation.
- `marker_projection`: ROI and marker mapping.
- `line_analysis`: control/test line signal extraction.
- `concentration`: cutoff and 5PL concentration math.

Keep formulas covered by unit tests before attaching camera hardware.

