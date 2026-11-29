/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC042A0..0xBFC04610)
 * Kernel A0/B0/C0 dispatch stub installer, A0 table installer, and A0 table.
 */

	.set noreorder
	.text

	/* A0:0x45 - install A0/B0/C0 entry trampolines from Kernel RAM to 0xA0..0xD0 */
	.globl install_a0_stub
install_a0_stub:
	lui	$a0, 0xa000
	lui	$a1, 0xa000
	addiu	$a0, $a0, 0x0510
	addiu	$a1, $a1, 0x0540
	addiu	$a2, $zero, 0x00a0
1:
	lw	$a3, 0($a0)
	addi	$a0, $a0, 4
	addi	$a2, $a2, 4
	bne	$a0, $a1, 1b
	sw	$a3, -4($a2)
	jr	$ra
	nop

	/* Copy A0 function pointer table from ROM to 0x200..0x504 */
	.globl install_a0_table
install_a0_table:
	lui	$a0, %hi(g_a0Table)
	lui	$a1, %hi(g_a0TableEnd)
	addiu	$a0, $a0, %lo(g_a0Table)
	addiu	$a1, $a1, %lo(g_a0TableEnd)
	addiu	$a2, $zero, 0x0200
2:
	lw	$a3, 0($a0)
	addi	$a0, $a0, 4
	addi	$a2, $a2, 4
	bne	$a0, $a1, 2b
	sw	$a3, -4($a2)
	jr	$ra
	nop

	.globl g_a0Table
