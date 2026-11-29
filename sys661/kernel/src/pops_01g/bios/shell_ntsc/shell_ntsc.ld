/*
 * Linker script for PlayStation 1 System ROM NTSC Shell (0x80030000..0x80050F40).
 */
OUTPUT_FORMAT("elf32-littlemips")
OUTPUT_ARCH(mips)
ENTRY(main)

SECTIONS
{
	. = 0x80030000;

	.text : SUBALIGN(16) {
		*logo_main.o(.text)
		*logo_3d.o(.text)
		*logo_cd.o(.text)
		*logo_snd.o(.text)
		*krom2tim.o(.text)
		*cd_low.o(.text)
		*snd_vol.o(.text)
		*snd_vm.o(.text)
		*snd_mvol.o(.text)
		*snd_attr.o(.text)
		*spu_core.o(.text)
		*spu_init.o(.text)
		*spu_malloc.o(.text)
		*spu_trans.o(.text)
		*spu_reverb.o(.text)
		*libgte_a.o(.text)
		*gte_fog.o(.text)
		*libgte_b.o(.text)
		*gpu_sys.o(.text)
		*gpu_ext.o(.text)
		*gpu_tim.o(.text)
		*gpu_prim.o(.text)
		*gpu_sjis.o(.text)
		*gpu_ascii.o(.text)
		*etc_intr.o(.text)
		*etc_vsync.o(.text)
		*etc_vmode.o(.text)
		*etc_intr_vb.o(.text)
		*etc_intr_dma.o(.text)
		*libapi.o(.text)
		. = ALIGN(16);
	}

	.rodata : SUBALIGN(16) {
		*logo_main.o(.rodata*)
		*logo_3d.o(.rodata*)
		*logo_cd.o(.rodata*)
		*logo_snd.o(.rodata*)
		*krom2tim.o(.rodata*)
		*cd_low.o(.rodata*)
		*snd_vol.o(.rodata*)
		*snd_vm.o(.rodata*)
		*snd_mvol.o(.rodata*)
		*snd_attr.o(.rodata*)
		*spu_core.o(.rodata*)
		*spu_init.o(.rodata*)
		*spu_malloc.o(.rodata*)
		*spu_trans.o(.rodata*)
		*spu_reverb.o(.rodata*)
		*gpu_sys.o(.rodata*)
		*gpu_ext.o(.rodata*)
		*gpu_tim.o(.rodata*)
		*gpu_prim.o(.rodata*)
		*gpu_sjis.o(.rodata*)
		*gpu_ascii.o(.rodata*)
		*etc_intr.o(.rodata*)
		*etc_vsync.o(.rodata*)
		*etc_vmode.o(.rodata*)
		*etc_intr_vb.o(.rodata*)
		*etc_intr_dma.o(.rodata*)
		. = ALIGN(16);
	}

	.data : {
		*logo_main.o(.data.curdb)
		. = ALIGN(16);
		*shell_assets.o(.data.asset_tim)
		*logo_main.o(.data)
		. = ALIGN(16);
		*shell_assets.o(.data.asset_tmd)
		*logo_3d.o(.data)
		. = ALIGN(16);
		*shell_assets.o(.data.asset_vab)
		*logo_snd.o(.data)
		. = ALIGN(16);
		*krom2tim.o(.data)
		. = ALIGN(16);
		*cd_low.o(.data)
		. = ALIGN(16);
		*snd_vol.o(.data)
		. = ALIGN(16);
		*snd_vm.o(.data)
		. = ALIGN(16);
		*snd_mvol.o(.data)
		. = ALIGN(16);
		*snd_attr.o(.data)
		. = ALIGN(16);
		*spu_core.o(.data)
		. = ALIGN(16);
		*spu_init.o(.data)
		. = ALIGN(16);
		*spu_malloc.o(.data)
		. = ALIGN(16);
		*spu_reverb.o(.data)
		. = ALIGN(16);
		*libgte_a.o(.data)
		. = ALIGN(16);
		*shell_assets.o(.data.gte_marker)
		*gpu_sys.o(.data)
		. = ALIGN(16);
		*gpu_sjis.o(.data)
		. = ALIGN(16);
		*gpu_ascii.o(.data)
		. = ALIGN(16);
		*shell_assets.o(.data.libetc_copy)
		*etc_intr.o(.data)
		. = ALIGN(16);
		*shell_assets.o(.data.etc_marker)
		*etc_vsync.o(.data)
		. = ALIGN(16);
		*etc_vmode.o(.data)
		. = ALIGN(16);
		*etc_intr_vb.o(.data)
		. = ALIGN(16);
		*etc_intr_dma.o(.data)
		. = ALIGN(16);
	}

	.bss (NOLOAD) : {
		/* Small globals (0x80050F40..0x80050FB0) */
		. = 0x0000;
		*logo_main.o(.bss)
		. = 0x0010;
		*logo_snd.o(.bss.snd_common)
		*logo_snd.o(COMMON)
		. = 0x0020;
		*snd_vm.o(.bss.snd_common)
		*snd_vm.o(COMMON)
		. = 0x0050;
		*spu_init.o(.bss)
		*spu_init.o(COMMON)

		/* Static .bss in TU order (0x80050FB0..0x80057280) */
		. = 0x0070;
		*logo_3d.o(.bss)
		. = 0x5e30;
		*logo_cd.o(.bss)
		. = 0x5e50;
		*logo_snd.o(.bss)
		. = 0x5e60;
		*cd_low.o(.bss)
		. = 0x5ee0;
		*snd_vm.o(.bss)
		. = 0x62a0;
		*spu_core.o(COMMON)
		*spu_core.o(.bss)
		. = 0x62c0;
		*spu_malloc.o(COMMON)
		*spu_malloc.o(.bss)
		. = 0x62d0;
		*libgte_b.o(.bss)
		. = 0x62e0;
		*gpu_sys.o(.bss.clearpkt)
		*gpu_sys.o(COMMON)
		. = 0x6330;
		*gpu_tim.o(.bss)

		/* Large COMMON arrays in TU order (0x80057280..0x80060140) */
		. = 0x6340;
		*logo_main.o(COMMON)
		. = 0x84d0;
		*logo_3d.o(COMMON)
		. = 0xd970;
		*logo_cd.o(COMMON)
		. = 0xd9e0;
		*spu_reverb.o(COMMON)
		. = 0xda00;
		*gpu_sys.o(.bss)
		*(.bss*)
		*(COMMON)
	}

	/DISCARD/ : {
		*(.MIPS.abiflags)
		*(.pdr)
		*(.gnu.attributes)
		*(.reginfo)
		*(.mdebug*)
		*(.comment)
		*(.note*)
	}
}
