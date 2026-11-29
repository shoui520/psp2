/*
 * PlayStation 1 System ROM (NTSC Shell 0x80039B10..0x80039D80)
 * PS-X SDK libgte COP2 matrix/transform/patch routines (part 2).
 */

	.set noreorder
	.set noat
	.text

	.balign 16
	.globl SetColorMatrix
SetColorMatrix:
	lw	$t0, 0($a0)
	lw	$t1, 4($a0)
	lw	$t2, 8($a0)
	lw	$t3, 12($a0)
	lw	$t4, 16($a0)
	ctc2	$t0, $16
	ctc2	$t1, $17
	ctc2	$t2, $18
	ctc2	$t3, $19
	ctc2	$t4, $20
	jr	$ra
	nop

	.balign 16
	.globl SetLightMatrix
SetLightMatrix:
	lw	$t0, 0($a0)
	lw	$t1, 4($a0)
	lw	$t2, 8($a0)
	lw	$t3, 12($a0)
	lw	$t4, 16($a0)
	ctc2	$t0, $8
	ctc2	$t1, $9
	ctc2	$t2, $10
	ctc2	$t3, $11
	ctc2	$t4, $12
	jr	$ra
	nop

	.balign 16
	.globl SetRotMatrix
SetRotMatrix:
	lw	$t0, 0($a0)
	lw	$t1, 4($a0)
	lw	$t2, 8($a0)
	lw	$t3, 12($a0)
	lw	$t4, 16($a0)
	ctc2	$t0, $0
	ctc2	$t1, $1
	ctc2	$t2, $2
	ctc2	$t3, $3
	ctc2	$t4, $4
	jr	$ra
	nop

	.balign 16
	.globl SetTransMatrix
SetTransMatrix:
	lw	$t0, 20($a0)
	lw	$t1, 24($a0)
	lw	$t2, 28($a0)
	ctc2	$t0, $5
	ctc2	$t1, $6
	ctc2	$t2, $7
	jr	$ra
	nop

	.balign 16
	.globl RotAverageNclip3
RotAverageNclip3:
	lwc2	$0, 0($a0)
	lwc2	$1, 4($a0)
	lwc2	$2, 0($a1)
	lwc2	$3, 4($a1)
	lwc2	$4, 0($a2)
	lwc2	$5, 4($a2)
	nop
	.word	0x4a280030		/* rtpt */
	lw	$t0, 32($sp)
	cfc2	$t1, $31
	nop
	sw	$t1, 0($t0)
	.word	0x4b400006		/* nclip */
	lw	$t0, 16($sp)
	lw	$t1, 20($sp)
	lw	$t2, 24($sp)
	mfc2	$v0, $24
	nop
	bgtz	$v0, .Lrot_vis
	nop
	b	.Lrot_ret
	nop
.Lrot_vis:
	swc2	$12, 0($a3)
	swc2	$13, 0($t0)
	swc2	$14, 0($t1)
	swc2	$8, 0($t2)
	nop
	.word	0x4b58002d		/* avsz3 */
	lw	$t1, 28($sp)
	mfc2	$t0, $7
	nop
	sw	$t0, 0($t1)
.Lrot_ret:
	jr	$ra
	nop
	nop
	nop

	.balign 16
	.globl NormalColorDpq
NormalColorDpq:
	lwc2	$0, 0($a0)
	lwc2	$1, 4($a0)
	lwc2	$6, 0($a1)
	mtc2	$a2, $8
	nop
	.word	0x4ae80413		/* ncds */
	swc2	$22, 0($a3)
	jr	$ra
	nop
	nop
	nop
	nop

	.balign 16
	.globl _patch_gte
_patch_gte:
	lui	$at, %hi(g_patchGteRa)
	sw	$ra, %lo(g_patchGteRa)($at)
	jal	EnterCriticalSection
	nop
	addiu	$t1, $zero, 0x56
	addiu	$t2, $zero, 0xb0
	jalr	$t2
	nop
	lw	$v0, 24($v0)
	nop
	addiu	$v0, $v0, 40
	move	$t7, $v0
	la	$t2, .Lgte_excp_orig
	la	$t1, .Lgte_excp_patch
.Lpatch_cmp:
	lw	$v1, 0($t2)
	lw	$t3, 0($v0)
	addiu	$t2, $t2, 4
	bne	$v1, $t3, .Lpatch_done
	addiu	$v0, $v0, 4
	bne	$t2, $t1, .Lpatch_cmp
	nop
	move	$v0, $t7
	la	$t2, .Lgte_excp_patch
	la	$t1, .Lgte_excp_end
.Lpatch_copy:
	lw	$v1, 0($t2)
	nop
	sw	$v1, 0($v0)
	addiu	$t2, $t2, 4
	bne	$t2, $t1, .Lpatch_copy
	addiu	$v0, $v0, 4
.Lpatch_done:
	jal	FlushCache
	nop
	jal	ExitCriticalSection
	nop
	lui	$ra, %hi(g_patchGteRa)
	lw	$ra, %lo(g_patchGteRa)($ra)
	nop
	jr	$ra
	nop

.Lgte_excp_orig:
	sw	$at, 4($k0)
	sw	$v0, 8($k0)
	sw	$v1, 12($k0)
	sw	$ra, 124($k0)
	mfc0	$v1, $14
	nop
.Lgte_excp_patch:
	sw	$at, 4($k0)
	sw	$v0, 8($k0)
	mfc0	$v0, $13
	sw	$v1, 12($k0)
	mfc0	$v1, $14
	sw	$ra, 124($k0)
.Lgte_excp_end:
	nop

	.balign 16
	.globl SetDQA
SetDQA:
	ctc2	$a0, $27
	jr	$ra
	nop
	nop

	.balign 16
	.globl SetDQB
SetDQB:
	ctc2	$a0, $28
	jr	$ra
	nop
	nop

	.bss
	.balign 4
	.globl g_patchGteRa
g_patchGteRa:
	.space	4
