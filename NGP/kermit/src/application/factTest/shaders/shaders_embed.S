/*
 * Embed psp2cgc-compiled GXP shader binaries into .rodata (16-byte aligned).
 * Every .gxp is compiled at build time from clean .vp/.fp Cg sources via tools/cgc.py.
 */
	.section .rodata, "a", %progbits

.macro EMBED_GXP name, path
	.balign 16
	.global _binary_\name\()_gxp_start
_binary_\name\()_gxp_start:
	.incbin "\path"
	.global _binary_\name\()_gxp_end
_binary_\name\()_gxp_end:
.endm

/* factTest shaders (test_gxm.c, objectTest.cpp, compassTest.cpp) */
EMBED_GXP clear_v,           "shaders/clear_v.gxp"
EMBED_GXP clear_f,           "shaders/clear_f.gxp"
EMBED_GXP clear_2d_v,        "shaders/clear_2d_v.gxp"
EMBED_GXP clear_black_f,     "shaders/clear_black_f.gxp"
EMBED_GXP basic_v,           "shaders/basic_v.gxp"
EMBED_GXP basic_wvp_v,       "shaders/basic_wvp_v.gxp"
EMBED_GXP basic_f,           "shaders/basic_f.gxp"
EMBED_GXP oriduru_v,         "shaders/oriduru_v.gxp"
EMBED_GXP oriduru_f,         "shaders/oriduru_f.gxp"
EMBED_GXP quad2d_v,          "shaders/quad2d_v.gxp"
EMBED_GXP quad2d_f,          "shaders/quad2d_f.gxp"

/* libpd/gpuTest shaders (gpuTest/gpuTest.cpp) */
EMBED_GXP albedo_0_f,        "shaders/albedo_0_f.gxp"
EMBED_GXP albedo_0_rand_f,   "shaders/albedo_0_rand_f.gxp"
EMBED_GXP albedo_1_f,        "shaders/albedo_1_f.gxp"
EMBED_GXP albedo_1_rand_f,   "shaders/albedo_1_rand_f.gxp"
EMBED_GXP albedo_2_rand_f,   "shaders/albedo_2_rand_f.gxp"
EMBED_GXP displace_0_v,      "shaders/displace_0_v.gxp"
EMBED_GXP displace_0_rand_v, "shaders/displace_0_rand_v.gxp"
EMBED_GXP displace_1_v,      "shaders/displace_1_v.gxp"
EMBED_GXP displace_1_rand_v, "shaders/displace_1_rand_v.gxp"
EMBED_GXP displace_2_v,      "shaders/displace_2_v.gxp"
EMBED_GXP displace_2_rand_v, "shaders/displace_2_rand_v.gxp"
