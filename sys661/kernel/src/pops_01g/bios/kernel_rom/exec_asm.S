/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC03CF0..0xBFC03D80)
 * Executable launcher: Exec (A0:0x43).
 */

	.set noreorder
	.text

	.globl exec_go
exec_go:
	sw	$s0, 56($a0)
	lw	$t0, 28($a0)		/* b_size */
	sw	$ra, 52($a0)
	sw	$sp, 40($a0)
	sw	$fp, 44($a0)
	sw	$gp, 48($a0)
	beq	$t0, $zero, 2f
	addu	$s0, $a0, $zero
	lw	$t1, 24($a0)		/* b_addr */
	nop
1:
	addi	$t0, $t0, -4
	sw	$zero, 0($t1)
	bgtz	$t0, 1b
	addi	$t1, $t1, 4
2:
	lw	$t0, 32($a0)		/* s_addr */
	nop
	beq	$t0, $zero, 3f
	nop
	lw	$t1, 36($a0)		/* s_size */
	nop
	add	$t0, $t0, $t1
	addu	$sp, $t0, $zero
	addu	$fp, $sp, $zero
3:
	lw	$t3, 0($a0)		/* pc0 */
	lw	$gp, 4($a0)		/* gp0 */
	addu	$a0, $a1, $zero
	jalr	$t3
	addu	$a1, $a2, $zero
	lw	$ra, 52($s0)
	lw	$sp, 40($s0)
	lw	$fp, 44($s0)
	lw	$gp, 48($s0)
	lw	$s0, 56($s0)
	jr	$ra
	addiu	$v0, $zero, 1
	nop
