/*
 * PlayStation 1 System ROM (PAL Shell)
 * Binary assets included at build time from PSP2_FW_DIR (never committed to git)
 * plus PS-X SDK library version/copyright markers.
 */

	.section .data.asset_tmd, "aw", @progbits
	.balign 16
	.globl g_tmdDiamond
g_tmdDiamond:
	.incbin "logo_diamond.tmd"

	.section .data.asset_vab, "aw", @progbits
	.balign 16
	.globl g_vabChime
g_vabChime:
	.incbin "boot_chime.vab"

	.section .data.asset_tim, "aw", @progbits
	.balign 16
	.globl g_timScei
g_timScei:
	.incbin "logo_scei.tim"
	.globl g_timTm
g_timTm:
	.incbin "logo_tm.tim"

	.section .data.gte_marker, "aw", @progbits
	.balign 16
	.word 0x00077350, 0x00470000

	.section .data.libetc_copy, "aw", @progbits
	.balign 16
	.asciz "Library Programs (c) 1993-1997 Sony Computer Entertainment Inc., All Rights Reserved."
	.balign 4

	.section .data.etc_marker, "aw", @progbits
	.balign 16
	.word 0x00067350, 0x00470000

/*
 * Strong .bss placement for COMMON symbols so GNU ld preserves psylink's
 * exact .sbss / large-COMMON layout (GNU ld hashes SHN_COMMON symbols).
 */
	.section .bss.pal_sbss, "aw", @nobits
	.balign 16
	.globl g_checkLicense, g_dispH, g_regionCode
g_checkLicense:	.space 4
g_dispH:	.space 4
	.balign 16
g_regionCode:	.space 8
	.balign 16
	.globl g_sndState0, g_chordPlaying, g_sndState2, g_sndState3, g_sndState4, g_vabId
g_sndState0:	.space 2
g_chordPlaying:	.space 2
g_sndState2:	.space 2
g_sndState3:	.space 2
g_sndState4:	.space 2
g_vabId:	.space 2
	.balign 16
	.globl g_numLicenseSprites
g_numLicenseSprites:	.space 4
	.balign 16
	.globl g_curVabHdr, g_curProgTbl, g_keyOnHi, g_keyOffHi, g_sndPad0
	.globl g_revOnLo, g_curToneTbl, g_sndPad1, g_keyOnLo, g_keyOffLo, g_revOnHi
g_curVabHdr:	.space 4
g_curProgTbl:	.space 4
g_keyOnHi:	.space 2
g_keyOffHi:	.space 2
g_sndPad0:	.space 4
g_revOnLo:	.space 2
	.balign 4
g_curToneTbl:	.space 4
g_sndPad1:	.space 4
g_keyOnLo:	.space 2
g_keyOffLo:	.space 2
g_revOnHi:	.space 2
	.balign 16
	.globl g_spuTransType, g_spuRevReserved, g_spuInTransfer
	.globl g_spuDmaEvent, g_spuRevOn, g_spuFd
g_spuTransType:		.space 4
g_spuRevReserved:	.space 4
g_spuInTransfer:	.space 4
g_spuDmaEvent:		.space 4
g_spuRevOn:		.space 4
g_spuFd:		.space 4

	.section .bss.gpu_clearpkt, "aw", @nobits
	.balign 16
	.globl g_clearPkt, g_clearPkt2
g_clearPkt:	.space 40
g_clearPkt2:	.space 16

	.section .bss.pal_3d_common, "aw", @nobits
	.balign 16
	.globl g_db, g_tmdPolys
g_db:		.space 8464
g_tmdPolys:	.space 21600

	.section .bss.pal_cd_common, "aw", @nobits
	.balign 16
	.globl g_cdIntRP, g_licenseStr
g_cdIntRP:	.space 32
g_licenseStr:	.space 76
