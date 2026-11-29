/*
 * PlayStation 1 System ROM (Kernel RAM 0x00000C80..0x00001030)
 * Exception handler, vector installation, custom/default exception exit,
 * and ReturnFromException.
 */

	.set noreorder
	.set noat
	.text

	/* 0x0C80: C0(0x06) ExceptionHandler */
	.globl ExceptionHandler
ExceptionHandler:
	.space	0x10			/* Hook patch area 1 (0x0C80..0x0C90) */
	addiu	$k0, $zero, 0x0100
	lw	$k0, 8($k0)		/* g_pcbDesc.base */
	nop
	lw	$k0, 0($k0)		/* current TCB */
	nop
	addi	$k0, $k0, 8		/* &tcb->regs */
	sw	$at, 4($k0)
	sw	$v0, 8($k0)
	sw	$v1, 12($k0)
	sw	$ra, 124($k0)
	jal	get_cause_epc
	nop
	andi	$v0, $v0, 0x3c
	bne	$v0, $zero, 1f
	nop
	lw	$v0, 0($v1)
	nop
	srl	$v0, $v0, 24
	andi	$v0, $v0, 0xfe
	addiu	$at, $zero, 0x4a	/* GTE (COP2) opcode */
	bne	$v0, $at, 1f
	nop
	addi	$v1, $v1, 4		/* Skip GTE instruction on IRQ */
1:
	sw	$v1, 128($k0)		/* EPC */
	.space	0x40			/* Hook patch area 2 (0x0CF0..0x0D30, used by card_fast_irq) */
	sw	$a0, 16($k0)
	sw	$a1, 20($k0)
	sw	$a2, 24($k0)
	sw	$a3, 28($k0)
	mfc0	$a0, $12
	nop
	sw	$a0, 140($k0)		/* SR */
	mfc0	$a1, $13
	nop
	sw	$a1, 144($k0)		/* Cause */
	sw	$k1, 108($k0)
	sw	$s0, 64($k0)
	sw	$s1, 68($k0)
	sw	$s2, 72($k0)
	sw	$s3, 76($k0)
	sw	$s4, 80($k0)
	sw	$s5, 84($k0)
	sw	$s6, 88($k0)
	sw	$s7, 92($k0)
	sw	$t0, 32($k0)
	sw	$t1, 36($k0)
	sw	$t2, 40($k0)
	sw	$t3, 44($k0)
	sw	$t4, 48($k0)
	sw	$t5, 52($k0)
	sw	$t6, 56($k0)
	sw	$t7, 60($k0)
	sw	$t8, 96($k0)
	sw	$t9, 100($k0)
	sw	$gp, 112($k0)
	sw	$sp, 116($k0)
	sw	$fp, 120($k0)
	mfhi	$a0
	nop
	sw	$a0, 132($k0)		/* HI */
	mflo	$a0
	nop
	sw	$a0, 136($k0)		/* LO */

	/* Switch to kernel exception stack and dispatch priority chains 0..3 */
	lui	$sp, %hi(g_kstackTop)
	addiu	$s3, $zero, 0x0100
	lw	$sp, %lo(g_kstackTop)($sp)
	lw	$s3, 0($s3)		/* g_excbDesc.base */
	lui	$gp, %hi(_gp)
	addiu	$gp, $gp, %lo(_gp)
	addu	$fp, $sp, $zero
	addi	$s4, $s3, 32		/* 4 priority queues x 8 bytes */
2:
	lw	$s6, 0($s3)
	nop
	beq	$s6, $zero, 5f
	nop
3:
	lw	$s1, 8($s6)		/* verifier */
	lw	$s0, 4($s6)		/* handler */
	beq	$s1, $zero, 4f
	nop
	jalr	$s1
	nop
	beq	$v0, $zero, 4f
	nop
	beq	$s0, $zero, 4f
	addu	$a0, $v0, $zero
	jalr	$s0
	nop
4:
	lw	$s6, 0($s6)
	nop
	bne	$s6, $zero, 3b
	nop
5:
	addi	$s3, $s3, 8
	bne	$s4, $s3, 2b
	nop

	/* Longjmp to g_excpExitBuf (defaults to ReturnFromException) */
	addiu	$k0, $zero, 0x0100
	lw	$k0, 8($k0)
	lui	$a0, %hi(g_excpExitBuf)
	lw	$k0, 0($k0)
	addiu	$a0, $a0, %lo(g_excpExitBuf)
	lw	$a0, 0($a0)
	addiu	$a1, $zero, 1
	addi	$k0, $k0, 8
	lw	$ra, 0($a0)
	lw	$gp, 44($a0)
	lw	$sp, 4($a0)
	lw	$fp, 8($a0)
	lw	$s0, 12($a0)
	lw	$s1, 16($a0)
	lw	$s2, 20($a0)
	lw	$s3, 24($a0)
	lw	$s4, 28($a0)
	lw	$s5, 32($a0)
	lw	$s6, 36($a0)
	lw	$s7, 40($a0)
	addu	$v0, $a1, $zero
	jr	$ra
	nop

	/* 0x0EA0: Read Cause and EPC */
