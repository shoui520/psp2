/*
 * PlayStation 1 System ROM (Kernel RAM 0x00000500..0x00000C80)
 * Kernel RAM entry points, A0/B0/C0 syscall dispatchers, COP0 helpers,
 * and C0/B0 function vector tables.
 */

	.set noreorder
	.set noat
	.text

	.globl _start
_start:
	/* 0x0500: Clear Kernel RAM BSS (_fbss.._end) */
	lui	$t0, %hi(kram_clear_bss)
	addiu	$t0, $t0, %lo(kram_clear_bss)
	jr	$t0
	nop

	/* 0x0510: A0 syscall dispatcher */
	.globl a0_dispatch_entry
a0_dispatch_entry:
	lui	$t0, %hi(a0_dispatch)
	addiu	$t0, $t0, %lo(a0_dispatch)
	jr	$t0
	nop

	/* 0x0520: B0 syscall dispatcher */
	.globl b0_dispatch_entry
b0_dispatch_entry:
	lui	$t0, %hi(b0_dispatch)
	addiu	$t0, $t0, %lo(b0_dispatch)
	jr	$t0
	nop

	/* 0x0530: C0 syscall dispatcher */
	.globl c0_dispatch_entry
c0_dispatch_entry:
	lui	$t0, %hi(c0_dispatch)
	addiu	$t0, $t0, %lo(c0_dispatch)
	jr	$t0
	nop

	/* 0x0540: C0(0x1C) AdjustA0Table - copy shared B0 entries into A0 table */
	.globl AdjustA0Table
AdjustA0Table:
	lui	$a1, %hi(g_b0_a0_io_start)
	lui	$a0, %hi(g_b0_a0_io_end)
	addiu	$a1, $a1, %lo(g_b0_a0_io_start)
	addiu	$a2, $zero, 0x0200
	addiu	$a0, $a0, %lo(g_b0_a0_io_end)
1:
	lw	$v0, 0($a1)
	addi	$a1, $a1, 4
	addi	$a2, $a2, 4
	bne	$a1, $a0, 1b
	sw	$v0, -4($a2)

	lui	$a1, %hi(g_b0_a0_stdio_start)
	lui	$a0, %hi(g_b0_a0_stdio_end)
	addiu	$a1, $a1, %lo(g_b0_a0_stdio_start)
	addiu	$a2, $zero, 0x02ec
	addiu	$a0, $a0, %lo(g_b0_a0_stdio_end)
2:
	lw	$v0, 0($a1)
	addi	$a1, $a1, 4
	addi	$a2, $a2, 4
	bne	$a1, $a0, 2b
	sw	$v0, -4($a2)
	jr	$ra
	nop

	/* 0x0598: Zero Kernel RAM BSS (0x00007460..0x00008920) */
	.globl kram_clear_bss
kram_clear_bss:
	lui	$v0, %hi(_fbss)
	addiu	$v0, $v0, %lo(_fbss)
	lui	$v1, %hi(_end)
	addiu	$v1, $v1, %lo(_end)
3:
	sw	$zero, 0($v0)
	addi	$v0, $v0, 4
	sltu	$at, $v0, $v1
	bne	$at, $zero, 3b
	nop
	jr	$ra
	nop

	/* 0x05C4: A0 dispatcher */
a0_dispatch:
	addiu	$t0, $zero, 0x0200
	sll	$t1, $t1, 2
	add	$t0, $t0, $t1
	lw	$t0, 0($t0)
	nop
	jr	$t0
	nop

	/* 0x05E0: B0 dispatcher */
b0_dispatch:
	lui	$t0, %hi(g_b0_table)
	addiu	$t0, $t0, %lo(g_b0_table)
	sll	$t1, $t1, 2
	add	$t0, $t0, $t1
	lw	$t0, 0($t0)
	nop
	jr	$t0
	nop

	/* 0x0600: C0 dispatcher */
c0_dispatch:
	lui	$t0, %hi(g_c0_table)
	addiu	$t0, $t0, %lo(g_c0_table)
	sll	$t1, $t1, 2
	add	$t0, $t0, $t1
	lw	$t0, 0($t0)
	nop
	jr	$t0
	nop

	/* 0x0620: COP0 & syscall helpers */
	.globl get_c0_cause
