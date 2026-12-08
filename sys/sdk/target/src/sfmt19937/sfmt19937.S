/*
 * libSceSfmt19937 (the SDK's static library, sfmt19937.o): Sony's hand-written Thumb-2/NEON
 * SFMT-19937 (Saito and Matsumoto's SIMD-oriented Fast Mersenne Twister, MEXP 19937, POS1 122,
 * SL1 18, SL2 1, SR1 11, SR2 1). Names are the archive's symbols.
 *
 * The context is { idx; sfmt[156][4] }: the state starts 4 bytes in. GenRand32 and GenRand64
 * pass the number of words they consume (1 or 2) to _sceSfmt19937GenRandCore in ip and branch
 * into it when the state is used up; FillArray32 checks its arguments and falls through into
 * FillArray64 with the size in 64-bit words.
 *
 * One recursion step keeps the previous two results in q2 (r1) and q3 (r2), the mask in q10 and
 * zero in q9; q0 is the word being replaced and q1 the word POS1 ahead:
 *	r = a ^ (a <<< 8 bits) ^ ((b >> 11) & mask) ^ (r1 >>> 8 bits) ^ (r2 << 18)
 */
	.syntax unified
	.arch	armv7-a
	.cpu	cortex-a9
	.fpu	neon
	.thumb

#define SCE_SFMT19937_ERROR_INVALID_POINTER_LO	0x0700	/* 0x80490700 */
#define SCE_SFMT19937_ERROR_INVALID_STATE_LO	0x0701	/* 0x80490701 */
#define SCE_SFMT19937_ERROR_HI			0x8049
#define SFMT_N					156	/* 128-bit words of state */
#define SFMT_N32				624
#define SFMT_POS1				122

	/* q3 = the next 128-bit word; q2 = the previous one */
	.macro	SFMT_RECURSION
	vext.8	q8, q9, q0, #15
	veor	q0, q0, q8
	vshr.u32	q1, q1, #11
	vand	q1, q1, q10
	veor	q0, q0, q1
	vext.8	q2, q2, q9, #1
	veor	q0, q0, q2
	vshl.i32	q8, q3, #18
	vorr	q2, q3, q3
	veor	q3, q0, q8
	.endm

	.text
	.balign	2

	.global	sceSfmt19937GenRand32
	.type	sceSfmt19937GenRand32, %function
	.thumb_func
