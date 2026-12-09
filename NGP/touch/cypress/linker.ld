/*
 * linker.ld - Cypress TrueTouch Gen5 (PSoC 4 / CY8CTMA4xx, ARM Cortex-M0)
 *
 * Flash map (64 KB, 512 rows x 128 bytes):
 *   0x0000..0x18FF (rows   0.. 49): Protected Cypress bootloader (external)
 *   0x1900..0xF0FF (rows  50..481): Application vectors, .text, .rodata, .data init
 *   0xF100..0xF5FF (rows 482..491): TrueTouch configuration block (1,280 bytes)
 *   0xF600..0xFF7F (rows 492..510): Reserved / custom ID row (0xFF00..0xFF7F)
 *   0xFF80..0xFFFF (row  511)     : App info + bootloader metadata (128 bytes)
 *
 * SRAM map (12 KB):
 *   0x20000000..0x2000007F: Relocated 32-entry Cortex-M0 vector table
 *   0x20000080..0x200000CF: Bootloader handoff magic & PIP runtime parameters
 *   0x200000D0..0x20002FFF: .data, .bss, and descending stack (top 0x20003000)
 */

ENTRY(Reset_Handler)

MEMORY
{
	FLASH_VECT (rx)  : ORIGIN = 0x00001900, LENGTH = 0x00000010
	FLASH_APP  (rx)  : ORIGIN = 0x00001910, LENGTH = 0x0000D7F0
	FLASH_CFG  (r)   : ORIGIN = 0x0000F100, LENGTH = 0x00000500
	FLASH_USER (r)   : ORIGIN = 0x0000FF00, LENGTH = 0x00000080
	FLASH_META (r)   : ORIGIN = 0x0000FF80, LENGTH = 0x00000080
	SRAM_VECT  (rwx) : ORIGIN = 0x20000000, LENGTH = 0x00000080
	SRAM_BOOT  (rw)  : ORIGIN = 0x20000080, LENGTH = 0x0000004C
	SRAM       (rwx) : ORIGIN = 0x200000CC, LENGTH = 0x00002F34
}

_estack = ORIGIN(SRAM) + LENGTH(SRAM);

SECTIONS
{
	.vectors : ALIGN(4)
	{
		KEEP(*(.vectors))
	} > FLASH_VECT

	.text : ALIGN(4)
	{
		*(.text.startup*)
		*(.text*)
		*(.rodata*)
		. = ALIGN(4);
	} > FLASH_APP

	_sidata = LOADADDR(.data);

	.sram_vectors (NOLOAD) : ALIGN(4)
	{
		*(.sram_vectors)
	} > SRAM_VECT

	.boot_shared (NOLOAD) : ALIGN(4)
	{
		*(.boot_shared)
	} > SRAM_BOOT

	.data : ALIGN(4)
	{
		_sdata = .;
		*(.data*)
		. = ALIGN(4);
		_edata = .;
	} > SRAM AT > FLASH_APP

	.bss (NOLOAD) : ALIGN(4)
	{
		_sbss = .;
		*(.bss*)
		*(COMMON)
		. = ALIGN(4);
		_ebss = .;
	} > SRAM

	.tt_config : ALIGN(4)
	{
		KEEP(*(.tt_config))
	} > FLASH_CFG

	.tt_user_row : ALIGN(4)
	{
		KEEP(*(.tt_user_row))
	} > FLASH_USER

	.tt_metadata : ALIGN(4)
	{
		KEEP(*(.tt_metadata))
	} > FLASH_META

	/DISCARD/ :
	{
		*(.ARM.exidx*)
		*(.ARM.extab*)
		*(.comment*)
		*(.note*)
	}
}
