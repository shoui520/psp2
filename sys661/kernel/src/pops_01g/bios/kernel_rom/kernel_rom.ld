/* Linker script for PlayStation 1 System ROM Kernel ROM (0xBFC00000..0xBFC0E630) */
OUTPUT_FORMAT("elf32-littlemips")
OUTPUT_ARCH(mips)
ENTRY(_start)

/* Fixed Kernel RAM descriptor addresses (shared with Kernel RAM image) */
g_excbDesc = 0xa0000100;
g_pcbDesc  = 0xa0000108;
g_tcbDesc  = 0xa0000110;
g_evcbDesc = 0xa0000120;

/* Exact ECOFF COMMON layout (0xA000B060..0xA000C160; 8-byte aligned >= 8B) */
g_heapHead         = 0xa000b060;
g_heapRover        = 0xa000b064;
g_wbflushWord      = 0xa000b068;
g_cnfBuf           = 0xa000b070;
g_bootHeader       = 0xa000b870;
g_bootFile         = 0xa000b8b0;
g_cdPlayReport     = 0xa000b930;
g_cdIrqAutoAbort   = 0xa000b938;
g_sysConf          = 0xa000b940;
g_bootJmpBuf       = 0xa000b980;
g_ttyFlag          = 0xa000b9b0;
g_cdErrno          = 0xa000b9b4;
g_cdEvDma          = 0xa000b9b8;
g_cdEvCmd          = 0xa000b9bc;
g_cdEvData         = 0xa000b9c0;
g_cdEvEnd          = 0xa000b9c4;
g_cdEvErr          = 0xa000b9c8;
g_card_ev_flag     = 0xa000b9d0;
g_card_bad_sectors = 0xa000b9e8;
g_card_dir         = 0xa000ba88;
g_card_secbuf      = 0xa000be48;
g_tty_buf          = 0xa000bf48;

SECTIONS
{
	. = 0xbfc00000;

	.text : {
		*(.text)
	}

	.rodata : ALIGN(16) {
		*(.rodata)
		*(.rodata.*)
		*(.rdata)
	}

	.data : ALIGN(16) {
		*(.data)
		*(.sdata)
	}

	. = 0xa0009000;
	_fbss = .;
	_gp = 0xa0010ff0;

	.bss (NOLOAD) : {
		*(.bss)
		*(.sbss)
		*(COMMON)
		. = 0xa000c160 - 0xa0009000;
	}
	_end = 0xa000c160;

	/DISCARD/ : {
		*(.reginfo)
		*(.pdr)
		*(.mdebug*)
		*(.comment)
		*(.MIPS.abiflags)
		*(.gnu.attributes)
	}
}
