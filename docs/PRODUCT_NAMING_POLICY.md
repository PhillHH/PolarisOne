# Polaris One — Product Naming Policy (C-158)

**Date:** 2026-05-30 · Status: binding for all firmware, UI, host tools, APIs,
user-facing text and tests.

This policy locks the product brand and separates it cleanly from (a) the
internal code namespace and (b) external legacy/source names. It exists so the
product reads consistently as **Polaris One** and so no proprietary/legacy brand
leaks into user-facing surfaces.

## 1. The product name is **Polaris One**

Every user-/operator-/integrator-facing surface names the product **Polaris One**:
firmware `HELLO`/`STATUS`/`HEALTH` strings, the model field (`PHX_MODEL_NAME`),
display UI labels, host-tool help text and sample output, README, IFU/operator
docs, hardware & bring-up guides, regulatory (IVDR/GDPR) and investor documents.

The earlier working name **"Phoenix Reader"** is retired as a product name and
has been swept to "Polaris One".

## 2. The code namespace stays `phx_` / `phoenix_`

The internal C/Python namespace is intentionally **kept unchanged**:
`phx_*`, `phoenix_*`, `PHX_*`, the **Phoenix protocol/envelope** names
(`phoenix_protocol.h`, `phoenix_envelope`, `PHX_M_*`, `PHX_EVT_*`), the device id
token `phoenix-reader-001`, and tool names like `phoenix_host.py`.

"Phoenix" here is an **internal codename / namespace**, not a product name. It is
never shown as the product to operators. Do **not** rename the namespace to
"polaris" — that would needlessly churn the API/ABI and break tooling/tests.

## 3. Legacy / source names are **source-only**

`DX365`, `Dx365`, `Igloo`, `Dx Care`, `Dx Studio`, `Goodcare`, `Reader Pro`,
`Igloo Reader Pro` are **external** names. They may appear **only** as:

- the legacy device this project is a clean-room successor to (comparison),
- a cited source/review document or drawing number,
- an **import/interop format** label (e.g. "DX365 source export",
  "DX365 Igloo Reader Pro" as the *imported* device's model in a LIMS record).

They must **never** be used as the Polaris One product name, nor in Polaris One's
own UI labels, command names, or self-describing output.

## 4. Categorisation used for the C-158 sweep

| Cat | Meaning | Action |
|---|---|---|
| **A** | External source / comparison / import-format reference | **Keep**, ensure clearly framed as external/source |
| **B** | Product- / user-facing name | **Change to "Polaris One"** |
| **C** | Internal technical namespace (`phx_*` / `phoenix_*`) | **Keep** unchanged |
| **D** | Filenames of legacy analysis/review docs | **Do not rename**; the title/header marks them as source |

## 5. Source-only documents (keep legacy names, by design)

These are review/analysis/interop artefacts and legitimately retain legacy
names (Category A/D):

- `docs/GOODCARE_WHATSAPP_ANALYSIS.md`
- `docs/DX365_*` (e.g. `DX365_DOCUMENT_SCAN.md`, `DX365_IFU_API_REVIEW_*.md`,
  `DX365_RECHECK_*.md`)
- `docs/DX_CARE_*`, `docs/DX_STUDIO_*`, `docs/DEVICE_API_RECONSTRUCTION.md`,
  `docs/READER_QC_KIWA_STEP_REVIEW.md`, `docs/CE_VALIDATION_REVIEW.md`
- `host_tools/phoenix_metadata_resolver.py` — when it labels an **imported**
  DX365/Goodcare export as the source format.

When such a name appears, prefer an explicit qualifier: "DX365 (legacy source)",
"imported DX365 export", "the legacy Igloo Reader Pro IFU", etc.

## 6. Quick rule of thumb

> Is the name describing **our product**? → **Polaris One**.
> Is it a **code identifier**? → keep `phx_`/`phoenix_`.
> Is it the **legacy device / a source doc / an import format**? → keep the
> legacy name, clearly marked as external.
