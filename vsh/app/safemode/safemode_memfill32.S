/*
 * Handwritten Thumb-2 NEON 32-bit fill helper for static PAF builds
 * (only sce_paf_memfill32 is retained in Sony's os0:ue/safemode.self).
 */
	.syntax unified
	.thumb
	.fpu neon
	.text

	.global sce_paf_memfill32
	.type sce_paf_memfill32, %function
	.thumb_func
sce_paf_memfill32:
	.fnstart
	cbz r2, .Lfill_ret
	mov ip, r0
.Lfill_align_word:
	tst.w r0, #3
	beq .Lfill_align_cache
	subs r2, #1
	strb.w r1, [r0], #1
	mov.w r1, r1, ror #8
	bne .Lfill_align_word
	mov r0, ip
.Lfill_ret:
	bx lr
.Lfill_align_cache:
	tst.w r0, #0x1f
	beq .Lfill_blocks
	subs r2, #4
	blo .Lfill_tail_word
	str.w r1, [r0], #4
	bne .Lfill_align_cache
	mov r0, ip
	bx lr
.Lfill_blocks:
	vdup.32 q0, r1
	vmov q1, q0
.Lfill_block_loop:
	subs r2, #0x20
	blt .Lfill_tail_block
	vstmia r0!, {d0-d3}
	bne .Lfill_block_loop
	mov r0, ip
	bx lr
.Lfill_tail_block:
	adds r2, #0x1c
.Lfill_tail_word:
	adds r2, #4
.Lfill_tail:
	subs r2, #1
	strb.w r1, [r0], #1
	mov.w r1, r1, ror #8
	bne .Lfill_tail
	mov r0, ip
	bx lr
	.fnend
	.size sce_paf_memfill32, . - sce_paf_memfill32
