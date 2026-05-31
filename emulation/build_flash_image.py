#!/usr/bin/env python3
"""Assemble a single flashable image from an ESP-IDF build directory.

No ESP-IDF / esptool required: this reads ``flasher_args.json`` (produced by
``idf.py build``) and writes each binary at its flash offset into one padded
image. The result boots in Wokwi or Espressif-QEMU exactly like a real flash.

Usage:
    python emulation/build_flash_image.py firmware/reader_esp32s3
    python emulation/build_flash_image.py firmware/display_esp32s3

Output: <firmware>/build/flash_image.bin
"""
import json
import sys
from pathlib import Path

FLASH_SIZES = {"1MB": 0x100000, "2MB": 0x200000, "4MB": 0x400000,
               "8MB": 0x800000, "16MB": 0x1000000, "32MB": 0x2000000}


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print(__doc__)
        return 2
    fw_dir = Path(argv[1])
    build = fw_dir / "build"
    args_path = build / "flasher_args.json"
    if not args_path.is_file():
        print(f"error: {args_path} not found — run `idf.py build` first.")
        return 1

    args = json.loads(args_path.read_text())
    flash_size_str = args["flash_settings"]["flash_size"]
    flash_size = FLASH_SIZES.get(flash_size_str)
    if flash_size is None:
        print(f"error: unknown flash size {flash_size_str!r}")
        return 1

    image = bytearray(b"\xff" * flash_size)
    for offset_str, rel in sorted(args["flash_files"].items(),
                                  key=lambda kv: int(kv[0], 16)):
        offset = int(offset_str, 16)
        data = (build / rel).read_bytes()
        end = offset + len(data)
        if end > flash_size:
            print(f"error: {rel} ({len(data)} B) at {offset_str} overflows "
                  f"{flash_size_str} flash")
            return 1
        image[offset:end] = data
        print(f"  {offset_str:>8}  {rel:<40} {len(data):>8} B")

    out = build / "flash_image.bin"
    out.write_bytes(image)
    print(f"\nwrote {out}  ({flash_size} B / {flash_size_str}, "
          f"chip={args['extra_esptool_args']['chip']})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
