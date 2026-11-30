/*
 * Linker script for PlayStation 1 System ROM PAL Shell (0x80030000..0x80050AD0).
 * Split at +0x16120 into psx_shell_pal.bin (PAL overlay) + pal_tail.bin (shared ROM).
 */
OUTPUT_FORMAT("elf32-littlemips")
OUTPUT_ARCH(mips)
ENTRY(start)

SECTIONS
{
	. = 0x80030000;

	.text : SUBALIGN(16) {
		*pal_main.o(.text)
		*pal_3d.o(.text)
		*pal_cd.o(.text)
		*pal_snd.o(.text)
		*pal_license.o(.text)
		*krom2tim.o(.text)
		*pal_cd_low.o(.text)
		*pal_snd_vm.o(.text)
		*snd_mvol.o(.text)
		*snd_vol.o(.text)
		*snd_attr.o(.text)
		*pal_snd_mute.o(.text)
		*pal_spu_init.o(.text)
		*pal_spu_core.o(.text)
		*pal_spu_r.o(.text)
		*pal_spu_reverb.o(.text)
		*pal_spu_w.o(.text)
		*pal_spu_stm.o(.text)
		*pal_spu_stsa.o(.text)
		*pal_spu_itc.o(.text)
		*pal_spu_malloc.o(.text)
		*libgte_a.o(.text)
		*gte_fog.o(.text)
		*libgte_b.o(.text)
		*gpu_sys.o(.text)
		*gpu_ext.o(.text)
		*gpu_tim.o(.text)
		*gpu_prim.o(.text)
		*gpu_ascii.o(.text)
		*gpu_sjis.o(.text)
		*etc_intr.o(.text)
		*etc_vmode.o(.text)
		*etc_vsync.o(.text)
		*etc_intr_vb.o(.text)
		*etc_intr_dma.o(.text)
		*pal_libapi.o(.text)
		. = ALIGN(16);
	}

	.rodata : SUBALIGN(16) {
		*pal_main.o(.rodata*)
		*pal_3d.o(.rodata*)
		*pal_cd.o(.rodata*)
		*pal_snd.o(.rodata*)
		*pal_license.o(.rodata*)
		*krom2tim.o(.rodata*)
		*pal_cd_low.o(.rodata*)
		*gpu_sys.o(.rodata*)
		*gpu_ext.o(.rodata*)
		*gpu_tim.o(.rodata*)
		*gpu_prim.o(.rodata*)
		*gpu_ascii.o(.rodata*)
		*gpu_sjis.o(.rodata*)
		*etc_intr.o(.rodata*)
		*etc_vmode.o(.rodata*)
		*etc_vsync.o(.rodata*)
		*etc_intr_vb.o(.rodata*)
		*etc_intr_dma.o(.rodata*)
		. = ALIGN(16);
	}

	.data : {
		*pal_main.o(.data)
		. = ALIGN(16);
		*pal_assets.o(.data.asset_tmd)
		*pal_3d.o(.data)
		. = ALIGN(16);
		*pal_assets.o(.data.asset_vab)
		*pal_snd.o(.data)
		. = ALIGN(16);
		*pal_assets.o(.data.asset_tim)
		*pal_license.o(.data)
		. = ALIGN(16);
		*krom2tim.o(.data)
		. = ALIGN(16);
		*pal_cd_low.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_snd_vm.o(.data .rdata .sdata)
		. = ALIGN(16);
		*snd_mvol.o(.data .rdata .sdata)
		. = ALIGN(16);
		*snd_vol.o(.data .rdata .sdata)
		. = ALIGN(16);
		*snd_attr.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_snd_mute.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_spu_init.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_spu_core.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_spu_r.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_spu_reverb.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_spu_w.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_spu_stm.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_spu_stsa.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_spu_itc.o(.data .rdata .sdata)
		. = ALIGN(16);
		*pal_spu_malloc.o(.data .rdata .sdata)
		. = ALIGN(16);
		*libgte_a.o(.data)
		. = ALIGN(16);
		*pal_assets.o(.data.gte_marker)
		*gpu_sys.o(.data)
		. = ALIGN(16);
		*gpu_ascii.o(.data)
		. = ALIGN(16);
		*gpu_sjis.o(.data)
		. = ALIGN(16);
		*pal_assets.o(.data.libetc_copy)
		*etc_intr.o(.data)
		. = ALIGN(16);
		*etc_vmode.o(.data)
		. = ALIGN(16);
		*pal_assets.o(.data.etc_marker)
		*etc_vsync.o(.data)
		. = ALIGN(16);
		*etc_intr_vb.o(.data)
		. = ALIGN(16);
		*etc_intr_dma.o(.data)
		. = ALIGN(16);
	}

	.bss 0x80050ad0 (NOLOAD) : {
		/* Small globals / .sbss region (0x80050AD0..0x80050B58) */
		*pal_assets.o(.bss.pal_sbss)

		/* Module .bss sections (0x80050B60..0x80056E30) */
		. = 0x0090; /* 0x80050b60 */
		*pal_3d.o(.bss*)
		. = ALIGN(16);
		*pal_cd.o(.bss*)
		. = ALIGN(16);
		*pal_snd.o(.bss*)
		. = ALIGN(16);
		*pal_cd_low.o(.bss*)
		. = ALIGN(16);
		*pal_snd_vm.o(.bss*)
		. = ALIGN(16);
		*pal_spu_core.o(.bss*)
		. = ALIGN(16);
		*pal_spu_malloc.o(.bss*)
		. = ALIGN(16);
		*libgte_b.o(.bss*)
		. = ALIGN(16);
		*pal_assets.o(.bss.gpu_clearpkt)
		. = 0x6350; /* 0x80056e20 */
		*gpu_tim.o(.bss*)

		/* Large COMMON / .bss buffers (0x80056E30..0x8005FD10) */
		. = 0x6360; /* 0x80056e30 */
		*pal_assets.o(.bss.pal_3d_common)
		. = 0xd910; /* 0x8005e3e0 */
		*pal_assets.o(.bss.pal_cd_common)
		. = 0xd980; /* 0x8005e450 */
		*pal_license.o(.bss*)
		. = 0xda20; /* 0x8005e4f0 */
		*pal_spu_reverb.o(COMMON)
		. = 0xda40; /* 0x8005e510 */
		*gpu_sys.o(.bss*)
		*(.bss*)
		*(.sbss*)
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
