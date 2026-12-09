/*
 * Optional external Marvell 8787 (Robin) manufacturing firmware images for
 * ScePdWlanBtLab.
 *
 * Binary firmware blobs are kept outside git; pass WLANBT_MFG_AX_BIN and/or
 * WLANBT_MFG_WX_BIN at make time to embed the exact Robin Ax/Wx FP57_MFG
 * images into .rodata.
 */

	.section .rodata.wlanbt_mfg_fw, "a", %progbits
	.balign 8

	.global g_wlanbtMfgAxFw
	.global g_wlanbtMfgAxFwEnd
g_wlanbtMfgAxFw:
#ifdef WLANBT_MFG_AX_BIN
	.incbin WLANBT_MFG_AX_BIN
#endif
g_wlanbtMfgAxFwEnd:

	.balign 8
	.global g_wlanbtMfgWxFw
	.global g_wlanbtMfgWxFwEnd
g_wlanbtMfgWxFw:
#ifdef WLANBT_MFG_WX_BIN
	.incbin WLANBT_MFG_WX_BIN
#endif
g_wlanbtMfgWxFwEnd:
