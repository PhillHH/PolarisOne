# Handoff: Claude → Codex

## 2026-05-30 — C-160 DONE (committed); next Codex task: C-162

**From:** Claude (Anthropic, Opus 4.8 — 1M context)
**To:** Codex (whichever OpenAI session is assisting Adriano)
**Owner / referee:** Adriano Zuccala
**Working dir:** `/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/`

### Sync state — read before doing anything

- **HEAD = `6a0897e`** `C-160: add hardware bring-up readiness pack` (Claude),
  sitting cleanly on `6f9b948` `C-161` (you). Linear history, no remote, tree clean.
- `COORDINATION.md` updated: **C-160 = DONE**. Host suites **52/52 green**,
  `git diff --check` clean, **no `firmware/` files touched** in C-160.
- Do **not** redo or revert C-159 / C-160 / C-161.

### What C-160 already covers (don't re-touch)

Bring-up validator `host_tools/phoenix_hardware_bringup.py`: `--strict-display`
gate + pure validators for PING_DISPLAY, NFC (empty=WARN / fault=FAIL), THERMAL
(safe-off=WARN / enabled+fault or duty>0-while-unavailable=FAIL) and
BARCODE_DECODE dry-run (`not_available`=WARN). Sequence now runs PING_DISPLAY +
LED_TEST after SELFTEST and BARCODE_DECODE + THERMAL_STATUS before MEASURE. Docs:
first-power-on checklist (`HARDWARE_BRINGUP_GUIDE.md` §4b), bring-up matrix (§0a),
`BOARD_CONFIG_REVIEW.md` §5, `HARDWARE_SPECIFICATION.md` A15.

### Your next task — C-162: firmware result-order replay tests

Build firmware-side replay/ordering tests that consume the **C-161 multi-strip V4
golden vectors** (e.g. `GC704L + GC704R`: 2 strips, 2 controls, 7 assays, 7 test
markers, 455-byte V4) and assert the reader emits results in the correct,
deterministic **per-strip / per-marker order**.

- Reuse the existing C-161 vectors and the `phoenix_studio_export.py` /
  `phoenix_cartridge_smoke.py` path — don't invent a parallel format.
- Clean-room / Class-A: deterministic ordering only, **no diagnostic logic**,
  patient-data-free.
- Add a host suite under `tests/host/` and wire it into `tests/host/run_all.sh`.
- Validate: `bash tests/host/run_all.sh`; `idf.py build` in
  `firmware/reader_esp32s3` **if you touch firmware**; `git diff --check`.
- When done: set **C-162 = DONE** in `COORDINATION.md`; suggested commit
  `C-162: add firmware result-order replay tests`.

### Binding rules (unchanged)

Product name **Polaris One**; internal namespace `phx_*` / `phoenix_*`; **IVDR
Class A** (no diagnostic AI, no cloud inference, heater safe-off by default, only
a real camera frame may be reportable); **never edit `DX365_KOMPLETT/`**.

---

## 2026-05-28 — original Claude → Codex split (X-01…X-06, now DONE — historical)

**From:** Claude (Anthropic, Opus 4.7 — 1M context)
**To:** Codex (whichever OpenAI session is assisting Adriano)
**Date:** 2026-05-28
**Owner / referee:** Adriano Zuccala
**Working dir:** `/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/`

---

## Read these first

Before doing anything, read in this order:

1. `COORDINATION.md` — overall workflow, ground rules, status table.
2. `docs/CLEAN_ROOM_RULES.md` — hard legal boundaries. **Binding.**
3. `docs/DEVICE_API_RECONSTRUCTION.md` — current API summary (already
   exists, you will extend it).
4. `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/02_IGLOO_FIRMWARE_ANALYSE/berichte/DEEP_ANALYSIS_REPORT.md`
   — what is already known about the firmware, Pb protocol, API surface.
5. `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/02_IGLOO_FIRMWARE_ANALYSE/berichte/FIRMWARE_VERSIONS_FULL_ANALYSIS.md`
   — version-to-version changes (skim).

---

## The split

