/*
 * locore.S - the exception vectors, which the start code copies to the high vectors'
 * 0xffff0000 (exception_vectors to exception_vectors_end: the vectors and their targets'
 * addresses), and the exceptions' entries: each saves r0-r12, the return address and the
 * SPSR (struct exception_frame, bios.h) and calls its report in bios.c
 */

	.text
	.align	2

	.globl	exception_vectors
	.globl	exception_vectors_end
exception_vectors:
	ldr	pc, reset_addr
	ldr	pc, undefined_addr
	ldr	pc, swi_addr
	ldr	pc, prefetch_abort_addr
	ldr	pc, data_abort_addr
	.word	0			/* the unused vector */
	ldr	pc, irq_addr
	ldr	pc, fiq_addr

reset_addr:		.word	reset_entry
undefined_addr:		.word	undefined_entry
swi_addr:		.word	swi_entry
prefetch_abort_addr:	.word	prefetch_abort_entry
data_abort_addr:	.word	data_abort_entry
irq_addr:		.word	irq_entry
fiq_addr:		.word	fiq_entry
exception_vectors_end:

/* a reset comes back to NBL as a software interrupt */
	.type	reset_entry, %function
reset_entry:
	swi	0x00ffffff

/* the entry of an exception whose return address is lr - adjust */
	.macro	exception_entry name, handler, adjust
	.type	\name, %function
\name:
	.if	\adjust
	sub	lr, lr, #\adjust
	.endif
	stmfd	sp!, {r0-r12, lr}
	mrs	r0, spsr
	stmfd	sp!, {r0}
	mov	r0, sp
	bl	\handler
	ldmfd	sp!, {r0}
	ldmfd	sp!, {r0-r12, pc}^
	.endm

	exception_entry	undefined_entry, undefined_handler, 0
	exception_entry	swi_entry, swi_handler, 0
	exception_entry	prefetch_abort_entry, prefetch_abort_handler, 4
	exception_entry	data_abort_entry, data_abort_handler, 8
	exception_entry	irq_entry, irq_handler, 4
	exception_entry	fiq_entry, fiq_handler, 4
