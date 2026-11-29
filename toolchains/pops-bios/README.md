# POPS PSX BIOS Toolchains

Build recipes and unpacker for the three MIPS R3000A (`mipsel`) compilers used
to build the PSP/Vita `pops_01g` PlayStation 1 System ROM (`512 KB`,
`0xBFC00000..0xBFC7FFFF`) and its PAL Shell overlay (`0x16120` bytes, overlaid
at `0xBFC18000`).

> **Proprietary compiler note:** Sony NEWS-OS 4.2.1R MIPS RISCompiler `cc2.11`
> is proprietary and is **not** included in this repository. You must supply your own
> `newsos4.2.1Rad.iso` and unpack it into `$PSP2_TOOLCHAINS/pops-bios-cc211/`
> with `toolchains/unpack-pops-bios-cc211.sh`.

## Binary-Evidence Compiler Map

| Region | Toolchain | Recipe | Install Dir (`$PSP2_TOOLCHAINS/`) |
|---|---|---|---|
| Kernel ROM (`0xBFC00000..0xBFC0E630`), Kernel RAM (`0xBFC10000..0xBFC16F60`), PAL Shell middle (`0x80032000..0x80039FFF`) | Sony NEWS-OS 4.2.1R MIPS RISCompiler `cc2.11` (`-EL -O2 -G 0`), executed via `newsos_run` (user-supplied ISO) | `toolchains/unpack-pops-bios-cc211.sh` | `pops-bios-cc211/` |
| PAL Shell startup & SDK libs (`0x80030000..0x80031FFF`, `0x80039800..0x8003E9F0`) | GNU GCC 2.7.2 (`-O2 -G 0 -mcpu=r3000`) | `toolchains/build-pops-bios-gcc272.sh` | `pops-bios-gcc-2.7.2/` |
| Compressed NTSC Shell (`0x80030000..0x8003ED30`, LZSS at `0xBFC18000..0xBFC2E120`) | GNU GCC 3.2.3 (`-O3 -G 0 -march=r3000 -mgas -msplit-addresses`) | `toolchains/build-pops-bios-gcc323.sh` | `pops-bios-gcc-3.2.3/` |
| Cross binutils (MIPS-I R3000A ELF) | GNU Binutils 2.27 (`mipsel-unknown-elf`) | `toolchains/build-pops-bios-binutils.sh` | `pops-bios-binutils/` |

## Setup Order

1. `python3 tools/host.py linux -- bash toolchains/build-pops-bios-binutils.sh`
2. `python3 tools/host.py linux -- bash toolchains/build-pops-bios-gcc272.sh`
3. `python3 tools/host.py linux -- bash toolchains/build-pops-bios-gcc323.sh`
4. `bash toolchains/unpack-pops-bios-cc211.sh /path/to/newsos4.2.1Rad.iso`
   (works on Linux or macOS; compiles the open-source `newsos_run.c` ECOFF runner
   and unpacks `CC.211` from the user-supplied ISO into `$PSP2_TOOLCHAINS/pops-bios-cc211`).
