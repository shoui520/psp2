/*
 * Build-time embedding of the compiled ePSP MIPS light.prx (DATA.PSP) and
 * optional external mini-PSP flash0 ramdisk into SceCompatDiagTest .rodata.
 */

	.section .rodata.compat_payloads, "a"
	.balign 16

	.global g_compatFlash0Start
	.global g_compatFlash0End
g_compatFlash0Start:
#ifdef COMPAT_FLASH0_BIN
	.incbin COMPAT_FLASH0_BIN
#endif
g_compatFlash0End:

	.balign 16
	.global g_compatLightPrxStart
	.global g_compatLightPrxEnd
g_compatLightPrxStart:
#ifdef COMPAT_LIGHT_PRX
	.incbin COMPAT_LIGHT_PRX
#endif
g_compatLightPrxEnd:
