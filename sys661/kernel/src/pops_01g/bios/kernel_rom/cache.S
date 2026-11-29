/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC01920..0xBFC01A60)
 * Instruction cache flush routine: FlushCache (A0:0x44).
 */

	.set noreorder
	.set noat
	.text

	.globl FlushCache
FlushCache:
	mfc0	$t0, $12
	nop
	lui	$k0, %hi(flush_uncached)
	addiu	$k0, $k0, %lo(flush_uncached)
	lui	$at, 0xa000
	or	$k0, $k0, $at
	jr	$k0
flush_uncached:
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
	lui	$t1, 0x0001
	ori	$t1, $t1, 0xe988
	lui	$at, 0xfffe
	sw	$t1, 0x0130($at)
	mtc0	$t0, $12
	nop
	jr	$ra
	nop
