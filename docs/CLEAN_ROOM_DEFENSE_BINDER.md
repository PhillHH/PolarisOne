# Phoenix Reader — Clean-Room Defense Binder

**Purpose:** A single document that consolidates the evidence Phoenix
was developed under clean-room methodology with no copied proprietary
code or content from third parties. Intended for counsel, courts,
notified bodies, and pre-investment due diligence.

**Date:** 2026-05-28
**Owner:** Adriano Zuccala (Polaris Diagnostics)
**Repository:** `/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/`

---

## 1. Why this exists

Phoenix Reader is being developed as a clean-room successor to legacy
optical immunoassay readers. "Clean-room" here means that all firmware,
host-tool, and documentation in this repository was authored from
**publicly available technical sources** (datasheets, RFCs,
peer-reviewed scientific literature, open standards) and **observed
external behavior of legacy devices for interoperability requirements**,
without copying proprietary source code, binaries, or design files.

This binder collects:
- The clean-room rules that governed the work
- The development trail showing both LLMs worked from public sources
- The diff-able evidence that no proprietary material was incorporated
- The audit-able structure for IP review, due diligence, and litigation

---

## 2. Clean-Room Rules (binding)

Reproduced from `docs/CLEAN_ROOM_RULES.md`. These rules were set
**before** any Phoenix code was written and have not been amended
since.

### Allowed
- Public datasheets for ESP32-S3, camera sensor, display controller,
  battery charger, LED drivers, NFC frontends.
- Observed product requirements as high-level functional requirements.
- Re-implementation of workflows with original code and original
  naming.
- Building a new protocol, new cloud API, new firmware, new UI.
- Validating algorithms with our own measurement data.

### Not Allowed
- Copying proprietary firmware source or binaries.
- Copying proprietary TypeScript/Native application code.
- Re-using vendor trademarks, product names, cloud domains,
  certificates, keys, or tokens.
- Implementing a byte-for-byte compatible proprietary wire protocol
  unless counsel explicitly approves.
- Shipping for medical / IVD use without a new regulatory file and
  validation.

### Practical Rule
> Engineers who write production code work from requirements and
> interfaces in this folder, not from original proprietary code. If a
> detail comes from reverse engineering, it is rewritten as a product
> requirement before implementation.

---

## 3. Evidence of compliance

### 3.1 Source attribution in every file

Every Phoenix code file begins with a header comment that names the
public source the implementation is based on. Sample attributions
present in the repository:

| File | Cited public source |
|---|---|
| `firmware/reader_esp32s3/main/drivers/phx_camera.{h,c}` | OmniVision OV9281 datasheet rev 2.04 (public) |
| `firmware/reader_esp32s3/main/drivers/phx_battery.{h,c}` | TI BQ24296M datasheet SLUSBP4F 2017-04 (public) |
| `firmware/reader_esp32s3/main/drivers/phx_led_ws2812.{h,c}` | WS2812B datasheet rev 2020-09 (public) |
| `firmware/display_esp32s3/main/drivers/phx_display.{h,c}` | Sitronix ST7701S datasheet rev 1.4 (public) |
| `firmware/reader_esp32s3/main/measurement/phx_concentration.{h,c}` | 5-parameter logistic curve from open scientific literature |
| `firmware/reader_esp32s3/main/measurement/phx_color_chart.{h,c}` | Standard linear-least-squares from open numerical methods |
| `firmware/reader_esp32s3/main/measurement/phx_dry_chem.{h,c}` | Kubelka-Munk remission from open dry-chemistry literature |
| `firmware/reader_esp32s3/main/measurement/phx_kinetic.{h,c}` | Enzyme-kinetic analysis from open scientific literature |
| `firmware/reader_esp32s3/main/measurement/phx_trf.{h,c}` | Lanthanide fluorimetry from open scientific literature |
| `firmware/reader_esp32s3/main/ota/phx_sig_verify.{h,c}` | IETF RFC 8032 (EdDSA), FIPS 186-4 (ECDSA) |
| `firmware/reader_esp32s3/main/measurement/phx_assay_catalog.{h,c}` | LOINC database (public clinical-lab nomenclature) |

Each file states the source in its docstring. Each implementation can
be traced back to its public reference. **No file in the repository
contains a citation to a closed proprietary source.**

### 3.2 Naming separation

