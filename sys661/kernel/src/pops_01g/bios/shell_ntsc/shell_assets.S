/*
 * PlayStation 1 System ROM (NTSC Shell)
 * Binary assets included at build time from PSP2_FW_DIR (never committed to git)
 * plus PS-X SDK library version/copyright markers.
 */

	.section .data.asset_tim, "aw", @progbits
	.balign 16
	.globl g_timScei
g_timScei:
	.incbin "logo_scei.tim"
	.globl g_timTm
g_timTm:
	.incbin "logo_tm.tim"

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

	.section .data.gte_marker, "aw", @progbits
	.balign 16
	.word 0x00077350, 0x00460000

	.section .data.libetc_copy, "aw", @progbits
	.balign 16
	.asciz "Library Programs (c) 1993-1997 Sony Computer Entertainment Inc., All Rights Reserved."
	.balign 8

	.section .text.spu_marker, "ax", @progbits
	.balign 16
	.word 0x00097350, 0x00460000
