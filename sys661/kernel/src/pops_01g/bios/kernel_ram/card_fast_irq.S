/*
 * PlayStation 1 System ROM (Kernel RAM 0x00006380..0x000065E0)
 * Fast SIO0 memory card byte-transfer interrupt hook patched into
 * ExceptionHandler + 0x70 (0x00000CF0).
 */

	.set noreorder
	.set noat
	.text

	/* 0x6380: Enable fast SIO0 memory card IRQ hook */
	.globl card_fast_irq_enable
card_fast_irq_enable:
	addiu	$t6, $zero, 1
	lui	$at, %hi(g_cardFastIrqActive)
	jr	$ra
	sw	$t6, %lo(g_cardFastIrqActive)($at)

	/* 0x6390: Configure buffer, state pointer, and checksum pointer */
	.globl card_fast_irq_setup
card_fast_irq_setup:
	lui	$at, %hi(g_cardFastIrqCount)
	sw	$zero, %lo(g_cardFastIrqCount)($at)
	lui	$at, %hi(g_cardFastIrqActive)
	sw	$zero, %lo(g_cardFastIrqActive)($at)
	lui	$at, %hi(g_cardFastIrqBuf)
	sw	$a0, %lo(g_cardFastIrqBuf)($at)
	lui	$at, %hi(g_cardFastIrqMode)
	sw	$a1, %lo(g_cardFastIrqMode)($at)
	lui	$at, %hi(g_cardFastIrqXor)
	jr	$ra
	sw	$a2, %lo(g_cardFastIrqXor)($at)

	/* 0x63BC: Install 16-byte hook stub at ExceptionHandler + 0x70 (0x0CF0) */
	.globl card_fast_irq_install
card_fast_irq_install:
	lui	$at, %hi(g_cardFastIrqActive)
	lui	$v0, %hi(ExceptionHandler + 0x70)
	lui	$k0, %hi(card_fast_irq_hook_stub)
	lui	$k1, %hi(card_fast_irq_hook_stub_end)
	sw	$zero, %lo(g_cardFastIrqActive)($at)
	addiu	$v0, $v0, %lo(ExceptionHandler + 0x70)
	addiu	$k0, $k0, %lo(card_fast_irq_hook_stub)
	addiu	$k1, $k1, %lo(card_fast_irq_hook_stub_end)
1:
	lw	$v1, 0($k0)
	addiu	$k0, $k0, 4
	addiu	$v0, $v0, 4
	bne	$k0, $k1, 1b
	sw	$v1, -4($v0)
	j	FlushCache
	nop

	/* 0x63F8: Check if fast SIO0 transfer is still active */
	.globl card_fast_irq_is_active
card_fast_irq_is_active:
	lui	$v0, %hi(g_cardFastIrqActive)
	lw	$v0, %lo(g_cardFastIrqActive)($v0)
	jr	$ra
	nop

	/* 0x6408: 16-byte trampoline copied into ExceptionHandler + 0x70 */
card_fast_irq_hook_stub:
	lui	$v0, %hi(card_fast_irq_handler)
	addiu	$v0, $v0, %lo(card_fast_irq_handler)
	jalr	$v0
	nop
card_fast_irq_hook_stub_end:
	nop

	/* 0x641C: Fast SIO0 byte-transfer ISR */