sceSfmt19937GenRand32:
	.fnstart
	ldr	r2, [r0]
	mov.w	ip, #1
	cmp.w	r2, #SFMT_N32
	bge	.Lgen_rand_core
	adds	r2, #1
	str	r2, [r0]
	ldr.w	r0, [r0, r2, lsl #2]		/* sfmt[idx], 4 bytes past idx */
	bx	lr
	.fnend
	.size	sceSfmt19937GenRand32, . - sceSfmt19937GenRand32

	/* an odd index takes the word there and a zero high half */
	.global	sceSfmt19937GenRand64
	.type	sceSfmt19937GenRand64, %function
	.thumb_func
sceSfmt19937GenRand64:
	.fnstart
	ldr	r2, [r0]
	mov.w	ip, #2
	cmp.w	r2, #SFMT_N32
	bge	.Lgen_rand_core
	ands.w	r1, r2, #1
	add.w	r3, r2, #2
	sub.w	r3, r3, r1
	str	r3, [r0]
	add.w	r2, r0, r2, lsl #2
	ldr	r0, [r2, #4]
	ite	eq
	ldreq	r1, [r2, #8]
	movne	r1, #0
	bx	lr
	.fnend
	.size	sceSfmt19937GenRand64, . - sceSfmt19937GenRand64

	/* regenerates the state in place; ip (1 or 2) words of it are returned and consumed */
	.type	_sceSfmt19937GenRandCore, %function
	.thumb_func
_sceSfmt19937GenRandCore:
.Lgen_rand_core:
	.fnstart
	vmov.i32	q9, #0
	movw	r1, #:lower16:_sceSfmt19937Mask
	movt	r1, #:upper16:_sceSfmt19937Mask
	vldmia	r1, {d20-d21}
	adds	r0, #4				/* the state */
	mov.w	r1, #0
	adds.w	r2, r0, #(SFMT_N - 2) * 16
	vldmia	r2!, {d4-d5}
	vldmia	r2, {d6-d7}
	mov	r2, r0
	adds.w	r3, r2, #SFMT_POS1 * 16
.Lcore_head:
	vldmia	r2, {d0-d1}
	vldmia	r3!, {d2-d3}
	SFMT_RECURSION
	vstmia	r2!, {d6-d7}
	adds	r1, #1
	cmp	r1, #SFMT_N - SFMT_POS1
	blt	.Lcore_head
	subs.w	r3, r2, #(SFMT_N - SFMT_POS1) * 16
.Lcore_tail:
	vldmia	r2, {d0-d1}
	vldmia	r3!, {d2-d3}
	SFMT_RECURSION
	vstmia	r2!, {d6-d7}
	adds	r1, #1
	cmp	r1, #SFMT_N
	blt	.Lcore_tail
	str.w	ip, [r0, #-4]			/* idx = words used */
	ldr	r2, [r0]
	cmp.w	ip, #1
	ite	eq
	moveq	r1, #0
	ldrne	r1, [r0, #4]
	mov	r0, r2
	bx	lr
	.fnend
	.size	_sceSfmt19937GenRandCore, . - _sceSfmt19937GenRandCore

	/* SIZE 32-bit words: a multiple of four; goes on into FillArray64 */
	.global	sceSfmt19937FillArray32
	.type	sceSfmt19937FillArray32, %function
	.thumb_func
sceSfmt19937FillArray32:
	.fnstart
	tst	r0, r0
	beq	.Lfill_invalid_pointer
	tst	r1, r1
	beq	.Lfill_invalid_pointer
	tst.w	r2, #3
	bne	.Lfill_invalid_state
	mov.w	r2, r2, lsr #1
	.fnend
	.size	sceSfmt19937FillArray32, . - sceSfmt19937FillArray32

	/* SIZE 64-bit words: even, at least the state's size, and only from a fresh state */
	.global	sceSfmt19937FillArray64
	.type	sceSfmt19937FillArray64, %function
	.thumb_func
sceSfmt19937FillArray64:
	.fnstart
	tst	r0, r0
	beq	.Lfill_invalid_pointer
	tst	r1, r1
	beq	.Lfill_invalid_pointer
	tst.w	r2, #1
	bne	.Lfill_invalid_state
	mov.w	r2, r2, lsr #1
	ldr	r3, [r0]
	cmp.w	r3, #SFMT_N32
	bne	.Lfill_invalid_state
	cmp	r2, #SFMT_N
	blt	.Lfill_invalid_state
	b	.Lfill_array_core
.Lfill_invalid_pointer:
	movw	r0, #SCE_SFMT19937_ERROR_INVALID_POINTER_LO
	movt	r0, #SCE_SFMT19937_ERROR_HI
	bx	lr
.Lfill_invalid_state:
	movw	r0, #SCE_SFMT19937_ERROR_INVALID_STATE_LO
	movt	r0, #SCE_SFMT19937_ERROR_HI
	bx	lr
	.fnend
	.size	sceSfmt19937FillArray64, . - sceSfmt19937FillArray64

/*
 * r2 128-bit words into the array at r1, the state following on from its end. The first two
 * loops read the state; when the array is longer than twice the state the third goes on
 * reading the array 156 words back. When it is shorter, the array's last words are copied into
 * the state (r0) first, and the last loop writes every result to both.
 */
	.type	_sceSfmt19937FillArrayCore, %function
	.thumb_func
_sceSfmt19937FillArrayCore:
.Lfill_array_core:
	.fnstart
	.save	{r4, r5, r6, r7}
	push	{r4, r5, r6, r7}
	mov.w	r3, #SFMT_N32
	str	r3, [r0]
	vmov.i32	q9, #0
	movw	r3, #:lower16:_sceSfmt19937Mask
	movt	r3, #:upper16:_sceSfmt19937Mask
	vldmia	r3, {d20-d21}
	adds	r0, #4				/* the state */
	adds.w	r3, r0, #(SFMT_N - 2) * 16
	vldmia	r3!, {d4-d5}
	vldmia	r3, {d6-d7}
	mov.w	ip, #0
	mov	r4, r0
	adds.w	r5, r4, #SFMT_POS1 * 16
	mov	r6, r1
.Lfill_head:
	vldmia	r4!, {d0-d1}
	vldmia	r5!, {d2-d3}
	SFMT_RECURSION
	vstmia	r6!, {d6-d7}
	add.w	ip, ip, #1
	cmp.w	ip, #SFMT_N - SFMT_POS1
	blt	.Lfill_head
	subs.w	r5, r6, #(SFMT_N - SFMT_POS1) * 16
.Lfill_tail:
	vldmia	r4!, {d0-d1}
	vldmia	r5!, {d2-d3}
	SFMT_RECURSION
	vstmia	r6!, {d6-d7}
	add.w	ip, ip, #1
	cmp.w	ip, #SFMT_N
	blt	.Lfill_tail
	adds.w	r3, ip, #SFMT_N
	cmp	r3, r2
	bge	.Lfill_copy
	subs.w	r4, r6, #SFMT_N * 16
	adds.w	r5, r4, #SFMT_POS1 * 16
.Lfill_array:
	vldmia	r4!, {d0-d1}
	vldmia	r5!, {d2-d3}
	SFMT_RECURSION
	vstmia	r6!, {d6-d7}
	add.w	ip, ip, #1
	adds.w	r3, ip, #SFMT_N
	cmp	r3, r2
	blt	.Lfill_array
.Lfill_copy:
	mov	r7, r2
	cmp.w	r2, #SFMT_N * 2
	bge	.Lfill_last
	subs.w	r3, r2, #SFMT_N
	adds.w	r3, r1, r3, lsl #4
.Lfill_copy_word:
	vldmia	r3!, {d0-d1}
	vstmia	r0!, {d0-d1}
	adds	r7, #1
	cmp.w	r7, #SFMT_N * 2
	blt	.Lfill_copy_word
.Lfill_last:
	cmp	ip, r2
	bge	.Lfill_done
.Lfill_last_word:
	vldmia	r4!, {d0-d1}
	vldmia	r5!, {d2-d3}
	SFMT_RECURSION
	vstmia	r6!, {d6-d7}
	vstmia	r0!, {d6-d7}
	add.w	ip, ip, #1
	cmp	ip, r2
	blt	.Lfill_last_word
.Lfill_done:
	mov.w	r0, #0
	pop	{r4, r5, r6, r7}
	bx	lr
	.fnend
	.size	_sceSfmt19937FillArrayCore, . - _sceSfmt19937FillArrayCore

/*
 * makes the state's period 2^19937 - 1: when the inner product of the first 128 bits with the
 * parity vector is even, flips the lowest set bit of the parity in the state
 */
	.type	_sceSfmt19937PeriodCheck, %function
	.thumb_func
_sceSfmt19937PeriodCheck:
	.fnstart
	.save	{r4, r5}
	push	{r4, r5}
	mov.w	r1, #0				/* inner */
	mov.w	r2, #4
	adds	r3, r0, #4			/* the state */
	movw	ip, #:lower16:_sceSfmt19937Parity
	movt	ip, #:upper16:_sceSfmt19937Parity
.Lparity_word:
	ldr	r4, [r3]
	adds	r3, #4
	ldr.w	r5, [ip]
	add.w	ip, ip, #4
	and.w	r4, r4, r5
	eor.w	r4, r4, r4, lsr #16
	eor.w	r4, r4, r4, lsr #8
	eor.w	r4, r4, r4, lsr #4
	eor.w	r4, r4, r4, lsr #2
	eor.w	r4, r4, r4, lsr #1
	eors	r1, r4
	adds.w	r2, r2, #0xffffffff
	bne	.Lparity_word
	ands.w	r1, r1, #1
	bne	.Lperiod_done
	mov.w	r2, #4
	adds	r3, r0, #4
	movw	ip, #:lower16:_sceSfmt19937Parity
	movt	ip, #:upper16:_sceSfmt19937Parity
.Lfix_word:
	ldr.w	r4, [ip]
	cbz	r4, .Lfix_next
	add.w	r5, r4, #0xffffffff
	eors	r4, r5
	clz	r4, r4
	mov.w	r5, #0x80000000
	lsr.w	r5, r5, r4
	ldr	r1, [r3]
	eors	r1, r5
	str	r1, [r3]
	pop	{r4, r5}
	bx	lr
.Lfix_next:
	adds	r3, #4
	add.w	ip, ip, #4
	adds.w	r2, r2, #0xffffffff
	bne	.Lfix_word
.Lperiod_done:
	pop	{r4, r5}
	bx	lr
	.fnend
	.size	_sceSfmt19937PeriodCheck, . - _sceSfmt19937PeriodCheck

	.global	sceSfmt19937InitGenRand
	.type	sceSfmt19937InitGenRand, %function
	.thumb_func
sceSfmt19937InitGenRand:
	.fnstart
	cbz	r0, .Linit_invalid_pointer
	.save	{r4, lr}
	push	{r4, lr}
	mov.w	r2, #SFMT_N32
	str	r2, [r0]
	str	r1, [r0, #4]			/* state[0] = seed */
	add.w	r4, r0, #8
	mov.w	ip, #1
	movw	r3, #0x8965			/* 1812433253 */
	movt	r3, #0x6c07
.Linit_word:
	eor.w	r2, r1, r1, lsr #30
	muls	r2, r3, r2
	add.w	r1, r2, ip
	str	r1, [r4]
	adds	r4, #4
	add.w	ip, ip, #1
	cmp.w	ip, #SFMT_N32
	blt	.Linit_word
	bl	_sceSfmt19937PeriodCheck
	mov.w	r0, #0
	pop	{r4, pc}
.Linit_invalid_pointer:
	movw	r0, #SCE_SFMT19937_ERROR_INVALID_POINTER_LO
	movt	r0, #SCE_SFMT19937_ERROR_HI
	bx	lr
	.fnend
	.size	sceSfmt19937InitGenRand, . - sceSfmt19937InitGenRand

/*
 * init_by_array with lag 11 and mid 306: r6, r7, r8 and r9 walk the state at i, i + mid,
 * i + 623 and i + mid + lag, wrapping at its end; r4 counts i modulo 624 and r5 the key words
 */
	.global	sceSfmt19937InitByArray
	.type	sceSfmt19937InitByArray, %function
	.thumb_func
sceSfmt19937InitByArray:
	.fnstart
	tst	r0, r0
	it	ne
	tstne	r1, r1
	beq.w	.Larray_invalid_pointer
	.save	{r4, r5, r6, r7, r8, r9, r10, r11, lr}
	push.w	{r4, r5, r6, r7, r8, r9, r10, r11, lr}
	mov.w	r3, #SFMT_N32
	str	r3, [r0]
	adds	r0, #4				/* the state */
	add.w	ip, r0, #SFMT_N32 * 4
	mov	r4, r0
	movw	r5, #0x8b8b
	movt	r5, #0x8b8b
.Larray_fill:
	str	r5, [r4]
	adds	r4, #4
	cmp	r4, ip
	bne	.Larray_fill
	adds	r4, r2, #1			/* count = max(keylength + 1, 624) - 1 */
	cmp	r3, r4
	it	lt
	movlt	r3, r4
	adds.w	r3, r3, #0xffffffff
	mov.w	r4, #0
	mov.w	r5, #0xffffffff
	mov	r6, r0
	add.w	r7, r0, #306 * 4
	addw	r8, r0, #623 * 4
	addw	r9, r0, #317 * 4
.Larray_key:
	ldr.w	r10, [r6]
	ldr.w	r11, [r7]
	ldr.w	ip, [r8]
	eor.w	r10, r10, r11
	eor.w	r10, r10, ip
	eor.w	r10, r10, r10, lsr #27
	movw	ip, #0x660d			/* 1664525 */
	movt	ip, #0x19
	mul.w	r10, r10, ip
	add	r11, r10
	str.w	r11, [r7]
	cbz	r1, .Larray_key_index
	cmp	r4, #0
	it	eq
	addeq	r10, r2
	beq	.Larray_key_index
	ldr.w	ip, [r1]
	adds	r1, #4
	add	r10, ip
	add.w	ip, r5, #1
	cmp	ip, r2
	it	eq
	moveq	r1, #0
.Larray_key_index:
	add	r10, r4
	str.w	r10, [r6]
	ldr.w	r11, [r9]
	add	r11, r10
	str.w	r11, [r9]
	adds	r4, #1
	adds	r5, #1
	adds	r6, #4
	adds	r7, #4
	add.w	r8, r8, #4
	add.w	r9, r9, #4
	cmp.w	r4, #SFMT_N32
	it	ge
	movge	r4, #0
	add.w	ip, r0, #SFMT_N32 * 4
	cmp	r6, ip
	it	eq
	moveq	r6, r0
	cmp	r7, ip
	it	eq
	moveq	r7, r0
	cmp	r8, ip
	it	eq
	moveq	r8, r0
	cmp	r9, ip
	it	eq
	moveq	r9, r0
	cmp	r5, r3
	bne	.Larray_key
	mov.w	r5, #SFMT_N32
.Larray_mix:
	ldr.w	r10, [r6]
	ldr.w	r11, [r7]
	ldr.w	ip, [r8]
	add	r10, r11
	add	r10, ip
	eor.w	r10, r10, r10, lsr #27
	movw	ip, #0x8b65			/* 1566083941 */
	movt	ip, #0x5d58
	mul.w	r10, r10, ip
	eor.w	r11, r11, r10
	str.w	r11, [r7]
	sub.w	r10, r10, r4
	str.w	r10, [r6]
	ldr.w	r11, [r9]
	eor.w	r11, r11, r10
	str.w	r11, [r9]
	adds	r4, #1
	adds.w	r5, r5, #0xffffffff
	adds	r6, #4
	adds	r7, #4
	add.w	r8, r8, #4
	add.w	r9, r9, #4
	cmp.w	r4, #SFMT_N32
	it	ge
	movge	r4, #0
	add.w	ip, r0, #SFMT_N32 * 4
	cmp	r6, ip
	it	eq
	moveq	r6, r0
	cmp	r7, ip
	it	eq
	moveq	r7, r0
	cmp	r8, ip
	it	eq
	moveq	r8, r0
	cmp	r9, ip
	it	eq
	moveq	r9, r0
	cmp	r5, #0
	bne	.Larray_mix
	subs.w	r0, r0, #4
	bl	_sceSfmt19937PeriodCheck
	mov.w	r0, #0
	pop.w	{r4, r5, r6, r7, r8, r9, r10, r11, pc}
.Larray_invalid_pointer:
	movw	r0, #SCE_SFMT19937_ERROR_INVALID_POINTER_LO
	movt	r0, #SCE_SFMT19937_ERROR_HI
	bx	lr
	.fnend
	.size	sceSfmt19937InitByArray, . - sceSfmt19937InitByArray

	.section .rodata, "a", %progbits
	.balign	16
	.type	_sceSfmt19937Parity, %object
_sceSfmt19937Parity:
	.word	0x00000001, 0x00000000, 0x00000000, 0x13c9e684
	.size	_sceSfmt19937Parity, . - _sceSfmt19937Parity

	.type	_sceSfmt19937Mask, %object
_sceSfmt19937Mask:
	.word	0xdfffffef, 0xddfecb7f, 0xbffaffff, 0xbffffff6
	.size	_sceSfmt19937Mask, . - _sceSfmt19937Mask
