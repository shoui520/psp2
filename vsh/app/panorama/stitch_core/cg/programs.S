/*
 * Panorama stitch_core GPU programs (gxm_shaders.cpp): compiled from Cg source by
 * psp2cgc (tools/cgc.py via vsh/paf/cg/cg.cmake) and embedded as initialized data.
 */

	.macro PROGRAM symbol, file
	.section .data.\symbol, "aw"
	.balign 4
	.global \symbol
	.type \symbol, %object
\symbol:
	.incbin "\file"
	.size \symbol, . - \symbol
	.endm

	PROGRAM g_stitch_warp_f_gxp, "warp.fp.gxp"
	PROGRAM g_stitch_warp_v_gxp, "warp.vp.gxp"
	PROGRAM g_stitch_tex_f_gxp, "tex.fp.gxp"
	PROGRAM g_stitch_tex_v_gxp, "tex.vp.gxp"
	PROGRAM g_stitch_line_f_gxp, "line.fp.gxp"
	PROGRAM g_stitch_line_v_gxp, "line.vp.gxp"
	PROGRAM g_stitch_clear_f_gxp, "clear.fp.gxp"
	PROGRAM g_stitch_clear_v_gxp, "clear.vp.gxp"