g_a0Table:
	.word	rom_nop			/* 0x00 */
	.word	rom_nop			/* 0x01 */
	.word	rom_nop			/* 0x02 */
	.word	rom_nop			/* 0x03 */
	.word	rom_nop			/* 0x04 */
	.word	rom_nop			/* 0x05 */
	.word	rom_nop			/* 0x06 */
	.word	rom_nop			/* 0x07 */
	.word	rom_nop			/* 0x08 */
	.word	rom_nop			/* 0x09 */
	.word	todigit			/* 0x0a */
	.word	atof			/* 0x0b */
	.word	strtoul			/* 0x0c */
	.word	strtol			/* 0x0d */
	.word	abs			/* 0x0e */
	.word	labs			/* 0x0f */
	.word	atoi			/* 0x10 */
	.word	atol			/* 0x11 */
	.word	atob			/* 0x12 */
	.word	setjmp			/* 0x13 */
	.word	longjmp			/* 0x14 */
	.word	strcat			/* 0x15 */
	.word	strncat			/* 0x16 */
	.word	strcmp			/* 0x17 */
	.word	strncmp			/* 0x18 */
	.word	strcpy			/* 0x19 */
	.word	strncpy			/* 0x1a */
	.word	strlen			/* 0x1b */
	.word	index			/* 0x1c */
	.word	rindex			/* 0x1d */
	.word	strchr			/* 0x1e */
	.word	strrchr			/* 0x1f */
	.word	strpbrk			/* 0x20 */
	.word	strspn			/* 0x21 */
	.word	strcspn			/* 0x22 */
	.word	strtok			/* 0x23 */
	.word	strstr			/* 0x24 */
	.word	toupper			/* 0x25 */
	.word	tolower			/* 0x26 */
	.word	bcopy			/* 0x27 */
	.word	bzero			/* 0x28 */
	.word	bcmp			/* 0x29 */
	.word	memcpy			/* 0x2a */
	.word	memset			/* 0x2b */
	.word	memmove			/* 0x2c */
	.word	memcmp			/* 0x2d */
	.word	memchr			/* 0x2e */
	.word	rand			/* 0x2f */
	.word	srand			/* 0x30 */
	.word	qsort			/* 0x31 */
	.word	strtod			/* 0x32 */
	.word	malloc			/* 0x33 */
	.word	free			/* 0x34 */
	.word	lsearch			/* 0x35 */
	.word	bsearch			/* 0x36 */
	.word	calloc			/* 0x37 */
	.word	realloc			/* 0x38 */
	.word	InitHeap		/* 0x39 */
	.word	_a0_system_error_unbootable /* 0x3a */
	.word	rom_nop			/* 0x3b */
	.word	rom_nop			/* 0x3c */
	.word	rom_nop			/* 0x3d */
	.word	rom_nop			/* 0x3e */
	.word	printf			/* 0x3f */
	.word	_a0_system_error_unresolvable /* 0x40 */
	.word	LoadTest		/* 0x41 */
	.word	Load			/* 0x42 */
	.word	Exec			/* 0x43 */
	.word	FlushCache		/* 0x44 */
	.word	install_a0_stub		/* 0x45 */
	.word	GPU_dw			/* 0x46 */
	.word	gpu_send_dma		/* 0x47 */
	.word	SendGP1Command		/* 0x48 */
	.word	GPU_cw			/* 0x49 */
	.word	GPU_cwp			/* 0x4a */
	.word	send_gpu_linked_list	/* 0x4b */
	.word	gpu_abort_dma		/* 0x4c */
	.word	GetGPUStatus		/* 0x4d */
	.word	gpu_sync		/* 0x4e */
	.word	_a0_set_mem_stub	/* 0x4f */
	.word	_a0_50			/* 0x50 */
	.word	LoadExec		/* 0x51 */
	.word	_a0_52			/* 0x52 */
	.word	_a0_53			/* 0x53 */
	.word	CdInit			/* 0x54 */
	.word	_bu_init		/* 0x55 */
	.word	CdRemove		/* 0x56 */
	.word	rom_nop			/* 0x57 */
	.word	rom_nop			/* 0x58 */
	.word	rom_nop			/* 0x59 */
	.word	rom_nop			/* 0x5a */
	.word	dev_tty_init		/* 0x5b */
	.word	dev_tty_open		/* 0x5c */
	.word	dev_tty_in_out		/* 0x5d */
	.word	dev_tty_ioctl		/* 0x5e */
	.word	dev_cd_open		/* 0x5f */
	.word	dev_cd_read		/* 0x60 */
	.word	dev_cd_close		/* 0x61 */
	.word	dev_cd_firstfile	/* 0x62 */
	.word	dev_cd_nextfile		/* 0x63 */
	.word	dev_cd_chdir		/* 0x64 */
	.word	dev_card_open		/* 0x65 */
	.word	dev_card_read		/* 0x66 */
	.word	dev_card_write		/* 0x67 */
	.word	dev_card_close		/* 0x68 */
	.word	dev_card_firstfile	/* 0x69 */
	.word	dev_card_nextfile	/* 0x6a */
	.word	dev_card_erase		/* 0x6b */
	.word	dev_card_undelete	/* 0x6c */
	.word	dev_card_format		/* 0x6d */
	.word	dev_card_rename		/* 0x6e */
	.word	dev_card_clear_err	/* 0x6f */
	.word	_bu_init		/* 0x70 */
	.word	CdInit			/* 0x71 */
	.word	CdRemove		/* 0x72 */
	.word	rom_nop			/* 0x73 */
	.word	rom_nop			/* 0x74 */
	.word	rom_nop			/* 0x75 */
	.word	rom_nop			/* 0x76 */
	.word	rom_nop			/* 0x77 */
	.word	CdAsyncSeekL		/* 0x78 */
	.word	rom_nop			/* 0x79 */
	.word	rom_nop			/* 0x7a */
	.word	rom_nop			/* 0x7b */
	.word	CdAsyncGetStatus	/* 0x7c */
	.word	rom_nop			/* 0x7d */
	.word	CdAsyncReadSector	/* 0x7e */
	.word	rom_nop			/* 0x7f */
	.word	rom_nop			/* 0x80 */
	.word	CdAsyncSetMode		/* 0x81 */
	.word	rom_nop			/* 0x82 */
	.word	rom_nop			/* 0x83 */
	.word	rom_nop			/* 0x84 */
	.word	rom_nop			/* 0x85 */
	.word	rom_nop			/* 0x86 */
	.word	rom_nop			/* 0x87 */
	.word	rom_nop			/* 0x88 */
	.word	rom_nop			/* 0x89 */
	.word	rom_nop			/* 0x8a */
	.word	rom_nop			/* 0x8b */
	.word	rom_nop			/* 0x8c */
	.word	rom_nop			/* 0x8d */
	.word	rom_nop			/* 0x8e */
	.word	rom_nop			/* 0x8f */
	.word	CdromIoIrqFunc1		/* 0x90 */
	.word	CdromDmaIrqFunc1	/* 0x91 */
	.word	CdromIoIrqFunc2		/* 0x92 */
	.word	CdromDmaIrqFunc2	/* 0x93 */
	.word	CdromGetInt5errCode	/* 0x94 */
	.word	CdInitSubFunc		/* 0x95 */
	.word	AddCDROMDevice		/* 0x96 */
	.word	AddMemCardDevice	/* 0x97 */
	.word	AddDuartTtyDevice	/* 0x98 */
	.word	AddDummyTtyDevice	/* 0x99 */
	.word	_a0_9a			/* 0x9a */
	.word	_a0_9b			/* 0x9b */
	.word	SetConf			/* 0x9c */
	.word	GetConf			/* 0x9d */
	.word	SetCdromIrqAutoAbort	/* 0x9e */
	.word	SetMem			/* 0x9f */
	.word	_boot			/* 0xa0 */
	.word	_a0_a1			/* 0xa1 */
	.word	EnqueueCdIntr		/* 0xa2 */
	.word	DequeueCdIntr		/* 0xa3 */
	.word	CdGetLbn		/* 0xa4 */
	.word	CdReadSector		/* 0xa5 */
	.word	CdGetStatus		/* 0xa6 */
	.word	bu_callback_okay	/* 0xa7 */
	.word	bu_callback_err_write	/* 0xa8 */
	.word	bu_callback_err_busy	/* 0xa9 */
	.word	bu_callback_err_eject	/* 0xaa */
	.word	_card_info		/* 0xab */
	.word	_card_async_load_directory /* 0xac */
	.word	set_card_auto_format	/* 0xad */
	.word	bu_callback_err_prev_write /* 0xae */
	.word	card_write_test		/* 0xaf */
	.word	rom_nop			/* 0xb0 */
	.word	rom_nop			/* 0xb1 */
	.word	ioabort_raw		/* 0xb2 */
	.word	rom_nop			/* 0xb3 */
	.word	GetSystemInfo		/* 0xb4 */
	.word	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
g_a0TableEnd:
	.word	0, 0, 0