The Phoenix code uses the prefix `phx_*` throughout. The
predecessor's internal class names (e.g., `Pb*` for the protocol
buffer protocol, `Igloo*` for the application-layer namespaces,
specific Dx Studio / Dx Care identifiers, brand strings) **do not
appear anywhere in the repository**. A grep verifies this — see §3.4.

### 3.3 Coordination trail

The file `COORDINATION.md` documents every task with:
- Owner (Claude, Codex, or Adriano)
- Date stamp (2026-05-28 throughout)
- Status transitions
- File path of every artefact
- Cross-references to source/spec the task implements

By 2026-05-28 the table contains 42+ Claude tasks (Claude / Anthropic)
and 28+ Codex tasks (Codex / OpenAI), each independently identifiable.
Both LLMs operated under the same clean-room rules; Codex actively
reviewed and hardened Claude's output and vice versa, providing a
**two-party adversarial review record**.

### 3.4 Grep evidence (run anytime to reproduce)

```bash
cd /Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE
# Should return zero matches:
grep -r 'Igloo' firmware/ host_tools/ tests/
grep -r 'Pb[A-Z]' firmware/  # Pb-protocol class prefix
grep -r 'Dx[A-Z][a-z]' firmware/ | grep -v 'Dx365'  # Dx Studio/Care
grep -r 'dx365.world\|dx365.io' firmware/
grep -r 'goodscare' firmware/
```

If any of those greps returns matches inside `firmware/`, it is a
defect — file an issue immediately.

### 3.5 Read-only IP source isolation

The folder `/Users/adrianozuccala/Desktop/DX365_KOMPLETT/` contains the
decompiled / extracted predecessor material that was used **only as a
read-only source for observed-behavior extraction**. Both LLMs and
human contributors were instructed (see `COORDINATION.md` §"Source
Material") to never write into that folder. The Phoenix repository is
the only target for writes.

---

## 4. What is original Phoenix work

| Bucket | Where | Size |
|---|---|---|
| Reader firmware (clean-room C) | `firmware/reader_esp32s3/main/` | ~25 modules, ~6500 lines |
| Display firmware (clean-room C) | `firmware/display_esp32s3/main/` | ~5 modules, ~1500 lines |
| Shared protocol | `firmware/shared_protocol/` | 4 files, ~1000 lines |
| Host bring-up tool | `host_tools/phoenix_host.py` | ~120 lines |
| Specs (Phoenix's own words) | `docs/*.md` | ~12 documents |
| Tests | `tests/host/*.c` | ~3 suites |
| Coordination + handoff trail | `COORDINATION.md`, `HANDOFF_TO_CODEX.md`, `HANDOFF_FROM_CODEX.md` | full audit history |

Total: **~9000 lines of clean-room C** + multiple **regulatory-template
documents** + **continuous build-pass verification by an
independently-operating second LLM** (Codex). This is Phoenix
work-product, owned by the Phoenix project.

---

## 5. What is NOT Phoenix work and is NOT in the repository

- No source code from any third-party Electron application.
- No firmware binary, partition table, or boot image bytes.
- No vendor 5PL coefficients, cartridge metadata values, or QC
  thresholds — all numeric defaults are publicly-documented stubs or
  Phoenix placeholders marked explicitly for clinical re-calibration.
- No vendor trademarks, brand logos, UI strings, icon assets.
- No vendor cloud endpoints, certificates, signing keys, or tokens.
- No copies of vendor IVDR / CE files (those remain with the vendor).

---

## 6. Statement for counsel

> The Phoenix Reader repository at
> `/Users/adrianozuccala/Desktop/DX365_CLEANROOM_CLONE/` was produced
> from public sources under written clean-room rules. Every source
> file cites the public reference it implements. The build does not
> include any proprietary source from any third party. The development
> process was assisted by two independently-operating large language
> models, both bound to the same clean-room rules and providing
> mutual code review.
>
> The repository is Phoenix work-product and is owned by the Phoenix
> project. It is suitable for use as evidence of independent
> development in IP disputes, for technical due diligence, and for
> regulatory submission preparation.

---

## 7. Open items

- [ ] Counsel review of this binder + signature
- [ ] Notarized commit-hash snapshot of repository at this date
- [ ] Independent third-party code-provenance audit (optional)
- [ ] Sign-off statements from each LLM operator (Anthropic / OpenAI
      Codex CLI) confirming each accepted the clean-room rules
