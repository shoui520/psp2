#!/usr/bin/env python3
"""Assemble the 512 KB PlayStation 1 System ROM image from built components.

ROM layout (0x00000..0x80000, 0xFF-filled gaps):
  0x00000..0x0E630  kernel_rom.bin     (Kernel ROM, VMA 0xBFC00000)
  0x10000..0x16F60  kernel_ram.bin     (Kernel RAM image, VMA 0x00000500)
  0x18000..0x2E120  lzss_stub + shell_ntsc.lzss + zero pad (0x16120 B)
  0x2E120..0x38AD0  pal_tail.bin       (Shared ROM tail of PAL shell, 0xA9B0 B)
  0x64000..0x80000  rom_font.bin       (Boot logo assets + Kanji ROM font, 0x1C000 B)
"""

import argparse
import sys

ROM_SIZE = 0x80000
SHELL_SLOT_OFF = 0x18000
SHELL_SLOT_SIZE = 0x16120


def place(rom: bytearray, offset: int, max_size: int, path: str, name: str) -> None:
    with open(path, "rb") as f:
        data = f.read()
    if len(data) > max_size:
        sys.exit(f"error: {name} ({len(data):#x} B) exceeds slot ({max_size:#x} B)")
    rom[offset : offset + len(data)] = data


def main() -> None:
    ap = argparse.ArgumentParser(description="Assemble 512 KB PSX System ROM image")
    ap.add_argument("--kernel-rom", required=True)
    ap.add_argument("--kernel-ram", required=True)
    ap.add_argument("--lzss-stub", required=True)
    ap.add_argument("--shell-ntsc-lzss", required=True)
    ap.add_argument("--pal-tail", required=True)
    ap.add_argument("--rom-font", required=True)
    ap.add_argument("-o", "--output", required=True)
    args = ap.parse_args()

    rom = bytearray(b"\xff" * ROM_SIZE)

    place(rom, 0x00000, 0x10000, args.kernel_rom, "kernel_rom")
    place(rom, 0x10000, 0x08000, args.kernel_ram, "kernel_ram")

    with open(args.lzss_stub, "rb") as f:
        stub = f.read()
    with open(args.shell_ntsc_lzss, "rb") as f:
        lzss = f.read()
    if len(stub) + len(lzss) > SHELL_SLOT_SIZE:
        sys.exit(
            f"error: NTSC compressed shell ({len(stub) + len(lzss):#x} B) "
            f"exceeds slot ({SHELL_SLOT_SIZE:#x} B)"
        )
    slot = bytearray(SHELL_SLOT_SIZE)
    slot[: len(stub)] = stub
    slot[len(stub) : len(stub) + len(lzss)] = lzss
    rom[SHELL_SLOT_OFF : SHELL_SLOT_OFF + SHELL_SLOT_SIZE] = slot

    place(rom, SHELL_SLOT_OFF + SHELL_SLOT_SIZE, 0x64000 - (SHELL_SLOT_OFF + SHELL_SLOT_SIZE),
          args.pal_tail, "pal_tail")
    place(rom, 0x64000, 0x1C000, args.rom_font, "rom_font")

    with open(args.output, "wb") as f:
        f.write(rom)


if __name__ == "__main__":
    main()
