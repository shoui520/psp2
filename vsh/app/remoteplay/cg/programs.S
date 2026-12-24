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

	PROGRAM g_resizeVpGxp, "resize.vp.gxp"
	PROGRAM g_lanczos2FpGxp, "lanczos2.fp.gxp"
	PROGRAM g_linearFpGxp, "linear.fp.gxp"
	PROGRAM g_resizeFpGxp, "resize.fp.gxp"
