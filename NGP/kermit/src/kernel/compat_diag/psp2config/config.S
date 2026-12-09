/*
 * SceKernelPsp2Config for SceCompatDiagTest (FW 1.000.000 reset image).
 * Exports start (0xA6483A7C) and end (0xC1BA20DA) of the boot config text.
 */

	.section .rodata.psp2config, "a"

	.global	SceKernelPsp2Config_A6483A7C
	.type	SceKernelPsp2Config_A6483A7C, %object
SceKernelPsp2Config_A6483A7C:
	.incbin	"psp2config.txt"
	.size	SceKernelPsp2Config_A6483A7C, . - SceKernelPsp2Config_A6483A7C

	.global	SceKernelPsp2Config_C1BA20DA
	.type	SceKernelPsp2Config_C1BA20DA, %object
SceKernelPsp2Config_C1BA20DA:
	.size	SceKernelPsp2Config_C1BA20DA, 0
