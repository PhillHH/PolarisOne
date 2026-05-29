# DX365 Video Review For Firmware Bring-Up

Date: 2026-05-28

This review is based on extracted frames from the local DX365_KOMPLETT video
files. Generated review artifacts are stored in:

- `/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/analysis/video_review/manifest.json`
- `/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/analysis/video_review/contact_sheets/`
- `/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/analysis/video_review/keyframes/`

## Scope

The tree contains 49 video files. Most assembly videos are duplicated across
`06_IGLOO_ASSEMBLY_VIDEOS`, production annex folders, and the Polish techpack.
The primary reviewed set is the `06_IGLOO_ASSEMBLY_VIDEOS` folder plus these
unique support videos:

- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/04_IGLOO_HARDWARE/video_qc_tool/WhatsApp Video 2026-05-25 at 22.27.17.mp4`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/08_IGLOO_PRODUCTION/production_11_neueste/04. Assembling procedures/Iglu assembly process (old).mov`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/10_IGLOO_IFUS_MARKETING/igloo_website_archiv/Igloo_Landscape Format_POLARIS_16x9_ENG (1).mp4`
- `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/07_IGLOO_IVDR_CERTIFICATION/ce_mark_releases/IVDR/zoom_0.mp4`

## Assembly Findings

### Step1-3

- Shows early handling of the bottom/main PCB, flex cables, and battery wiring.
- Confirms the build depends on small board-to-board/FPC connectors and manual
  routing of short harnesses.
- Firmware implication: boot logs should identify which PCB/controller is alive
  because there are multiple serialized PCB assemblies.

### Step4-6

- Shows die-cut adhesive/insulation pieces being placed into the inner shell.
- The adhesive pieces are not decorative; they define insulation, reflection,
  spacing, or light control surfaces.
- Firmware implication: calibration must tolerate unit-to-unit optical variance
  from manually placed adhesive/reflector pieces.

### Step7-8 And Step8-2

- Shows the black optical/mechanical insert and white outer shell interaction.
- A foil/reflective adhesive layer is applied around the circular optical area.
- The process is slow and manual, so optical alignment repeatability is a real
  factory variable.
- Firmware implication: first-run calibration must not be optional. It should
  store geometry and color correction per assembled reader.

### Step9-12

- Shows the black inner optical chamber, the PCB edge/connector area, and screw
  fastening into the circular stack.
- A small camera/optical opening is visible inside the black chamber.
- Firmware implication: camera, illumination, and cartridge chamber geometry are
  tightly coupled; the camera module should be probed and calibrated after final
  mechanical assembly, not on a loose PCB.

### Step13-22

- Shows continued screw fastening and black PCB/chamber assembly.
- A top board with connectors is handled close to the optical chamber.
- Firmware implication: factory mode should report specific step failures, not a
  single generic self-test result.

### Step23-24

- Shows the PCB stack being placed into the circular body.
- The top PCB/subassembly is pressed into the shell after the lower optical
  structure is assembled.
- Firmware implication: display/top-controller checks should happen after the
  circular body is closed enough for FPC routing to be final.

### Step25-26

- Shows a cylindrical 18650 battery in the holder. The visible label reads as an
  A&S-style 18650 pack, 3.7 V, 2600 mAh, 9.62 Wh.
- The lower PCB has multiple large white LEDs arranged around a central camera
  aperture/opening.
- Firmware implication: battery firmware should assume a protected 18650 pack
  with NTC/PCM path, and illumination firmware should separate measurement LEDs
  from the user-visible status ring.

### Step27-31

- Shows the round display flex cable connected late in assembly.
- An ESP32-S3-WROOM-style module is visible on the top/display PCB area.
- A beige sealing/adhesive ring is visible around the top opening.
- Firmware implication: the display firmware is genuinely a separate bring-up
  target. Display and reader should be flashable/testable independently before
  the final case is closed.

### Step32-34 And Step35-37

- Shows final fastening, adhesive ring/label placement, and finish inspection.
- Firmware implication: production firmware needs a final sealed-unit check
  that repeats connectivity, display, button, LED, USB, and calibration status.

## Old Assembly Video

The older assembly video is clearer and confirms the same general layout:

- Circular top PCB with multiple modules and connectors.
- Separate battery pack insertion into a vertical holder.
- Black optical tower/chamber and white outer shell.
- Color-chart plates visible on the workbench.
- Strong use of 3M adhesive and die-cut mechanical pieces.

This supports the clean-room architecture already chosen: reader/control
electronics, display/top electronics, camera/illumination chamber, 18650 power,
and per-unit optical calibration.

## QC Tool Findings

The QC videos show a desktop tool titled `QC tool for DX365 reader 1.0`. The
screen is not source code, but the workflow is clear enough to define our own
factory mode.

Observed QC sequence:

- Scan barcode on bottom PCB.
- Scan barcode on top PCB.
- Scan barcode on camera PCB.
- Run firmware upload on top PCB.
- Insert white side of adapter and proceed with testing.
- Insert coloured side of adapter and proceed with testing.
- Check that all LEDs on the ring are white.
- Run flipped-over USB test; instruction says to turn the USB-C cable and take
  it back.
- Run upper button test.
- Run reset button test.
- Scan barcode from final sticker.
- Run last reader check.
- Move to next reader.

Observed logs/plots:

- The tool waits for cartridge/adapter insertion.
- Calibration progress reaches 100 percent.
- A green/violet camera plot appears; it looks like a field/adapter image with
  side bands, used for optical or color calibration.
- Console output includes point arrays, a main diagonal vector, and R-squared
  values around the high 98-99 range.

Firmware implication: our factory firmware needs a more explicit QC state
machine than the simple bring-up shell:

- PCB barcode/session storage.
- Firmware upload status.
- White-adapter calibration.
- Color-adapter calibration.
- LED-ring white verification.
- USB-C orientation/flip verification or at least host-guided test.
- Upper-button input test.
- Reset-button/boot-reason test.
- Final summary with pass/fail and stored calibration data.

## Marketing And IVDR Videos

The marketing clip confirms product expectations rather than engineering
details:

- Wireless operation is advertised.
- "300+ tests" and broad vendor compatibility are shown.
- It visually reinforces the reader plus lateral-flow-cartridge use case.

The IVDR/Zoom recording is mostly regulatory/document review. It does not add
new firmware pinout information from the sampled frames, but it reinforces that
auditability, version records, and validation evidence matter.

## Direct Clone Backlog From Videos

Add these to the clean-room firmware backlog:

1. Add `QC_START` and `QC_STATUS` commands with named checklist items.
2. Add barcode/session metadata storage for bottom PCB, top PCB, camera PCB, and
   final sticker.
3. Add a USB-C flip/orientation test path. If hardware has no CC orientation
   sense, keep it as a host-guided reconnect test.
4. Add upper-button GPIO test.
5. Add reset-button/boot-reason test.
6. Split LED checks into status ring white test and measurement illumination
   channel test.
7. Persist per-unit calibration output with geometry, chart measurements, color
   matrix, and QC pass/fail result.
