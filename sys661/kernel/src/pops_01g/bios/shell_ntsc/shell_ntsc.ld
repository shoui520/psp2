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
		*shell_assets.o(.text.spu_marker)
		*libgte_a.o(.text)
		*gte_fog.o(.text)
		*libgte_b.o(.text)
		*gpu_sys.o(.text)
		*gpu_ext.o(.text)
		*gpu_tim.o(.text)
		*gpu_prim.o(.text)
		*gpu_font.o(.text)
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
		*gpu_font.o(.rodata*)
		*etc_intr.o(.rodata*)
		*etc_vsync.o(.rodata*)
		*etc_vmode.o(.rodata*)
		*etc_intr_vb.o(.rodata*)
		*etc_intr_dma.o(.rodata*)
		. = ALIGN(16);
	}

	.data : {
		*logo_main.o(.data.curdb)
		*shell_assets.o(.data.asset_tim)
		*logo_main.o(.data)
		*shell_assets.o(.data.asset_tmd)
		*logo_3d.o(.data)
		*shell_assets.o(.data.asset_vab)
		*logo_snd.o(.data)
		*krom2tim.o(.data)
		*cd_low.o(.data)
		*snd_vol.o(.data)
		*snd_vm.o(.data)
		*snd_mvol.o(.data)
		*snd_attr.o(.data)
		*spu_core.o(.data)
		*spu_init.o(.data)
		*spu_malloc.o(.data)
		*spu_reverb.o(.data)
		*libgte_a.o(.data)
		*shell_assets.o(.data.gte_marker)
		*gpu_sys.o(.data)
		*gpu_font.o(.data)
		*shell_assets.o(.data.libetc_copy)
		*etc_intr.o(.data)
		*etc_vsync.o(.data)
		*etc_vmode.o(.data)
		*etc_intr_vb.o(.data)
		*etc_intr_dma.o(.data)
		. = ALIGN(16);
	}

	.bss (NOLOAD) : {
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
