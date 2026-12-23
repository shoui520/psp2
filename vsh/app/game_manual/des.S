/*
 * The SDK's DES, hand-written: the eight S-boxes are merged in one table of 64 words, and the
 * data before the table is loaded backwards from it. A 64-bit argument or result is in a pair
 * of registers, its low half first.
 */
	.syntax	unified
	.arch	armv7-a
	.fpu	neon
	.thumb
	.section .text.des, "ax", %progbits
	.balign	4

/* whether the key (r0 low, r1 high) is one of the weak ones, whose halves repeat */
	.global	sceDesIsWeakKey
	.type	sceDesIsWeakKey, %function
	.thumb_func
sceDesIsWeakKey:
	push	{r4, r5, r6, lr}
	uxth	r4, r0
	uxth	r5, r1
	mov.w	r6, #0x10001
	movs	r2, #0
	mul.w	r3, r6, r5
	muls	r6, r4
	adds	r2, r2, r6
	adc.w	r3, r3, #0
	cmp	r1, r3
	it	eq
	cmpeq	r0, r2
	bne.n	.Lnot_weak
	add.w	r2, r4, r5, lsl #16
	mvns	r3, r2
	cmp	r2, r3
	it	lt
	movlt	r2, r3
	movs	r3, #0
.Lweak_next:
	ldr	r1, .Lweak_keys_address
	ldr	r1, [r3, r1]
	cmp	r1, r2
	beq.n	.Lweak
	adds	r3, #4
	cmp	r3, #32
	bne.n	.Lweak_next
	b.n	.Lnot_weak
.Lweak:
	movs	r0, #1
	pop	{r4, r5, r6, pc}
.Lnot_weak:
	movs	r0, #0
	pop	{r4, r5, r6, pc}
	nop
.Lweak_keys_address:
	.word	des_weak_keys

/* whether every byte of the key has odd parity */
	.global	sceDesCheckKeyParity
	.type	sceDesCheckKeyParity, %function
	.thumb_func
sceDesCheckKeyParity:
	push	{r3, r4, r5, lr}
	mov	r5, r1
	mov	r4, r0
	bl	sceDesSetKeyParity
	cmp	r1, r5
	it	eq
	cmpeq	r0, r4
	ite	ne
	movne	r0, #0
	moveq	r0, #1
	pop	{r3, r4, r5, pc}

/* the block (r2 low, r3 high) encrypted with the key schedule r0 */
	.global	sceDesEncryptBlock
	.type	sceDesEncryptBlock, %function
	.thumb_func
sceDesEncryptBlock:
	push	{r3, r4, r5, r6, r7, lr}
	mov	r1, r3
	mov	r4, r0
	add.w	r7, r0, #128
	mov	r0, r2
	bl	desInitialPermutation
	mov	r6, r1
	mov	r5, r0
