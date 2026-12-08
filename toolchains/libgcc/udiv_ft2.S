/*
 * Second libgcc 32-bit unsigned division copy linked into psp2swu after idiv_ft2.S
 * (0x811c21d0..0x811c2452), matching Sony's FreeType/GCC48 link unit alongside
 * PAF's copy at 0x81117511.
 */
#define L_udivsi3
#define udivsi3 ft2_udivsi3
#define aeabi_uidiv ft2_aeabi_uidiv
#define aeabi_uidivmod ft2_aeabi_uidivmod
#include "lib1funcs.S"
