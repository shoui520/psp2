/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC00000..0xBFC00460)
 * Reset entry, ROM header, hardware/cache/BSS initialization, and Kernel RAM copy.
 */

	.set noreorder
	.set noat
	.text

	.globl _start
_start:
	/* Early ROM bus delay and RAM size configuration */
	lui	$t0, 0x0013
	ori	$t0, $t0, 0x243f
	lui	$at, 0x1f80
	sw	$t0, 0x1010($at)
	nop
	addiu	$t0, $zero, 0x0b88
	lui	$at, 0x1f80
	sw	$t0, 0x1060($at)

	.space	0x50
	j	rom_init
	nop
	.word	0, 0

	/* Historical 1-byte-misaligned remnants preserved in Sony ROM vector gap */
	.word	0x003c0800, 0x00350834, 0x003c011f, 0x00ac2810
	.space	0x70

	/* System ROM identification header at 0xBFC00100 */
	.globl g_romDate
g_romDate:
	.word	0x19951204
	.globl g_consoleType
g_consoleType:
	.word	0x00000003
	.globl g_romCopyright
g_romCopyright:
	.ascii	"Sony Computer Entertainment Inc.\0\0\0\0"
	.globl g_romVersionShort
g_romVersionShort:
	.ascii	"CEX-3000/1001/1002 by K.S.\0"
	.space	0x09

rom_init:
	/* Configure bus interface unit memory control registers (0x1F801000) */
	lui	$t1, 0x1f80
	ori	$t1, $t1, 0x1000
	lui	$t0, 0x0003
	ori	$t0, $t0, 0x1125
	sw	$t0, 0x20($t1)		/* COM_DELAY */
	lui	$t0, 0x1f00
	sw	$t0, 0x00($t1)		/* EXP1_BASE */
	lui	$t0, 0x1f80
	ori	$t0, $t0, 0x2000
	sw	$t0, 0x04($t1)		/* EXP2_BASE */
	lui	$t0, 0x0013
	ori	$t0, $t0, 0x243f
	sw	$t0, 0x08($t1)		/* EXP1_DELAY */
	lui	$t0, 0x2009
	ori	$t0, $t0, 0x31e1
	sw	$t0, 0x14($t1)		/* SPU_DELAY */
	lui	$t0, 0x0002
	ori	$t0, $t0, 0x0843
	sw	$t0, 0x18($t1)		/* CDROM_DELAY */
	addiu	$t0, $zero, 0x3022
	sw	$t0, 0x0c($t1)		/* EXP3_DELAY */
	lui	$t0, 0x0007
	ori	$t0, $t0, 0x0777
	sw	$t0, 0x1c($t1)		/* EXP2_DELAY */

	/* Zero all 31 general-purpose registers */
	or	$at, $zero, $zero
	or	$v0, $zero, $zero
	or	$v1, $zero, $zero
	or	$a0, $zero, $zero
	or	$a1, $zero, $zero
	or	$a2, $zero, $zero
	or	$a3, $zero, $zero
	or	$t0, $zero, $zero
	or	$t1, $zero, $zero
	or	$t2, $zero, $zero
	or	$t3, $zero, $zero
	or	$t4, $zero, $zero
	or	$t5, $zero, $zero
	or	$t6, $zero, $zero
	or	$t7, $zero, $zero
	or	$s0, $zero, $zero
	or	$s1, $zero, $zero
	or	$s2, $zero, $zero
	or	$s3, $zero, $zero
	or	$s4, $zero, $zero
	or	$s5, $zero, $zero
	or	$s6, $zero, $zero
	or	$s7, $zero, $zero
	or	$t8, $zero, $zero
	or	$t9, $zero, $zero
	or	$k0, $zero, $zero
	or	$k1, $zero, $zero
	or	$gp, $zero, $zero
	or	$sp, $zero, $zero
	or	$fp, $zero, $zero
	or	$ra, $zero, $zero

	/* Flush I-cache tags via cache isolation */
	addiu	$t1, $zero, 0x0804
	lui	$at, 0xfffe
	sw	$t1, 0x0130($at)
	lui	$t4, 0x0001
	mtc0	$t4, $12
	nop
	nop
	addiu	$t2, $zero, 0
	addiu	$t3, $zero, 0x0f80
1:
	sw	$zero, 0x00($t2)
	sw	$zero, 0x10($t2)
	sw	$zero, 0x20($t2)
	sw	$zero, 0x30($t2)
	sw	$zero, 0x40($t2)
	sw	$zero, 0x50($t2)
	sw	$zero, 0x60($t2)
	sw	$zero, 0x70($t2)
	bne	$t2, $t3, 1b
	addi	$t2, $t2, 0x80

	mtc0	$zero, $12
	nop

	/* Zero I-cache data lines */
	addiu	$t1, $zero, 0x0800
	lui	$at, 0xfffe
	sw	$t1, 0x0130($at)
	mtc0	$t4, $12
	nop
	nop
	addiu	$t2, $zero, 0
	addiu	$t3, $zero, 0x0f80