get_c0_cause:
	mfc0	$v0, $13
	nop
	jr	$ra
	nop

	.globl get_c0_sr
get_c0_sr:
	mfc0	$v0, $12
	nop
	jr	$ra
	nop

	.globl set_c0_sr
set_c0_sr:
	mtc0	$a0, $12
	nop
	jr	$ra
	nop

	.globl do_syscall
do_syscall:
	syscall
	jr	$ra
	nop

	/* 0x065C: B0(0x56) GetC0Table */
	.globl GetC0Table
GetC0Table:
	lui	$v0, %hi(g_c0_table)
	jr	$ra
	addiu	$v0, $v0, %lo(g_c0_table)

	/* 0x0668: B0(0x57) GetB0Table */
	.globl GetB0Table
GetB0Table:
	lui	$v0, %hi(g_b0_table)
	jr	$ra
	addiu	$v0, $v0, %lo(g_b0_table)

	/* 0x0674: C0 syscall vector table (128 entries = 0x200 bytes) */
	.globl g_c0_table
g_c0_table:
	.word	EnqueueTimerAndVblankIrqs	/* 0x00 */
	.word	EnqueueSyscallHandler		/* 0x01 */
	.word	SysEnqIntRP			/* 0x02 */
	.word	SysDeqIntRP			/* 0x03 */
	.word	get_free_EvCB_slot		/* 0x04 */
	.word	get_free_TCB_slot		/* 0x05 */
	.word	ExceptionHandler		/* 0x06 */
	.word	InstallExceptionHandlers	/* 0x07 */
	.word	SysInitMemory			/* 0x08 */
	.word	_start				/* 0x09 */
	.word	ChangeClearRCnt			/* 0x0a */
	.word	stub_c0_0b			/* 0x0b */
	.word	InitDefInt			/* 0x0c */
	.word	SetIrqAutoAck			/* 0x0d */
	.word	null_stub			/* 0x0e */
	.word	null_stub			/* 0x0f */
	.word	null_stub			/* 0x10 */
	.word	null_stub			/* 0x11 */
	.word	InstallDevices			/* 0x12 */
	.word	FlushStdInOutPut		/* 0x13 */
	.word	null_stub			/* 0x14 */
	.word	_cdevinput			/* 0x15 */
	.word	_cdevscan			/* 0x16 */
	.word	_circgetc			/* 0x17 */
	.word	_circputc			/* 0x18 */
	.word	_ioabort			/* 0x19 */
	.word	set_card_find_mode		/* 0x1a */
	.word	KernelRedirect			/* 0x1b */
	.word	AdjustA0Table			/* 0x1c */
	.word	get_card_find_mode		/* 0x1d */
	.space	98 * 4

	/* 0x0874: B0 syscall vector table (256 entries = 0x400 bytes) */
	.globl g_b0_table
