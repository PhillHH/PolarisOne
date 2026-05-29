# LED Effect Spec

Date: 2026-05-28

This spec summarizes LED behavior as clean-room requirements. Firmware strings
show separate case/status LEDs, camera/measurement LEDs, RGBW color fields,
brightness control, sequence counts, indication states, and several effect
families. Do not copy proprietary class names into Phoenix firmware; use the
generic taxonomy below.

## Hardware Split

Phoenix should model two LED groups:

- `status_ring`: visible case/status ring, likely addressable RGB or RGBW.
- `measurement_leds`: illumination channels synchronized with camera exposure.

The two groups must be controlled independently. Measurement illumination should
not be blocked by decorative status animations.

## Status Ring Effect Taxonomy

Recommended generic effect types:

- `off`: all pixels off.
- `solid`: one color at fixed brightness.
- `brightness`: global brightness ramp or dimming.
- `rotate`: one or more lit segments rotating around the ring.
- `mirror`: symmetric segments mirrored across the ring.
- `wave`: smooth moving brightness/color wave.
- `fade`: fade out then fade in between two colors or brightness levels.
- `transition`: continuous color or brightness transition.
- `seamless_transition`: transition variant intended to avoid visible jumps.

Common effect fields:

```json
{
  "group": "status_ring",
  "effect": "rotate",
  "priority": 10,
  "rgbw": {"r": 0, "g": 80, "b": 255, "w": 0},
  "brightness": 128,
  "period_ms": 1000,
  "duration_ms": 0,
  "direction": "cw",
  "led_mask": "all",
  "repeat": true
}
```

## Indication States

The app and firmware evidence imply these user-visible states:

- idle/ready.
- device busy.
- fast rotation during firmware install or active operation.
- fast breathing after update success/fail recovery.
- cartridge insertion/ejection guidance.
- assay complete.
- low battery test/warning.
- charging/waiting-for-charge state.
- measurement waiting for cartridge.
- measurement inserted.
- measurement processing.
- measurement eject/remove.
- error/failure.
- factory LED test.

Phoenix names should be explicit:

- `PHX_LED_IDLE`
- `PHX_LED_BUSY`
- `PHX_LED_UPDATE_INSTALLING`
- `PHX_LED_UPDATE_DONE`
- `PHX_LED_CARTRIDGE_INSERT`
- `PHX_LED_CARTRIDGE_REMOVE`
- `PHX_LED_MEASURING`
- `PHX_LED_ASSAY_COMPLETE`
- `PHX_LED_LOW_BATTERY`
- `PHX_LED_CHARGING`
- `PHX_LED_ERROR`
- `PHX_LED_FACTORY_TEST`

### DX365 wire-name compatibility (C-129 / A13)

The predecessor's host API drives the ring by an indication *name*. Polaris
maps those wire tokens onto the neutral states above (and back) via
`phx_led_indication_to_state()` / `phx_led_indication_name()`:

| DX365 indication name | Polaris state | Rationale |
|---|---|---|
| `IDLE` | `PHX_LED_IDLE` | resting ring |
| `STATE_FAST_ROTATION` | `PHX_LED_BUSY` | fast rotating spinner = working (reverse map also covers `MEASURING` / `UPDATE_INSTALLING`) |
| `STATE_DOUBLE_FLARE` | `PHX_LED_ASSAY_COMPLETE` | double pulse = attention/done (reverse map also covers cartridge events / `UPDATE_DONE` / `ERROR`) |
| `OFF` | `PHX_LED_OFF` | ring off |

An unknown / NULL name returns `PHX_LED_STATE_COUNT` (sentinel); the reverse map
returns `IDLE` for any state without a closer match. This keeps the public state
enum neutral while letting the reader honour a DX365-style
`indicationRequest{enabled, indication}` without importing a proprietary enum.

## Priority Rules

Use priorities so safety/status overrides decorative effects:

| Priority | Use |
|---:|---|
| 100 | hard fault, low battery shutdown, unsafe power |
| 80 | firmware update/installing |
| 70 | active measurement/camera capture |
| 60 | factory test |
| 40 | cartridge guidance |
| 20 | idle/ready/charging |
| 10 | decorative/user color |

If measurement illumination needs shared hardware resources, it must preempt
status animations until exposure is complete.

## Measurement LED Requirements

Measurement LEDs need deterministic timing:

- channel selection: white, red, green, blue, UV/fluorescence if present.
- current or PWM level.
- exposure duration.
- camera trigger offset.
- pre-flash/settle time.
- off delay after exposure.

Recommended measurement command:

```json
{
  "channel": "white",
  "level": 120,
  "exposure_us": 8000,
  "pre_settle_us": 500,
  "post_off_us": 100
}
```

## Factory Test

Factory mode should include:

- all-off test.
- per-channel solid color test.
- white ring test.
- rotation test.
- brightness ramp test.
- camera illumination sync test.
- low battery indication simulation.

Every factory LED test should return pass/fail and measured/observed channel
data where hardware supports feedback.

