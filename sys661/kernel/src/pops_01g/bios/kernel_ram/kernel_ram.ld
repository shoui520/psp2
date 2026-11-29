/* Linker script for PlayStation 1 System ROM Kernel RAM (0x00000500..0x00007460) */
OUTPUT_FORMAT("elf32-littlemips")
OUTPUT_ARCH(mips)
ENTRY(_start)

/* Fixed Kernel RAM descriptor addresses (0xA0000100..0xA0000160) */
g_excbDesc = 0xa0000100;
g_pcbDesc  = 0xa0000108;
g_tcbDesc  = 0xa0000110;
g_evcbDesc = 0xa0000120;
g_fcbDesc  = 0xa0000140;
g_dcbDesc  = 0xa0000150;

/* Exact ECOFF COMMON layout (0x000075D0..0x00008920) */
g_excpExitBuf   = 0x000075d0;
g_kstack        = 0x000075d8;
g_kheapHead     = 0x000085f8;
g_kheapRover    = 0x000085fc;
g_rcntAutoClear = 0x00008600;
g_irqAutoAck    = 0x00008610;
g_wbflushDummy  = 0x0000863c;
g_errno         = 0x00008640;
g_cardFindMode  = 0x00008644;
g_fcbs          = 0x00008648;
g_ttyFlag       = 0x00008908;
g_ttyNoFlowCtrl = 0x0000890c;
g_ttyColumn     = 0x00008910;
g_padAutoClear  = 0x00008914;

SECTIONS
{
	. = 0x00000500;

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

	. = ALIGN(16);
	_fbss = .;
	_gp = _fbss + 0x7ff0;

	.bss (NOLOAD) : {
		*kheap.o(.bss .sbss)
		. = 0x00007480 - _fbss;
		*io_fs.o(.bss .sbss)
		. = 0x000074a0 - _fbss;
		*pad_card.o(.bss .sbss)
		*card_fast_irq.o(.bss .sbss)
		*(.bss)
		*(.sbss)
		*(COMMON)
		. = 0x00008920 - _fbss;
	}
	_end = 0x00008920;

	/DISCARD/ : {
		*(.reginfo)
		*(.pdr)
		*(.mdebug*)
		*(.comment)
		*(.MIPS.abiflags)
		*(.gnu.attributes)
	}
}
