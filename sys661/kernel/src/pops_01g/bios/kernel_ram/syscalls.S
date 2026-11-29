/*
 * PlayStation 1 System ROM (Kernel RAM 0x00006A50..0x00006C60)
 * BIOS syscall stubs called by Kernel RAM code.
 */

	.set noreorder
	.set noat
	.text

.macro BIOS_STUB name, table, id
	.globl \name
\name:
	addiu	$t2, $zero, \table
	jr	$t2
	addiu	$t1, $zero, \id
	nop
.endm

	BIOS_STUB stub_b0_52,				0x00b0, 0x52
	BIOS_STUB stub_b0_5a,				0x00b0, 0x5a
	BIOS_STUB FlushCache,				0x00a0, 0x44
	BIOS_STUB SystemErrorUnresolvedException,	0x00a0, 0x40
	BIOS_STUB toupper,				0x00a0, 0x25
	BIOS_STUB AddCDROMDevice,			0x00a0, 0x96
	BIOS_STUB AddMemCardDevice,			0x00a0, 0x97
	BIOS_STUB AddDummyTtyDevice,			0x00a0, 0x99
	BIOS_STUB AddDuartTtyDevice,			0x00a0, 0x98
	BIOS_STUB printf,				0x00a0, 0x3f
	BIOS_STUB ioabort_raw,				0x00a0, 0xb2
	BIOS_STUB _getc,				0x00a0, 0x3a
	BIOS_STUB strcmp,				0x00a0, 0x17
	BIOS_STUB memcpy,				0x00a0, 0x2a
	BIOS_STUB bufs_cb_0,				0x00a0, 0xa7
	BIOS_STUB bufs_cb_1,				0x00a0, 0xa8
	BIOS_STUB bufs_cb_2,				0x00a0, 0xa9
	BIOS_STUB bufs_cb_3,				0x00a0, 0xaa
	BIOS_STUB bufs_cb_4,				0x00a0, 0xae

	.globl EnterCriticalSection
EnterCriticalSection:
	addiu	$a0, $zero, 1
	syscall
	jr	$ra
	nop

	.globl ExitCriticalSection
ExitCriticalSection:
	addiu	$a0, $zero, 2
	syscall
	jr	$ra
	nop

	BIOS_STUB stub_c0_0b,				0x00c0, 0x0b
	BIOS_STUB stub_b0_1a,				0x00b0, 0x1a
	BIOS_STUB stub_b0_1b,				0x00b0, 0x1b
	BIOS_STUB stub_b0_1c,				0x00b0, 0x1c
	BIOS_STUB stub_b0_1d,				0x00b0, 0x1d
	BIOS_STUB stub_b0_1e,				0x00b0, 0x1e
	BIOS_STUB stub_b0_1f,				0x00b0, 0x1f
	BIOS_STUB stub_b0_21,				0x00b0, 0x21
	BIOS_STUB stub_b0_22,				0x00b0, 0x22
	BIOS_STUB stub_b0_23,				0x00b0, 0x23
	BIOS_STUB stub_b0_2a,				0x00b0, 0x2a
	BIOS_STUB stub_b0_2b,				0x00b0, 0x2b
