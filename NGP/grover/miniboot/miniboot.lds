/*
 * miniboot.lds - the miniboot: 4 KiB of SRAM, its code and data in link order, the
 * parameter block in its last 32 bytes
 */
OUTPUT_FORMAT("elf32-littlearm")
OUTPUT_ARCH(arm)
ENTRY(_start)

SECTIONS
{
	. = 0xa0000000;
	.text : {
		start.o(.text)
		miniboot.o(.text)
		uart.o(.text)
		board.o(.text .rodata .data)
		memc_param.o(.text .rodata .data)
	}
	. = 0xa0000fe0;
	.param : {
		miniboot_param = .;
		QUAD(0) QUAD(0) QUAD(0) QUAD(0)
	}
	miniboot_end = .;
	miniboot_size = miniboot_end - _start;
	/DISCARD/ : { *(.comment) *(.ARM.attributes) }
}
