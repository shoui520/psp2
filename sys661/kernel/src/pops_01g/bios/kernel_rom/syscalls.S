/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC0D880..0xBFC0DC60)
 * Kernel A0/B0/C0 and SYSCALL trampolines (62 stubs).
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

	.macro B0_STUB name, num
	.globl \name
\name:
	addiu	$t2, $zero, 0x00b0
	jr	$t2
	addiu	$t1, $zero, \num
	nop
	.endm

	.macro C0_STUB name, num
	.globl \name
\name:
	addiu	$t2, $zero, 0x00c0
	jr	$t2
	addiu	$t1, $zero, \num
	nop
	.endm

	B0_STUB putchar, 0x3d
	B0_STUB open, 0x32
	B0_STUB close, 0x36
	B0_STUB read, 0x34

	.globl ExitCriticalSection
ExitCriticalSection:
	addiu	$a0, $zero, 2
	syscall
	jr	$ra
	nop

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

	B0_STUB DeliverEvent, 0x07
	B0_STUB ReturnFromException, 0x17
	B0_STUB UnDeliverEvent, 0x20
	B0_STUB SetDefaultExitFromException, 0x18
	B0_STUB OpenEvent, 0x08
	B0_STUB EnableEvent, 0x0c
	B0_STUB CloseEvent, 0x09
	B0_STUB TestEvent, 0x0b
	B0_STUB AddDevice, 0x47
	B0_STUB _card_read_b0, 0x4f
	B0_STUB _new_card_b0, 0x50
	B0_STUB _card_write_b0, 0x4e
	B0_STUB _init_card_b0, 0x58
	B0_STUB _card_status_b0, 0x4d
	B0_STUB InitCard2, 0x4a
	B0_STUB StartCard2, 0x4b
	B0_STUB getchar, 0x3c
	B0_STUB write, 0x35
	B0_STUB cd_stub_b0_40, 0x40
	B0_STUB InitPad2, 0x12
	B0_STUB StartPad2, 0x13
	B0_STUB _b0_15, 0x15
	B0_STUB _b0_16, 0x16
	B0_STUB sys_alloc_kernel_mem, 0x00

	C0_STUB SysEnqIntRP, 0x02
	C0_STUB SysDeqIntRP, 0x03
	C0_STUB AdjustA0Table, 0x1c
	C0_STUB InstallExceptionHandlers, 0x07
	C0_STUB InstallDevices, 0x12
	C0_STUB SysInitMemory, 0x08
	C0_STUB EnqueueTimerAndVblankIrqs, 0x01
	C0_STUB InitDefInt, 0x0c
	C0_STUB EnqueueTimerAndVblankIrqs0, 0x00
	C0_STUB SetupFileIO, 0x1a
	C0_STUB _c0_1d, 0x1d
	C0_STUB _c0_1b, 0x1b
	C0_STUB _c0_15, 0x15
	C0_STUB _c0_16, 0x16
	C0_STUB _c0_17, 0x17
	C0_STUB _c0_19, 0x19

	A0_STUB _a0_enqueue_cd_intr, 0xa2
	A0_STUB _a0_dequeue_cd_intr, 0xa3
	A0_STUB _a0_cd_init_subfunc, 0x95
	A0_STUB _a0_cd_async_seek_l, 0x78
	A0_STUB _a0_cd_async_read_sector, 0x7e
	A0_STUB _a0_cd_async_get_status, 0x7c
	A0_STUB _a0_85, 0x85