2:
	sw	$zero, 0x00($t2)
	sw	$zero, 0x04($t2)
	sw	$zero, 0x08($t2)
	sw	$zero, 0x0c($t2)
	sw	$zero, 0x10($t2)
	sw	$zero, 0x14($t2)
	sw	$zero, 0x18($t2)
	sw	$zero, 0x1c($t2)
	sw	$zero, 0x20($t2)
	sw	$zero, 0x24($t2)
	sw	$zero, 0x28($t2)
	sw	$zero, 0x2c($t2)
	sw	$zero, 0x30($t2)
	sw	$zero, 0x34($t2)
	sw	$zero, 0x38($t2)
	sw	$zero, 0x3c($t2)
	sw	$zero, 0x40($t2)
	sw	$zero, 0x44($t2)
	sw	$zero, 0x48($t2)
	sw	$zero, 0x4c($t2)
	sw	$zero, 0x50($t2)
	sw	$zero, 0x54($t2)
	sw	$zero, 0x58($t2)
	sw	$zero, 0x5c($t2)
	sw	$zero, 0x60($t2)
	sw	$zero, 0x64($t2)
	sw	$zero, 0x68($t2)
	sw	$zero, 0x6c($t2)
	sw	$zero, 0x70($t2)
	sw	$zero, 0x74($t2)
	sw	$zero, 0x78($t2)
	sw	$zero, 0x7c($t2)
	bne	$t2, $t3, 2b
	addi	$t2, $t2, 0x80

	mtc0	$zero, $12
	nop

	/* Dummy uncached reads before enabling cache */
	lui	$t0, 0xa000
	lw	$t1, 0($t0)
	lw	$t1, 0($t0)
	lw	$t1, 0($t0)
	lw	$t1, 0($t0)
	lw	$t1, 0($t0)
	lw	$t1, 0($t0)
	lw	$t1, 0($t0)
	lw	$t1, 0($t0)
	nop

	/* Enable I-cache + scratchpad */
	lui	$t1, 0x0001
	ori	$t1, $t1, 0xe988
	lui	$at, 0xfffe
	sw	$t1, 0x0130($at)

	/* Clear COP0 breakpoint, status, and cause registers */
	mtc0	$zero, $7
	nop
	mtc0	$zero, $3
	nop
	mtc0	$zero, $5
	nop
	mtc0	$zero, $6
	nop
	mtc0	$zero, $9
	nop
	mtc0	$zero, $11
	nop
	mtc0	$zero, $12
	nop
	mtc0	$zero, $13
	nop

	/* Zero Kernel ROM BSS (0xA0009000..0xA000C160) */
	lui	$v0, %hi(_fbss)
	addiu	$v0, $v0, %lo(_fbss)
	lui	$v1, %hi(_end)
	addiu	$v1, $v1, %lo(_end)
3:
	sw	$zero, 0($v0)
	addi	$v0, $v0, 4
	sltu	$at, $v0, $v1
	bne	$at, $zero, 3b
	nop

	/* Initialize stack, gp, RAM config, memory-size/flags globals, and mute SPU */
	lui	$sp, 0x801f
	ori	$sp, $sp, 0xff00
	lui	$gp, %hi(_gp)
	addiu	$gp, $gp, %lo(_gp)
	addu	$fp, $sp, $zero
	addiu	$t0, $zero, 0x0b88
	lui	$at, 0x1f80
	sw	$t0, 0x1060($at)
	addiu	$t0, $zero, 2
	sw	$t0, 0x0060($zero)
	addiu	$v0, $zero, 0
	sw	$v0, 0x0064($zero)
	addiu	$t0, $zero, 0xff
	lui	$t1, 0x1f80
	sw	$t0, 0x0068($zero)
	ori	$t1, $t1, 0x1c00
	sh	$zero, 0x180($t1)
	sh	$zero, 0x182($t1)
	sh	$zero, 0x184($t1)
	j	rom_main
	sh	$zero, 0x186($t1)

	/* Copy Kernel RAM image (0xBFC10000, 0x8BF0 bytes) to 0xA0000500 and jump */
	.globl copy_and_start_kernel_ram
copy_and_start_kernel_ram:
	lui	$a0, 0xbfc1
	lui	$a1, 0xa000
	addiu	$a0, $a0, 0
	ori	$a2, $zero, 0x8bf0
	addiu	$a1, $a1, 0x0500
4:
	lw	$a3, 0($a0)
	addi	$a2, $a2, -4
	addi	$a0, $a0, 4
	addi	$a1, $a1, 4
	bne	$a2, $zero, 4b
	sw	$a3, -4($a1)
	lui	$a0, 0xa000
	addiu	$a0, $a0, 0x0500
	jr	$a0
	nop
	nop

	.data
	.word	0xa000b040
	.word	0, 0, 0