card_fast_irq_handler:
	lui	$v0, %hi(g_cardFastIrqActive)
	lw	$v0, %lo(g_cardFastIrqActive)($v0)
	lui	$v1, 0x1f80
	beq	$v0, $zero, 4f
	nop
	lw	$v0, 0x1070($v1)
	nop
	andi	$v0, $v0, 0x0080
	beq	$v0, $zero, 4f
	nop
	lw	$v0, 0x1074($v1)
	nop
	andi	$v0, $v0, 0x0080
	beq	$v0, $zero, 4f
	nop
	lui	$v0, %hi(g_cardFastIrqMode)
	lw	$v0, %lo(g_cardFastIrqMode)($v0)
	addiu	$at, $zero, 4
	lbu	$v0, 0($v0)
	nop
	bne	$v0, $at, 2f
	addiu	$at, $zero, 2

	/* Mode 4: write sector byte to SIO0 TX */
	lui	$k0, %hi(g_cardFastIrqBuf)
	lw	$k0, %lo(g_cardFastIrqBuf)($k0)
	lbu	$zero, 0x1040($v1)
	lbu	$v0, 0($k0)
	lui	$at, %hi(g_cardFastIrqBuf)
	addiu	$k0, $k0, 1
	sb	$v0, 0x1040($v1)
	sw	$k0, %lo(g_cardFastIrqBuf)($at)
	lhu	$k0, 0x104a($v1)
	lui	$at, %hi(g_cardFastIrqCount)
	ori	$k0, $k0, 0x0010
	sh	$k0, 0x104a($v1)
	addiu	$k0, $zero, -129
	sw	$k0, 0x1070($v1)
	lui	$v1, %hi(g_cardFastIrqXor)
	lw	$v1, %lo(g_cardFastIrqXor)($v1)
	nop
	lw	$k0, 0($v1)
	nop
	xor	$k0, $k0, $v0
	sw	$k0, 0($v1)
	lui	$k0, %hi(g_cardFastIrqCount)
	lhu	$k0, %lo(g_cardFastIrqCount)($k0)
	nop
	addiu	$k0, $k0, 1
	sh	$k0, %lo(g_cardFastIrqCount)($at)
	sltiu	$at, $k0, 128
	bne	$at, $zero, 1f
	lui	$at, %hi(g_cardFastIrqActive)
	sh	$zero, %lo(g_cardFastIrqActive)($at)
1:
	j	5f
	nop

	/* Unreachable dead load preserved in original */
	lui	$k0, %hi(g_cardFastIrqMode)
	lw	$k0, %lo(g_cardFastIrqMode)($k0)
	nop
	lbu	$k0, 0($k0)
	nop
	addiu	$at, $zero, 2

	/* Mode 2: read sector byte from SIO0 RX */
2:
	bne	$v0, $at, 4f
	nop
	lui	$k0, %hi(g_cardFastIrqBuf)
	lw	$k0, %lo(g_cardFastIrqBuf)($k0)
	lbu	$v0, 0x1040($v1)
	lui	$at, %hi(g_cardFastIrqBuf)
	sb	$v0, 0($k0)
	sb	$zero, 0x1040($v1)
	addiu	$k0, $k0, 1
	sw	$k0, %lo(g_cardFastIrqBuf)($at)
	lhu	$k0, 0x104a($v1)
	nop
	ori	$k0, $k0, 0x0010
	sh	$k0, 0x104a($v1)
	addiu	$k0, $zero, -129
	sw	$k0, 0x1070($v1)
	lui	$v1, %hi(g_cardFastIrqXor)
	lw	$v1, %lo(g_cardFastIrqXor)($v1)
	lui	$at, %hi(g_cardFastIrqCount)
	lw	$k0, 0($v1)
	nop
	xor	$k0, $k0, $v0
	sw	$k0, 0($v1)
	lui	$k0, %hi(g_cardFastIrqCount)
	lhu	$k0, %lo(g_cardFastIrqCount)($k0)
	nop
	addiu	$k0, $k0, 1
	sh	$k0, %lo(g_cardFastIrqCount)($at)
	sltiu	$at, $k0, 127
	bne	$at, $zero, 3f
	lui	$at, %hi(g_cardFastIrqActive)
	sh	$zero, %lo(g_cardFastIrqActive)($at)
3:
	j	5f
	nop

4:
	jr	$ra
	nop

	/* Fast return from exception restoring minimal saved state */
5:
	addiu	$k0, $zero, 0x0100
	lw	$k0, 8($k0)
	nop
	lw	$k0, 0($k0)
	nop
	lw	$v0, 16($k0)
	lw	$v1, 20($k0)
	lw	$ra, 132($k0)
	addi	$k0, $k0, 8
	lw	$at, 4($k0)
	lw	$k0, 128($k0)
	nop
	jr	$k0
	rfe
	.space	0x0c

	.data
g_cardFastIrqCount:
	.word	0
	.word	42
	.word	0, 0

	.bss
g_cardFastIrqActive:
	.space	4
g_cardFastIrqBuf:
	.space	4
g_cardFastIrqMode:
	.space	4
g_cardFastIrqXor:
	.space	4