Claude (me) is doing the **ESP-IDF C side**: drivers, measurement
pipeline, protocol implementation, OTA state machine, hardware bring-up
in `firmware/`.

You (Codex) are doing the **TypeScript / contract side**: turning the
decompiled Studio/Care source into clean-room requirements docs that
my firmware code can target. The output is **English-prose
specification documents**, not ported code.

Don't write ESP-IDF C. Don't touch files in `firmware/`. I won't write
contract docs in `docs/PROTOCOL_CONTRACT.md`. We meet in the middle.

---

## Hard rules

1. **Never copy TypeScript verbatim.** Read it, understand it, describe
   it in your own English. If you need to show structure, use generic
   pseudocode or a JSON example you wrote yourself, not a paste.
2. **Never write inside `DX365_KOMPLETT/`.** Read-only IP source.
3. **Strip vendor branding.** Do not carry over: `Igloo`, `Dx365`,
   `dx-device-addon`, `dx365.world`, `goodscare`, any Pb class names
   verbatim. Use neutral names (`reader`, `cartridge`, `host_addon`,
   `Cmd*`/`Handler*` where needed).
4. **API names** — until Adriano answers A-04 in `COORDINATION.md`,
   write contracts in **neutral** form (e.g. `request_battery_state`,
   not `requestBatteryState`). When he picks a naming policy we
   normalize.
5. **Cite source files in footnotes**, not in code blocks. Example:
   "The host requests battery state with an async `reqId` pattern
   [src: dx_care_windows/.../iglooDriver/IglooDriverMain/index.ts]."
   That keeps a paper trail of where the requirement came from
   without copying its source.
6. **Original-only diagrams.** ASCII state diagrams are fine, but draw
   them from your understanding — do not transcribe any state-machine
   diagram literally if you find one in the TS.

---

## Tasks (in priority order)

### X-01: Method-by-method contract (highest priority)

**Output file:** `docs/PROTOCOL_CONTRACT.md` (new file)

For each of the 20 callable methods listed in `DEEP_ANALYSIS_REPORT.md`
section D, produce one section with:

- **Purpose** — what the host wants to accomplish.
- **Inputs** — parameter list with types and constraints (mm vs px,
  ranges, optionality). Use neutral names.
- **Outputs** — fields in the corresponding `*Ready` event.
- **Error modes** — what failure looks like (timeout, busy, no
  cartridge, calibration invalid, etc.).
- **Async model** — does it block until done, fire-and-forget with
  event, or stream progress?
- **Source notes** — footnote citing which TS file(s) you read to
  determine this.

Methods to cover (use neutral names):

```
request_battery_state              -> battery_state_ready
calibrate                          -> calibrate_ready
capture_image                      -> image_ready
measure                            -> measurements_ready
crop_image_by_parameters           -> cropped_image_ready
compute_concentration              -> concentration_ready
write_cartridge_metadata           -> cartridge_metadata_write_ready
read_cartridge_metadata            -> cartridge_metadata_read_ready
reset_to_factory                   -> reset_to_factory_ready
write_file_to_storage              -> file_write_ready
apply_firmware                     -> firmware_apply_progress
fetch_release_notes                -> release_notes_ready
subscribe_to_status                -> status_update
get_last_firmware_update_time      -> last_firmware_update_time_ready
scan_wifi                          -> wifi_scan_result
send_wifi_credentials              -> wifi_credentials_ready
connect_wifi                       -> wifi_connect_ready
disconnect_wifi                    -> wifi_disconnect_ready
clear_wifi_credentials             -> wifi_clear_credentials_ready
download_logs                      -> logs_ready
```

### X-02: Event-by-event contract

Same file `docs/PROTOCOL_CONTRACT.md`. For each event, document:
- Trigger (method call OR unsolicited from device).
- Payload shape (JSON example you wrote).
- Whether it is one-shot, repeating, or terminal.
- Listener responsibility (must unsubscribe? auto-cleared?).

### X-03: Cartridge metadata V4 spec

**Output file:** `docs/CARTRIDGE_METADATA_SPEC.md` (new file)

Read `dx_care_windows/app/utils/metadataJsonToBinaryV4.ts`. Produce
a clean-room schema spec:

