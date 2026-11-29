/*
 * PlayStation 1 System ROM (PAL Shell 0x8003E830..0x8003E9F0)
 * PS-X SDK libapi / libc kernel vector call stubs (100% byte-exact).
 */

	.set noreorder
	.text

	.macro STUB name, tbl, fn
	.balign 16
	.globl \name
\name:
	li	$t2, \tbl
	jr	$t2
	li	$t1, \fn
	nop
	.endm

	.balign 16
	.globl __main
__main:
	jr	$ra
	nop
	nop
	nop

	STUB SystemError,         0xa0, 0xa1
	STUB TestEvent,           0xb0, 0x0b
	STUB SysEnqIntRP,         0xc0, 0x02
	STUB OpenEvent,           0xb0, 0x08
	STUB EnableEvent,         0xb0, 0x0c
	STUB SysDeqIntRP,         0xc0, 0x03

	.balign 16
	.globl ExitCriticalSection
ExitCriticalSection:
	li	$a0, 2
	syscall
	jr	$ra
	nop

	STUB DeliverEvent,        0xb0, 0x07
	STUB ReturnFromException, 0xb0, 0x17

	.balign 16
	.globl EnterCriticalSection
EnterCriticalSection:
	li	$a0, 1
	syscall
	jr	$ra
	nop

	STUB FlushCache,          0xa0, 0x44
	STUB GPU_cw,              0xa0, 0x49
	STUB HookEntryInt,        0xb0, 0x19

	.balign 16
	.word	0x00007350, 0x00470000
	.globl _96_remove
_96_remove:
	li	$t2, 0xa0
	jr	$t2
	li	$t1, 0x72
	nop
	nop
	nop

	STUB ChangeClearPAD,      0xb0, 0x5b
	STUB ChangeClearRCnt,     0xc0, 0x0a
	STUB ResetEntryInt,       0xb0, 0x18
	STUB strcmp,              0xa0, 0x17
	STUB bzero,               0xa0, 0x28
	STUB printf,              0xa0, 0x3f
	STUB strlen,              0xa0, 0x1b
	STUB memcpy,              0xa0, 0x2a
	STUB bcopy,               0xa0, 0x27
	STUB setjmp,              0xa0, 0x13

	.balign 16
	.word	0x00017350, 0x00470000
	.globl puts
puts:
	li	$t2, 0xb0
	jr	$t2
	li	$t1, 0x3f
	nop
	nop
	nop