.Lencrypt_rounds:
	ldmia.w	r4, {r0, r1}
	eor.w	r1, r1, r5, ror #29
	eor.w	r0, r0, r5, ror #1
	bl	desRoundFunction
	eors	r6, r0
	ldrd	r0, r1, [r4, #8]
	adds	r4, #16
	eor.w	r0, r0, r6, ror #1
	eor.w	r1, r1, r6, ror #29
	bl	desRoundFunction
	cmp	r4, r7
	eor.w	r5, r5, r0
	bne.n	.Lencrypt_rounds
	mov	r0, r6
	mov	r1, r5
	bl	desFinalPermutation
	pop	{r3, r4, r5, r6, r7, pc}

/* the block decrypted: the schedule taken from its end */
	.global	sceDesDecryptBlock
	.type	sceDesDecryptBlock, %function
	.thumb_func
sceDesDecryptBlock:
	push	{r3, r4, r5, r6, r7, lr}
	mov	r1, r3
	mov	r7, r0
	add.w	r4, r0, #128
	mov	r0, r2
	bl	desInitialPermutation
	mov	r6, r1
	mov	r5, r0
.Ldecrypt_rounds:
	ldmdb	r4, {r0, r1}
	eor.w	r1, r1, r5, ror #29
	eor.w	r0, r0, r5, ror #1
	bl	desRoundFunction
	eors	r6, r0
	ldrd	r0, r1, [r4, #-16]
	subs	r4, #16
	eor.w	r0, r0, r6, ror #1
	eor.w	r1, r1, r6, ror #29
	bl	desRoundFunction
	cmp	r4, r7
	eor.w	r5, r5, r0
	bne.n	.Ldecrypt_rounds
	mov	r0, r6
	mov	r1, r5
	bl	desFinalPermutation
	pop	{r3, r4, r5, r6, r7, pc}

/* the initial permutation of r0, r1 */
	.type	desInitialPermutation, %function
	.thumb_func
desInitialPermutation:
	eor.w	r2, r0, r1, lsr #4
	and.w	r2, r2, #0xf0f0f0f
	eors	r0, r2
	eor.w	r1, r1, r2, lsl #4
	eor.w	r2, r0, r1, lsr #16
	movt	r2, #0
	eors	r0, r2
	eor.w	r1, r1, r2, lsl #16
	eor.w	r2, r1, r0, lsr #2
	and.w	r2, r2, #0x33333333
	eors	r1, r2
	eor.w	r0, r0, r2, lsl #2
	eor.w	r2, r1, r0, lsr #8
	and.w	r2, r2, #0xff00ff
	eors	r1, r2
	eor.w	r0, r0, r2, lsl #8
	eor.w	r2, r0, r1, lsr #1
	and.w	r2, r2, #0x55555555
	eors	r0, r2
	eor.w	r1, r1, r2, lsl #1
	bx	lr

/* its inverse */
	.type	desFinalPermutation, %function
	.thumb_func
desFinalPermutation:
	eor.w	r2, r0, r1, lsr #1
	and.w	r2, r2, #0x55555555
	eors	r0, r2
	eor.w	r1, r1, r2, lsl #1
	eor.w	r2, r1, r0, lsr #8
	and.w	r2, r2, #0xff00ff
	eors	r1, r2
	eor.w	r0, r0, r2, lsl #8
	eor.w	r2, r1, r0, lsr #2
	and.w	r2, r2, #0x33333333
	eors	r1, r2
	eor.w	r0, r0, r2, lsl #2
	eor.w	r2, r0, r1, lsr #16
	movt	r2, #0
	eors	r0, r2
	eor.w	r1, r1, r2, lsl #16
	eor.w	r2, r0, r1, lsr #4
	and.w	r2, r2, #0xf0f0f0f
	eors	r0, r2
	eor.w	r1, r1, r2, lsl #4
	bx	lr

/* the cipher function: r0 and r1 the halves with the key, the eight S-boxes in one table */
	.type	desRoundFunction, %function
	.thumb_func
desRoundFunction:
	and.w	r3, r1, #252
	and.w	r2, r0, #252
	stmdb	sp!, {r4, r5, r6, r7, r8, lr}
	movw	r4, #:lower16:des_sbox
	movt	r4, #:upper16:des_sbox
	ldr	r3, [r4, r3]
	ldr	r2, [r4, r2]
	ubfx	r6, r0, #10, #6
	ubfx	r8, r0, #26, #6
	ubfx	r7, r1, #10, #6
	ubfx	lr, r1, #26, #6
	ubfx	r12, r0, #18, #6
	ubfx	r5, r1, #18, #6
	ldr.w	r6, [r4, r6, lsl #2]
	ldr.w	r8, [r4, r8, lsl #2]
	ldr.w	r7, [r4, r7, lsl #2]
	ldr.w	lr, [r4, lr, lsl #2]
	eor.w	r6, r6, r8
	ldr.w	r12, [r4, r12, lsl #2]
	ldr.w	r5, [r4, r5, lsl #2]
	ldmdb	r4, {r0, r1, r4}
	eor.w	r7, r7, lr
	eor.w	r2, r2, r12
	eor.w	r3, r3, r5
	and.w	r6, r6, r0
	and.w	r7, r7, r0
	and.w	r2, r2, r0
	and.w	r0, r0, r3
	eor.w	r8, r8, r6
	eor.w	lr, lr, r7
	eor.w	r12, r12, r2
	eor.w	r0, r0, r5
	bic.w	r8, r8, r1
	and.w	lr, lr, r1
	bic.w	r12, r12, r1
	and.w	r0, r0, r1
	add	r8, lr
	add	r0, r12
	bic.w	r8, r8, r4
	and.w	r0, r0, r4
	add	r0, r8
	ldmia.w	sp!, {r4, r5, r6, r7, r8, pc}

/* the schedule r0 (32 words) made of the key (r2 low, r3 high); returns 0 */
	.global	sceDesSetKey
	.type	sceDesSetKey, %function
	.thumb_func
sceDesSetKey:
	push	{r4, r5, r6, r7, lr}
	movs	r1, #7
	movw	r7, #0x0408
	movt	r7, #0x0102
.Lgather:
	lsrs	r3, r3, #1
	lsrs	r2, r2, #1
	and.w	r12, r3, #0x1010101
	and.w	r6, r2, #0x1010101
	add.w	r6, r6, r12, lsl #4
	muls	r6, r7
	lsls	r4, r4, #8
	add.w	r4, r4, r5, lsr #24
	lsls	r5, r5, #8
	add.w	r5, r5, r6, lsr #24
	subs	r1, #1
	bne.n	.Lgather
	lsls	r4, r4, #8
	add.w	r4, r4, r5, lsr #28
	rev	r4, r4
	movw	r6, #:lower16:des_key_select
	movt	r6, #:upper16:des_key_select
	ldr.w	lr, [r6, #48]
.Lsubkey:
	and.w	r1, lr, #3
	bfi	r4, r4, #28, #4
	bfi	r5, r5, #28, #4
	lsrs	r4, r1
	lsrs	r5, r1
	movs	r7, #46
.Lselect:
	ldrh	r1, [r6, r7]
	lsrs.w	r12, r5, r1
	adcs	r3, r3
	lsrs	r1, r1, #8
	lsrs.w	r12, r4, r1
	adcs	r2, r2
	subs	r7, #2
	bge.n	.Lselect
	lsls	r1, r3, #8
	bfi	r1, r3, #12, #12
	lsrs	r7, r2, #12
	bfi	r1, r7, #4, #12
	bfi	r3, r3, #4, #6
	lsls	r3, r3, #14
	bfi	r3, r7, #10, #6
	lsrs	r7, r2, #6
	bfi	r3, r2, #2, #6
	bfi	r1, r7, #2, #6
	movs.w	lr, lr, lsr #2
	stmia	r0!, {r1, r3}
	bne.n	.Lsubkey
	movs	r0, #0
	pop	{r4, r5, r6, r7, pc}

/* the key with odd parity in every byte */
	.global	sceDesSetKeyParity
	.type	sceDesSetKeyParity, %function
	.thumb_func
sceDesSetKeyParity:
	vmov	d16, r0, r1
	vmov.i8	d17, #1
	vcnt.8	d18, d16
	vbic	d17, d17, d18
	veor	d16, d17, d16
	vmov	r0, r1, d16
	bx	lr

	.section .rodata.des_weak, "a", %progbits
	.balign	4
/* the weak keys, the low half of each half */
des_weak_keys:
	.word	0x01010101, 0x1f1f0e0e, 0x01fe01fe, 0x1fe00ef1
	.word	0x01e001f1, 0x1ffe0efe, 0x1f010e01, 0x011f010e

	.section .rodata.des, "a", %progbits
	.balign	64
/* the bits of the key's halves each subkey takes, from 1, the last first; then the two bits of
   shift of every round, the first round's lowest */
des_key_select:
	.byte	2, 4, 13, 1, 20, 8, 27, 22
	.byte	7, 14, 16, 18, 8, 25, 26, 6
	.byte	4, 28, 12, 11, 19, 21, 23, 16
	.byte	10, 20, 21, 5, 6, 17, 15, 23
	.byte	28, 12, 3, 2, 5, 27, 1, 19
	.byte	24, 9, 11, 3, 17, 24, 14, 13
	.word	0x6aa9aaa5
/* which bits of the table's words the S-boxes' outputs are in */
	.word	0x3b362ca9, 0xd86a7878, 0x8e531d65
des_sbox:
	.word	0xd8d8dbbc, 0xd73559c1, 0x8306f441, 0x3dabeafe
	.word	0x1cec9542, 0x8a408efb, 0xf079253f, 0xcf34d510
	.word	0x721726b5, 0x4cfef21c, 0x4deadaa6, 0xf2471ac9
	.word	0xeda34bcf, 0x338fa826, 0x16d508d1, 0xe048253f
	.word	0x8f0a4602, 0x28bc163d, 0x7cd56b19, 0x8240bf20
	.word	0x6223abc1, 0x37d7e0a8, 0xaf9fd4bc, 0x59bb1bcf
	.word	0xb77c897e, 0xe0810592, 0x00a1344b, 0x3f7ae567
	.word	0x091474bc, 0x4d697b47, 0xf36abb62, 0x949644d0
	.word	0x1647a960, 0xa5dac69a, 0x587b189e, 0x83e8bd45
	.word	0xf2a1e679, 0x4fbf0121, 0x67986989, 0x30465aa9
	.word	0x49b899c3, 0x7241e064, 0xbf458774, 0xcd9e619a
	.word	0xbe5e56bc, 0x982035db, 0x81b27643, 0x7f358e66
	.word	0xa5e4f7df, 0xda2fe8e3, 0xa79a8421, 0x7fb513be
	.word	0x89de041e, 0xc8017b16, 0x78659b73, 0xa7f8a65d
	.word	0x8c0f7aa2, 0x05b21fcd, 0x72d26b8c, 0x84455c30
	.word	0x5221a967, 0x724e8634, 0x4d2d549c, 0x38dbf9cb

/* the library's name and version */
	.section .rodata.des_version, "a", %progbits
	.balign	4
	.global	sceDesVersion
sceDesVersion:
	.ascii	"Lib-PSP2libdes      ...."
