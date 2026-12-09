# CoolRISC 816 (`c816`) GCC Backend Provenance

The files in this directory are the GNU C Compiler `c816` target backend
(Xemics / EM Microelectronic / CSEM CoolRISC 816, GCC 4.4.x API, GPLv2/GPLv3),
originally authored by Christian Iseli, Philippe Moeschler, Stephane Clog, and
Vincent Choplin (Raisonance).

Obtained from `https://github.com/pelrun/ghidra-cr816` under `reference/c816/`
and normalized to Unix LF line endings so GNU `gcc-4.4.7` builds cleanly on Linux
via [../build-c816-gcc.sh](../build-c816-gcc.sh).

Local fixes applied for 64-bit hosts and GCC 4.4.7 compatibility:
- `c816-protos.h`: added prototypes for all `output_*` and backend helper
  functions called by `insn-output.c` / `insn-emit.c` so `const char *`
  pointers are not truncated to `int` on LP64 hosts (`final_scan_insn`).
- `c816.md`: moved the `nop` `define_insn` before `movqi` so `CODE_FOR_movqi`
  is non-zero (GCC 4.4.7 `caller-save.c` reserves `0` as uncached sentinel).
- `lib1funcs.asm`: added missing operand separator comma in `mulsi3`
  (`mul i1h, i0h, i0l`).
