/*
 * Second libgcc 32-bit signed division copy linked into psp2swu after setjmp.S
 * (0x811c1f10..0x811c21ca), matching Sony's FreeType/GCC48 link unit alongside
 * PAF's copy at 0x81116f39.
 */
#define L_divsi3
#define divsi3 ft2_divsi3
#define aeabi_idiv ft2_aeabi_idiv
#define aeabi_idivmod ft2_aeabi_idivmod
#include "lib1funcs.S"
