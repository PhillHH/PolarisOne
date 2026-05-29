# Phoenix tools/

This directory is reserved for build-time / CI / release tooling.

## OTA manifest signing + upload

The canonical OTA manifest builder, signer, and host-side uploader is
**`../host_tools/phoenix_ota_tool.py`** (Codex task X-30, extended in
X-33).

An earlier Claude-side prototype (`phx_sign_manifest.py`, C-50) used a
simpler JSON manifest layout and has been removed in favor of the
canonical tool. `phoenix_ota_tool.py` is wired into the device's
`phx_firmware_upload` envelope path and supports all four manifest
components (reader / display / bootloader / partition_table) with a
binary on-the-wire layout that the firmware OTA backend already
expects.

## Adding new tools here

Anything that runs during CI / on a developer workstation (and is
**not** a host bring-up command) goes here. Strict separation:

- `host_tools/` — interactive bring-up / measurement / OTA tools the
  operator uses against the connected reader.
- `tools/` — non-interactive build/release/signing automation.
