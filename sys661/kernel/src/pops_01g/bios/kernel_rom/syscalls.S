/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC0D8D0..0xBFC0D970)
 * A0 vector and critical-section syscall trampolines.
 */

	.set noreorder
	.text

	.macro A0_STUB name, num
	.globl \name
\name:
	addiu	$t2, $zero, 0x00a0
	jr	$t2
	addiu	$t1, $zero, \num
	nop
	.endm

	A0_STUB _a0_system_error_unbootable, 0x3a
	A0_STUB _a0_system_error_unresolvable, 0x40
	A0_STUB _a0_set_mem_stub, 0x4f
	A0_STUB _a0_50, 0x50
	A0_STUB _a0_52, 0x52
	A0_STUB _a0_53, 0x53
	A0_STUB _a0_9a, 0x9a
	A0_STUB _a0_9b, 0x9b
	A0_STUB _a0_a1, 0xa1

	.globl EnterCriticalSection
EnterCriticalSection:
	addiu	$a0, $zero, 1
	syscall
	jr	$ra
	nop
