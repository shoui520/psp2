/*
 * ActivityPanel GPU programs compiled by psp2cgc (tools/cgc.py via cg.cmake).
 */

	.macro PROGRAM symbol, file
	.section .rodata.\symbol, "a"
	.balign 4
	.global \symbol
	.type \symbol, %object
\symbol:
	.incbin "\file"
	.size \symbol, . - \symbol
	.global \symbol\()_size
	.balign 4
\symbol\()_size:
	.word . - \symbol - 4
	.endm

	PROGRAM g_activityPanelVpGxp, "activity_panel.vp.gxp"
	PROGRAM g_activityPanelFpGxp, "activity_panel.fp.gxp"
	PROGRAM g_activityUserPanelFpGxp, "activity_user_panel.fp.gxp"