get_cause_epc:
	mfc0	$v0, $13
	mfc0	$v1, $14
	jr	$ra
	nop

	/* 0x0EB0: C0(0x07) InstallExceptionHandlers */
	.globl InstallExceptionHandlers
InstallExceptionHandlers:
	lui	$v0, 0x8000
	lui	$k0, %hi(excp_vector_stub)
	lui	$k1, %hi(excp_vector_stub_end)
	ori	$v0, $v0, 0x0080
	addiu	$k0, $k0, %lo(excp_vector_stub)
	addiu	$k1, $k1, %lo(excp_vector_stub_end)
6:
	lw	$v1, 0($k0)
	addiu	$k0, $k0, 4
	addiu	$v0, $v0, 4
	bne	$k0, $k1, 6b
	sw	$v1, -4($v0)

	lui	$k0, %hi(excp_vector_stub)
	lui	$k1, %hi(excp_vector_stub_end)
	lui	$v0, 0x8000
	addiu	$k0, $k0, %lo(excp_vector_stub)
	addiu	$k1, $k1, %lo(excp_vector_stub_end)
7:
	lw	$v1, 0($k0)
	addiu	$k0, $k0, 4
	addiu	$v0, $v0, 4
	bne	$k0, $k1, 7b
	sw	$v1, -4($v0)
	j	FlushCache
	nop

excp_vector_stub:
	lui	$k0, %hi(ExceptionHandler)
	addiu	$k0, $k0, %lo(ExceptionHandler)
	jr	$k0
	nop
excp_vector_stub_end:
	nop

	/* 0x0F20: B0(0x19) SetCustomExitFromException */
	.globl SetCustomExitFromException
SetCustomExitFromException:
	lui	$at, %hi(g_excpExitBuf)
	jr	$ra
	sw	$a0, %lo(g_excpExitBuf)($at)

	/* 0x0F2C: B0(0x18) SetDefaultExitFromException */
	.globl SetDefaultExitFromException
SetDefaultExitFromException:
	lui	$v0, %hi(g_defaultExcpBuf)
	addiu	$v0, $v0, %lo(g_defaultExcpBuf)
	lui	$at, %hi(g_excpExitBuf)
	jr	$ra
	sw	$v0, %lo(g_excpExitBuf)($at)

	/* 0x0F40: B0(0x17) ReturnFromException */
	.globl ReturnFromException
ReturnFromException:
	addiu	$k0, $zero, 0x0100
	lw	$k0, 8($k0)
	nop
	lw	$k0, 0($k0)
	nop
	addi	$a0, $k0, 8
	lw	$v0, 136($a0)
	nop
	mtlo	$v0
	nop
	lw	$v0, 132($a0)
	nop
	mthi	$v0
	nop
	lw	$v0, 140($a0)
	nop
	mtc0	$v0, $12
	nop
	lw	$v0, 8($a0)
	lw	$v1, 12($a0)
	lw	$a1, 20($a0)
	lw	$a2, 24($a0)
	lw	$a3, 28($a0)
	lw	$t0, 32($a0)
	lw	$t1, 36($a0)
	lw	$t2, 40($a0)
	lw	$t3, 44($a0)
	lw	$t4, 48($a0)
	lw	$t5, 52($a0)
	lw	$t6, 56($a0)
	lw	$t7, 60($a0)
	lw	$s0, 64($a0)
	lw	$s1, 68($a0)
	lw	$s2, 72($a0)
	lw	$s3, 76($a0)
	lw	$s4, 80($a0)
	lw	$s5, 84($a0)
	lw	$s6, 88($a0)
	lw	$s7, 92($a0)
	lw	$t8, 96($a0)
	lw	$t9, 100($a0)
	lw	$k1, 108($a0)
	lw	$gp, 112($a0)
	lw	$sp, 116($a0)
	lw	$fp, 120($a0)
	lw	$ra, 124($a0)
	nop
	lw	$at, 4($a0)
	lw	$k0, 128($a0)
	nop
	lw	$a0, 16($a0)
	nop
	jr	$k0
	rfe

	/* 0x1018: Get kernel exception stack top */
	.globl get_kstack_top
get_kstack_top:
	lui	$v0, %hi(g_kstackTop)
	lw	$v0, %lo(g_kstackTop)($v0)
	jr	$ra
	nop
	nop
	nop

	.data
	.globl g_kstackTop
g_kstackTop:
	.word	g_kstack + 0x1000
	.globl g_defaultExcpBuf
g_defaultExcpBuf:
	.word	ReturnFromException
	.word	g_kstack + 0x0ffc
	.space	0x34