g_b0_table:
	.word	alloc_kernel_memory		/* 0x00 */
	.word	free_kernel_memory		/* 0x01 */
	.word	SetRCnt				/* 0x02 */
	.word	GetRCnt				/* 0x03 */
	.word	StartRCnt			/* 0x04 */
	.word	StopRCnt			/* 0x05 */
	.word	ResetRCnt			/* 0x06 */
	.word	DeliverEvent			/* 0x07 */
	.word	OpenEvent			/* 0x08 */
	.word	CloseEvent			/* 0x09 */
	.word	WaitEvent			/* 0x0a */
	.word	TestEvent			/* 0x0b */
	.word	EnableEvent			/* 0x0c */
	.word	DisableEvent			/* 0x0d */
	.word	OpenTh				/* 0x0e */
	.word	CloseTh				/* 0x0f */
	.word	ChangeTh			/* 0x10 */
	.word	0				/* 0x11 */
	.word	InitPAD2			/* 0x12 */
	.word	StartPAD2			/* 0x13 */
	.word	StopPAD2			/* 0x14 */
	.word	PAD_init2			/* 0x15 */
	.word	PAD_dr				/* 0x16 */
	.word	ReturnFromException		/* 0x17 */
	.word	SetDefaultExitFromException	/* 0x18 */
	.word	SetCustomExitFromException	/* 0x19 */
	.word	stub_b0_1a			/* 0x1a */
	.word	stub_b0_1b			/* 0x1b */
	.word	stub_b0_1c			/* 0x1c */
	.word	stub_b0_1d			/* 0x1d */
	.word	stub_b0_1e			/* 0x1e */
	.word	stub_b0_1f			/* 0x1f */
	.word	UnDeliverEvent			/* 0x20 */
	.word	stub_b0_21			/* 0x21 */
	.word	stub_b0_22			/* 0x22 */
	.word	stub_b0_23			/* 0x23 */
	.word	0				/* 0x24 */
	.word	0				/* 0x25 */
	.word	0				/* 0x26 */
	.word	0				/* 0x27 */
	.word	0				/* 0x28 */
	.word	0				/* 0x29 */
	.word	stub_b0_2a			/* 0x2a */
	.word	stub_b0_2b			/* 0x2b */
	.word	0				/* 0x2c */
	.word	0				/* 0x2d */
	.word	0				/* 0x2e */
	.word	0				/* 0x2f */
	.word	0				/* 0x30 */
	.word	0				/* 0x31 */
g_b0_a0_io_start:
	.word	FileOpen			/* 0x32 -> A0(0x00) */
	.word	FileSeek			/* 0x33 -> A0(0x01) */
	.word	FileRead			/* 0x34 -> A0(0x02) */
	.word	FileWrite			/* 0x35 -> A0(0x03) */
	.word	FileClose			/* 0x36 -> A0(0x04) */
	.word	FileIoctl			/* 0x37 -> A0(0x05) */
	.word	exit				/* 0x38 -> A0(0x06) */
	.word	FileGetDeviceFlag		/* 0x39 -> A0(0x07) */
	.word	FileGetc			/* 0x3a -> A0(0x08) */
	.word	FilePutc			/* 0x3b -> A0(0x09) */
g_b0_a0_io_end:
g_b0_a0_stdio_start:
	.word	std_in_getchar			/* 0x3c -> A0(0x3b) */
	.word	std_out_putchar			/* 0x3d -> A0(0x3c) */
	.word	std_in_gets			/* 0x3e -> A0(0x3d) */
	.word	std_out_puts			/* 0x3f -> A0(0x3e) */
g_b0_a0_stdio_end:
	.word	cd				/* 0x40 */
	.word	format				/* 0x41 */
	.word	firstfile2			/* 0x42 */
	.word	nextfile			/* 0x43 */
	.word	FileRename			/* 0x44 */
	.word	FileDelete			/* 0x45 */
	.word	FileUndelete			/* 0x46 */
	.word	AddDevice			/* 0x47 */
	.word	RemoveDevice			/* 0x48 */
	.word	PrintInstalledDevices		/* 0x49 */
	.word	InitCARD2			/* 0x4a */
	.word	StartCARD2			/* 0x4b */
	.word	StopCARD2			/* 0x4c */
	.word	_card_info_subfunc		/* 0x4d */
	.word	_card_write			/* 0x4e */
	.word	_card_read			/* 0x4f */
	.word	_new_card			/* 0x50 */
	.word	Krom2RawAdd			/* 0x51 */
	.word	stub_b0_52			/* 0x52 */
	.word	Krom2Offset			/* 0x53 */
	.word	_get_errno			/* 0x54 */
	.word	_get_error			/* 0x55 */
	.word	GetC0Table			/* 0x56 */
	.word	GetB0Table			/* 0x57 */
	.word	_card_chan			/* 0x58 */
	.word	testdevice			/* 0x59 */
	.word	stub_b0_5a			/* 0x5a */
	.word	ChangeClearPAD			/* 0x5b */
	.word	_card_status			/* 0x5c */
	.word	_card_wait			/* 0x5d */
	.space	162 * 4
	.space	3 * 4
