/*
 * PlayStation 1 System ROM (NTSC Shell 0x800399C8..0x80039AC0)
 * PS-X SDK libgte COP2 geometry setup routines (part 1, before SetFogNear).
 */

	.set noreorder
	.set noat
	.text

.ifdef PAL_SHELL
	.word	0x00097350, 0x00470000
.else
	.word	0x00097350, 0x00460000
.endif

	.globl InitGeom
InitGeom:
	lui	$at, %hi(g_gteSaveRa)
	sw	$ra, %lo(g_gteSaveRa)($at)
	jal	_patch_gte
	nop
	lui	$ra, %hi(g_gteSaveRa)
	lw	$ra, %lo(g_gteSaveRa)($ra)
	nop
	mfc0	$v0, $12
	lui	$v1, 0x4000
	or	$v0, $v0, $v1
	mtc0	$v0, $12
	nop
	addiu	$t0, $zero, 341
	ctc2	$t0, $29
	nop
	addiu	$t0, $zero, 256
	ctc2	$t0, $30
	nop
	addiu	$t0, $zero, 1000
	ctc2	$t0, $26
	nop
	addiu	$t0, $zero, -4194
	ctc2	$t0, $27
	nop
	lui	$t0, 0x0140
	ctc2	$t0, $28
	nop
	ctc2	$zero, $24
	ctc2	$zero, $25
	nop
	jr	$ra
	nop
	nop
	nop

	.globl SetGeomOffset
SetGeomOffset:
	sll	$a0, $a0, 16
	sll	$a1, $a1, 16
	ctc2	$a0, $24
	ctc2	$a1, $25
	jr	$ra
	nop
	nop
	nop

	.globl SetGeomScreen
SetGeomScreen:
	ctc2	$a0, $26
	jr	$ra
	nop
	nop

	.globl SetBackColor
SetBackColor:
	sll	$a0, $a0, 4
	sll	$a1, $a1, 4
	sll	$a2, $a2, 4
	ctc2	$a0, $13
	ctc2	$a1, $14
	ctc2	$a2, $15
	jr	$ra
	nop

	.globl SetFarColor
SetFarColor:
	sll	$a0, $a0, 4
	sll	$a1, $a1, 4
	sll	$a2, $a2, 4
	ctc2	$a0, $21
	ctc2	$a1, $22
	ctc2	$a2, $23
	jr	$ra
	nop

	.data
	.balign 16
	.globl g_gteSaveRa
g_gteSaveRa:
	.word	0, 0, 0, 0
