/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin) GPU programs: compiled from Cg source by
 * psp2cgc (tools/cgc.py via vsh/paf/cg/cg.cmake) and embedded as initialized data.
 */

	.macro PROGRAM symbol, file
	.section .data.\symbol, "aw"
	.balign 4
	.global \symbol
	.type \symbol, %object
\symbol:
	.incbin "\file"
	.balign 4
	.size \symbol, . - \symbol
	.endm

	PROGRAM g_panorama_basic_vp_gxp, "basic.vp.gxp"
	PROGRAM g_panorama_basic_fp_gxp, "basic.fp.gxp"
	PROGRAM g_panorama_cylinder_map_vp_gxp, "cylinder_map.vp.gxp"
	PROGRAM g_panorama_cylinder_map_fp_gxp, "cylinder_map.fp.gxp"
	PROGRAM g_panorama_sphere_map_vp_gxp, "sphere_map.vp.gxp"
	PROGRAM g_panorama_sphere_map_fp_gxp, "sphere_map.fp.gxp"
