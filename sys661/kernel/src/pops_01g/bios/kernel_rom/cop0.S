/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC03950..0xBFC03990)
 * COP0 and stack register helpers: GetSp, GetCause, GetSr, SetSr, rfe_return.
 */

	.set noreorder
	.text

	.globl GetSp
GetSp:
	jr	$ra
	addu	$v0, $sp, $zero

	.globl GetCause
GetCause:
	mfc0	$v0, $13
	nop
	jr	$ra
	nop

	.globl GetSr
GetSr:
	mfc0	$v0, $12
	nop
	jr	$ra
	nop

	.globl SetSr
SetSr:
	mtc0	$a0, $12
	nop
	jr	$ra
	nop

	.globl rfe_return
rfe_return:
	jr	$ra
	rfe
