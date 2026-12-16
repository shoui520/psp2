/*
 * Sony PSP2 (Cortex-A9 MP) Thumb-2 PLDW fill and blt routines for pixman-arm-neon.
 * Matches ScePsp2Compat:
 *   0x8111cf0c (200B): pixman_composite_src_n_8888_asm_psp2
 *   0x8111cfd4 (280B): pixman_composite_src_8888_8888_asm_psp2
 */

	.syntax unified
	.cpu cortex-a9
	.arch_extension mp
	.fpu neon
	.thumb

	.section .text.pixman_composite_src_n_8888_asm_psp2, "ax", %progbits
	.p2align 1
	.global pixman_composite_src_n_8888_asm_psp2
	.hidden pixman_composite_src_n_8888_asm_psp2
	.type pixman_composite_src_n_8888_asm_psp2, %function
	.thumb_func
pixman_composite_src_n_8888_asm_psp2:
	push {r4-r6, lr}
	ldr r4, [sp, #0x10]
	mov lr, r0
	sub.w r3, r3, r0
	subs r1, #1
	blt.n .Lfill_done
	cmp r0, #0x10
	mov r5, r4
	mov r6, r4
	mov r12, r4
	blt.n .Lfill_short_loop
.Lfill_long_loop:
	tst.w r2, #0x1f
	beq.n .Lfill_aligned
	tst.w r2, #0xf
	beq.n .Lfill_align16
	tst.w r2, #4
	beq.n .Lfill_align8
	stm r2!, {r4}
	sub.w r0, r0, #1
.Lfill_align8:
	tst.w r2, #8
	beq.n .Lfill_align16
	stm r2!, {r4, r5}
	sub.w r0, r0, #2
.Lfill_align16:
	stm.w r2!, {r4-r6, r12}
	sub.w r0, r0, #4
.Lfill_aligned:
	subs r0, #0x10
	blt.n .Lfill_tail_16
.Lfill_bulk:
	subs r0, #8
	stm.w r2!, {r4-r6, r12}
	stm.w r2!, {r4-r6, r12}
	bge.n .Lfill_bulk
.Lfill_tail_16:
	tst.w r0, #7
	stm.w r2!, {r4-r6, r12}
	stm.w r2!, {r4-r6, r12}
	beq.n .Lfill_next_row
	tst.w r0, #4
	beq.n .Lfill_tail_2
	stm.w r2!, {r4-r6, r12}
.Lfill_tail_2:
	tst.w r0, #2
	beq.n .Lfill_tail_1
	stm r2!, {r4, r5}
.Lfill_tail_1:
	tst.w r0, #1
	beq.n .Lfill_next_row
	stm r2!, {r4}
.Lfill_next_row:
	add.w r2, r2, r3, lsl #2
	subs r1, #1
	pldw [r2]
	mov r0, lr
	bge.n .Lfill_long_loop
	pop {r4-r6, pc}
.Lfill_short_loop:
	tst.w r0, #8
	beq.n .Lfill_short_7
	stm.w r2!, {r4-r6, r12}
	stm.w r2!, {r4-r6, r12}
.Lfill_short_7:
	tst.w r0, #7
	beq.n .Lfill_short_next
	tst.w r0, #4
	beq.n .Lfill_short_2
	stm.w r2!, {r4-r6, r12}
.Lfill_short_2:
	tst.w r0, #2
	beq.n .Lfill_short_1
	stm r2!, {r4, r5}
.Lfill_short_1:
	tst.w r0, #1
	beq.n .Lfill_short_next
	stm r2!, {r4}
.Lfill_short_next:
	add.w r2, r2, r3, lsl #2
	subs r1, #1
	pldw [r2]
	bge.n .Lfill_short_loop
.Lfill_done:
	pop {r4-r6, pc}
	.size pixman_composite_src_n_8888_asm_psp2, .-pixman_composite_src_n_8888_asm_psp2

	.section .text.pixman_composite_src_8888_8888_asm_psp2, "ax", %progbits
	.p2align 1
	.global pixman_composite_src_8888_8888_asm_psp2
	.hidden pixman_composite_src_8888_8888_asm_psp2
	.type pixman_composite_src_8888_8888_asm_psp2, %function
	.thumb_func
pixman_composite_src_8888_8888_asm_psp2:
	push.w {r4-r8, lr}
	ldr r7, [sp, #0x18]
	ldr.w r8, [sp, #0x1c]
	mov lr, r0
	sub.w r3, r3, r0
	sub.w r8, r8, r0
	subs r1, #1
	blt.n .Lblt_done
	cmp r0, #0x10
	blt.n .Lblt_short_loop
.Lblt_long_loop:
	tst.w r2, #0x1f
	beq.n .Lblt_aligned
	tst.w r2, #0xf
	beq.n .Lblt_align16
	tst.w r2, #4
	beq.n .Lblt_align8
	ldm r7!, {r4}
	stm r2!, {r4}
	sub.w r0, r0, #1
.Lblt_align8:
	tst.w r2, #8
	beq.n .Lblt_align16
	ldm r7!, {r4, r5}
	stm r2!, {r4, r5}
	sub.w r0, r0, #2
.Lblt_align16:
	ldm.w r7!, {r4-r6, r12}
	stm.w r2!, {r4-r6, r12}
	sub.w r0, r0, #4
.Lblt_aligned:
	subs r0, #0x10
	blt.n .Lblt_tail_16
.Lblt_bulk:
	subs r0, #8
	ldm.w r7!, {r4-r6, r12}
	pld [r7, #0x20]
	vldmia r7!, {d0-d1}
	pld [r7, #0x30]
	stm.w r2!, {r4-r6, r12}
	vstmia r2!, {d0-d1}
	bge.n .Lblt_bulk
.Lblt_tail_16:
	tst.w r0, #7
	ldm.w r7!, {r4-r6, r12}
	vldmia r7!, {d0-d1}
	stm.w r2!, {r4-r6, r12}
	vstmia r2!, {d0-d1}
	beq.n .Lblt_next_row
	tst.w r0, #4
	beq.n .Lblt_tail_2
	ldm.w r7!, {r4-r6, r12}
	stm.w r2!, {r4-r6, r12}
.Lblt_tail_2:
	tst.w r0, #2
	beq.n .Lblt_tail_1
	ldm r7!, {r4, r5}
	stm r2!, {r4, r5}
.Lblt_tail_1:
	tst.w r0, #1
	beq.n .Lblt_next_row
	ldm r7!, {r4}
	stm r2!, {r4}
.Lblt_next_row:
	add.w r7, r7, r8, lsl #2
	add.w r2, r2, r3, lsl #2
	subs r1, #1
	pld [r7]
	pldw [r2]
	mov r0, lr
	bge.n .Lblt_long_loop
	pop.w {r4-r8, pc}
.Lblt_short_loop:
	tst.w r0, #8
	beq.n .Lblt_short_7
	ldm.w r7!, {r4-r6, r12}
	vldmia r7!, {d0-d1}
	stm.w r2!, {r4-r6, r12}
	vstmia r2!, {d0-d1}
.Lblt_short_7:
	tst.w r0, #7
	beq.n .Lblt_short_next
	tst.w r0, #4
	beq.n .Lblt_short_2
	ldm.w r7!, {r4-r6, r12}
	stm.w r2!, {r4-r6, r12}
.Lblt_short_2:
	tst.w r0, #2
	beq.n .Lblt_short_1
	ldm r7!, {r4, r5}
	stm r2!, {r4, r5}
.Lblt_short_1:
	tst.w r0, #1
	beq.n .Lblt_short_next
	ldm r7!, {r4}
	stm r2!, {r4}
.Lblt_short_next:
	add.w r7, r7, r8, lsl #2
	add.w r2, r2, r3, lsl #2
	subs r1, #1
	pld [r7]
	pldw [r2]
	bge.n .Lblt_short_loop
.Lblt_done:
	pop.w {r4-r8, pc}
	.size pixman_composite_src_8888_8888_asm_psp2, .-pixman_composite_src_8888_8888_asm_psp2

	.section .note.GNU-stack, "", %progbits
