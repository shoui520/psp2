	.macro PROGRAM symbol, file
	.section .rodata.\symbol, "a"
	.balign 4
	.global \symbol
	.type \symbol, %object
\symbol:
	.incbin "\file"
	.balign 4
	.size \symbol, . - \symbol
	.endm

	PROGRAM g_listEdgeVpGxp, "list_edge.vp.gxp"
	PROGRAM g_listEdgeFpGxp, "list_edge.fp.gxp"
