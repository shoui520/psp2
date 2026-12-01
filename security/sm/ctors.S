/*
 * Secure module constructors, destructors, and stack protector failure handler,
 * placed immediately after _start in .text.entry (0x80b052..0x80b09a).
 */

	.section .text.entry, "ax"

	.global	call_ctors
call_ctors:
	add	$sp, -28
	ldc	$1, $lp
	sw	$1, ($sp)
	movu	$5, __ctors_start
	movu	$6, __ctors_end
1:	beq	$5, $6, 2f
	lw	$0, ($5)
	jsr	$0
	add	$5, 4
	bra	1b
2:	lw	$1, ($sp)
	add	$sp, 28
	jmp	$1

	.global	call_dtors
call_dtors:
	add	$sp, -28
	ldc	$1, $lp
	sw	$1, ($sp)
	movu	$5, __dtors_start
	movu	$6, __dtors_end
1:	beq	$5, $6, 2f
	lw	$0, ($5)
	jsr	$0
	add	$5, 4
	bra	1b
2:	lw	$1, ($sp)
	add	$sp, 28
	jmp	$1

	.global	__stack_chk_fail
__stack_chk_fail:
	ldc	$1, $lp
	bsr	smSyscall7
1:	jmp	1b