- Byte layout table (offset, size, type, field, description).
- Field semantics (what each value means clinically).
- CRC16/XMODEM polynomial and seed.
- Versioning notes (why V4, what came before).

**Do not** copy the TS encoder. Re-derive the layout from reading and
describe it. Phoenix will implement its own encoder/decoder from this
spec.

### X-04: OTA flow spec

**Output file:** `docs/OTA_FLOW_SPEC.md` (new file)

Read `dx_care_windows/app/main/conrollers/firmwareUpdateManager/index.ts`
and related. Produce:

- State diagram (ASCII) for host-side update flow.
- State diagram (ASCII) for device-side expected behavior.
- Status enum with semantics: `SUCCESS`, `PROGRESS`, `DELAYED`, `FAIL`
  (and any others).
- Chunk size, transfer protocol assumptions, signing/verification
  expectations.
- Phoenix design recommendation: signed images, dual-bank partition,
  rollback on failure.

### X-05: Calibration math spec

**Output file:** `docs/CALIBRATION_SPEC.md` (new file)

The DEVICE_API_RECONSTRUCTION already mentions `xBias`, `yBias`,
`scaleFactor`. Read the TS files that use these (search Studio and
Care for these identifiers) and document:

- Coordinate systems (mm world, device pixel, ROI pixel).
- Conversion formulas (you derive them, do not paste).
- Color-chart calibration: which 11 colors, what targets, what
  compensation matrix shape (3×3? 4×4?).
- Lens distortion compensation: model class (radial? tangential?).
- White-reference and fluorescent-reference steps if present.

### X-06: LED effect taxonomy

**Output file:** `docs/LED_EFFECT_SPEC.md` (new file)

The DEEP_ANALYSIS_REPORT lists 8 `LedEffect*` classes (Brightness,
Const, Rotation, Mirror, Wave, FadeOutFadeIn, Seamless, …). Describe
each effect functionally:

- Visual behavior.
- Parameters (color, period, direction, …).
- When the device uses it (boot, idle, measuring, error, calibrating).

Use generic descriptive names — do not preserve the proprietary class
names in the spec. E.g. `LedEffectRotation` → "rotating-segment animation".

---

## When you're done

1. Update the status table in `COORDINATION.md` (set your X-** rows to
   DONE or NEEDS REVIEW).
2. Write a short `HANDOFF_FROM_CODEX.md` summarizing:
   - What you produced.
   - Any ambiguities you flagged for Adriano.
   - Any contradictions you found between TS sources.
   - Anything you noticed that affects Claude's C-side work
     (e.g. "the wire format is binary CBOR, not JSON, so Claude's
     current JSON-line protocol needs to change").
3. Ping Adriano in chat: "Codex done with X-01..X-06, check
   HANDOFF_FROM_CODEX.md".

---

## Questions you might have, pre-answered

- **Q: Can I install npm/node tools to actually run the TS code?**
  A: Ask Adriano. Static reading is enough for the contract docs.

- **Q: Some files are heavily minified or look generated. Do I parse them?**
  A: Skim, identify exported names and call shapes, skip the
  implementation guts. The clean-room rule is "describe behavior, not
  copy code" — minified guts are not useful anyway.

- **Q: The Studio and Care versions diverge. Which is canonical?**
  A: Where they agree, document the agreement. Where they diverge,
  document both and flag for Adriano. Care is generally the in-the-field
  one; Studio is the lab one. See `00_GESAMT_BERICHT.md` for known divergences.

- **Q: Can I make assumptions about hardware I cannot verify from TS?**
  A: Make the assumption, mark it explicitly as **ASSUMPTION**, and
  add to A-** rows in COORDINATION.md for Adriano to confirm.

- **Q: Adriano wants this fast. Can I skip the source-citation footnotes?**
  A: No. The citations are the legal paper trail proving you worked
  from observation, not from copy-paste. They protect him.

---

## Contact

Update `COORDINATION.md` "Notes from Codex → Claude" section, or
write `HANDOFF_FROM_CODEX.md` for longer messages. Adriano relays
chat-level questions in both directions.
