/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC0D850..0xBFC0D880)
 * Clear user RAM (0xA0010000 up to current stack pointer in KSEG1).
 */

	.set noreorder
	.set noat
	.text
	.globl clear_user_ram
clear_user_ram:
	lui	$t1, 0xa001
	addiu	$t1, $t1, 0
	move	$t2, $sp
	lui	$at, 0xa000
	or	$t2, $t2, $at
1:
	sw	$zero, 0($t1)
	addi	$t1, $t1, 4
	bne	$t1, $t2, 1b
	nop
	jr	$ra
	nop
	nop
