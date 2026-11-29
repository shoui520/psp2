/*
 * PlayStation 1 System ROM (NTSC Shell 0x8003EB50..0x8003ECD0)
 * PS-X SDK libapi / libc BIOS syscall stubs.
 */

	.set noreorder
	.set noat
	.text

	.macro BIOS_CALL name, vec, fn
	.balign 16
	.globl \name
\name:
	addiu	$t2, $zero, \vec
	jr	$t2
	addiu	$t1, $zero, \fn
	nop
	.endm

	.balign 16
	.globl __main
__main:
	jr	$ra
	nop
	nop
	nop

	BIOS_CALL TestEvent, 0xb0, 0x0b
	BIOS_CALL SysEnqIntRP, 0xc0, 0x02
	BIOS_CALL OpenEvent, 0xb0, 0x08
	BIOS_CALL EnableEvent, 0xb0, 0x0c
	BIOS_CALL SysDeqIntRP, 0xc0, 0x03
	BIOS_CALL DeliverEvent, 0xb0, 0x07

	.balign 16
	.globl ExitCriticalSection
ExitCriticalSection:
	addiu	$a0, $zero, 2
	syscall
	jr	$ra
	nop

	BIOS_CALL ReturnFromException, 0xb0, 0x17

	.balign 16
	.globl EnterCriticalSection
EnterCriticalSection:
	addiu	$a0, $zero, 1
	syscall
	jr	$ra
	nop

	BIOS_CALL FlushCache, 0xa0, 0x44
	BIOS_CALL GPU_cw, 0xa0, 0x49
	BIOS_CALL HookEntryInt, 0xb0, 0x19
	.word	0x00007350, 0x00460000

	.globl _96_remove
_96_remove:
	addiu	$t2, $zero, 0xa0
	jr	$t2
	addiu	$t1, $zero, 0x72
	nop

	BIOS_CALL ChangeClearRCnt, 0xc0, 0x0a
	BIOS_CALL ChangeClearPAD, 0xb0, 0x5b
	BIOS_CALL ResetEntryInt, 0xb0, 0x18
	BIOS_CALL strlen, 0xa0, 0x1b
	BIOS_CALL printf, 0xa0, 0x3f
	BIOS_CALL bcopy, 0xa0, 0x27
	BIOS_CALL setjmp, 0xa0, 0x13
	.word	0x00017350, 0x00460000

	.globl puts
puts:
	addiu	$t2, $zero, 0xb0
	jr	$t2
	addiu	$t1, $zero, 0x3f
	nop
	.balign 16
