/* Streaming Thumb DEFLATE decoder (0x8113c92c..0x8113ce74).
 * Variant of deflate.S that refills input halfwords through a callback
 * when the cursor r8 reaches the current buffer end r11.
 */
	.syntax unified
	.cpu cortex-a9
	.thumb
	.text
	.p2align 2

	.macro load_halfword
	cmp r8, r11
	bne 1f
	bl .LstreamRefill
	b 2f
1:
	ldr.w r9, [r8], #2
2:
	.endm

	.macro refill
	ble 3f
	subs r6, #0x10
	load_halfword
3:
	.endm

	.global sceDeflateDecompressStream
	.type sceDeflateDecompressStream, %function
	.thumb_func
sceDeflateDecompressStream:
	push.w {r0, r3-r11, lr}
	subw sp, sp, #0x4e4
	adds r5, r0, r1
	mov r4, r0
	ldr.w r11, [sp, #0x510]
	cmp.w r11, #0
	beq.w .LinvalidCtx
	ldr.w r3, [r11]
	cmp r3, #0x10
	bne.w .LinvalidCtx
	ldr.w r11, [r11, #4]
	subs.w r11, r11, #2
	eor.w r9, r11, r2
	movs.w r6, #0xffffffff
	ands.w r9, r9, #1
	beq .LalignedStart
	ldrb.w r9, [r2], #1
	movs.w r9, r9, lsl #16
	movs r6, #0xfffffff7

.LalignedStart:
	subs.w r8, r2, #2
	load_halfword

.Lblock:
	ror.w r3, r9, r6
	adds r6, #3
	refill
	str.w r3, [sp, #0x4e0]
	ubfx.w r3, r3, #0x12, #2
	mov r0, sp
	subs r2, r3, #2
	bne.w .LotherBlock
	add r3, sp, #0x1a0

.LclearCounts:
	strd.w r2, r2, [r0], #8
	cmp r0, r3
	bne .LclearCounts
	ror.w r7, r9, r6
	adds r6, #0xe
	refill
	ubfx.w r1, r7, #0x1b, #4
	adds r1, #4
	movw r3, #:lower16:_sceDeflateLengthOrder
	movt r3, #:upper16:_sceDeflateLengthOrder
	adds r1, r1, r3
	mov.w r12, #0x80000000

.LreadCodeLengths:
	ror.w r2, r9, r6
	adds r6, #3
	refill
	ldrb.w r0, [r3], #1
	ubfx.w r2, r2, #0x11, #3
	cmp r3, r1
	ldr.w lr, [sp, r2, lsl #2]
	lsr.w r0, r12, r0
	orr.w r0, lr, r0
	str.w r0, [sp, r2, lsl #2]
	blt .LreadCodeLengths
	mov r0, sp
	bl _sceDeflateMakeHuffmanTableLength
	ubfx.w r3, r7, #0x11, #5
	ubfx.w r7, r7, #0x16, #5
	cmp r0, #0
	it ls
	cmpls r3, #0x1d
	it ls
	cmpls r7, #0x1d
	bhi .LbadLengths
	addw r12, r3, #0x101
	add r2, sp, #0x7c
	add r12, r2
	mov.w r3, #0x80000000
	add.w r10, sp, #0x294

.LliteralLengths:
	ror.w r1, r9, r6
	ubfx.w r1, r1, #0x11, #7
	ldrsb.w r1, [r10, r1]
	and.w r0, r1, #7
	adds r6, r6, r0
	refill
	asrs r1, r1, #3
	bmi .LrepeatLength
	strb.w r1, [r2], #1
	mov r3, r1
	beq .LcheckLiteralCount
	adds r1, #0xf
	ldr.w r0, [sp, r1, lsl #2]
	adds r0, #1
	str.w r0, [sp, r1, lsl #2]

.LcheckLiteralCount:
	subs.w r0, r2, r12
	bmi .LliteralLengths
	mov.w r1, #0x80000000
	lsrs r1, r0
	cbz r0, .LstartDistances
	subs r7, r7, r0
	cbz r3, .LstartDistances
	lsls r2, r1, #1
	negs r2, r2
	str.w r2, [sp, r3, lsl #2]
	adds r3, #0xf
	ldr.w r2, [sp, r3, lsl #2]
	subs r2, r2, r0
	str.w r2, [sp, r3, lsl #2]

.LstartDistances:
	adds r7, #1
	ble .LbuildCodes

.LdistanceLengths:
	ror.w r2, r9, r6
	ubfx.w r2, r2, #0x11, #7
	ldrsb.w r2, [r10, r2]
	and.w r0, r2, #7
	adds r6, r6, r0
	refill
	asrs r2, r2, #3
	bmi .LrepeatDistance
	ldr.w r0, [sp, r2, lsl #2]
	orrs r0, r1
	mov r3, r2
	movs r2, #1

.LsaveDistanceMask:
	str.w r0, [sp, r3, lsl #2]

.LadvanceDistances:
	subs r7, r7, r2
	ble .LbuildCodes
	lsrs r1, r2
	b .LdistanceLengths

.LbadLengths:
	b .Linvalid

.LrepeatLength:
	adds r1, #0x10
	cbnz r1, .LzeroRun
	ror.w r1, r9, r6
	adds r6, #2
	ubfx.w r1, r1, #0x11, #2
	adds r1, #3
	cbz r3, .LskipLengths
	adds.w r0, r3, #0xf
	bmi .LbadLengths
	ldr.w lr, [sp, r0, lsl #2]
	add lr, r1
	str.w lr, [sp, r0, lsl #2]

.LfillLengths:
	subs r1, #1
	strb.w r3, [r2], #1
	bne .LfillLengths
	b .LcheckLiteralCount

.LzeroRun:
	adds.w r2, r2, r1, lsl #1
	subs r2, #3
	adds r6, r6, r1
	ror.w r3, r9, r6
	lsls r3, r3, #0xf
	rsb.w r1, r1, #0x20
	lsrs.w r1, r3, r1
	movs r3, #0

.LskipLengths:
	adds r2, r2, r1
	b .LcheckLiteralCount

.LrepeatDistance:
	adds r2, #0x10
	cbnz r2, .LskipDistances
	ror.w r2, r9, r6
	adds r6, #2
	ubfx.w r2, r2, #0x11, #2
	ldr.w r0, [sp, r3, lsl #2]
	adds r2, #3
	lsr.w r12, r1, r2
	rsb.w r12, r12, r1
	orr.w r0, r0, r12, lsl #1
	b .LsaveDistanceMask

.LskipDistances:
	adds r6, r6, r2
	ror.w r3, r9, r6
	lsls r3, r3, #0xf
	rsb.w r0, r2, #0x20
	lsrs r3, r0
	adds.w r2, r3, r2, lsl #1
	subs r2, #3
	movs r3, #0
	b .LadvanceDistances

.LbuildCodes:
	bne .LbadLengths
	cmp r6, #0
	refill
	mov r0, sp
	bl _sceDeflateMakeHuffmanTable
	cmp r0, #0
	blt .LbadLengths

.LbuildPrefixTable:
	addw lr, sp, #0x4ce
	movs r3, #0
	add r2, sp, #0x294

.LnextPrefix:
	ldrh.w r12, [r2], #2
	mov.w r1, #0x100
	asrs r1, r0
	orr.w r12, r12, r0, lsl #12

.LfillPrefix:
	rbit.w r7, r3
	adds.w r3, r3, #0x1000000
	subs r1, #1
	strh.w r12, [sp, r7, lsl #1]
	bne .LfillPrefix
	lsrs r1, r3, #0x11
	beq .LstartDecode
	add.w r12, lr, r0, lsl #1

.LcheckCodeLimit:
	ldrh.w r7, [r12], #2
	cmp r1, r7
	bcc .LnextPrefix
	adds r0, #1
	cmp r0, #8
	bls .LcheckCodeLimit
	add r1, sp, #0x278
	rsb.w r0, r0, #0x22

.LnextLongCode:
	ldr.w r12, [r1], #4
	subs r0, #1

.LcheckLongCode:
	cmp r3, r12
	bcs .LnextLongCode
	rbit.w r2, r3
	strh.w r0, [sp, r2, lsl #1]
	adds.w r3, r3, #0x1000000
	bcc .LcheckLongCode

.LstartDecode:
	ldr.w r10, [sp, #0x4e4]
	add.w r12, sp, #0x200
	b .Ldecode

.LlongCode:
	rbit.w r0, r1
	add r1, sp, #0x2d8
	sub.w r1, r1, r3, lsl #2
	lsls r0, r0, #0x11

.LsearchCode:
	ldr.w r2, [r1], #4
	subs r3, #1
	cmp r0, r2
	bcs .LsearchCode
	sxth r1, r2
	rsb.w r2, r3, #0x20
	lsrs r0, r3
	subs r0, r0, r1
	ldrh.w r3, [sp, r0, lsl #1]
	cmp.w r3, #0x800
	bge .Llength

.Lliteral:
	cmp r4, r5
	beq.w .Loverflow
	adds r6, r6, r2
	refill
	strb.w r3, [r4], #1

.Ldecode:
	ror.w r1, r9, r6
	ubfx.w r3, r1, #0x11, #8
	ldrh.w r3, [sp, r3, lsl #1]
	asrs r2, r3, #0xc
	beq .LlongCode
	bcc .Lliteral

.Llength:
	adds r6, r6, r2
	refill
	ubfx.w r2, r3, #3, #8
	ands.w r3, r3, #7
	beq .Ldistance
	cmp r2, r3
	ble.w .LendCode
	adds r6, r6, r3
	ror.w r1, r9, r6
	refill
	lsls r1, r1, #0xf
	rsb.w r3, r3, #0x20
	lsrs r1, r3
	adds r2, r2, r1

.Ldistance:
	ldr r1, [sp, #0x274]
	ror.w r3, r9, r6
	rbit.w r3, r3
	lsls r3, r3, #0x11
	ldrd.w lr, r7, [sp, #0x26c]
	cmp r3, r1
	bcc .LdistanceSymbol
	cmp r3, lr
	bcc .LselectDistance
	ldrd.w lr, r7, [sp, #0x264]
	adds r1, #2
	cmp r3, lr
	bcc .LselectDistance
	ldrd.w lr, r7, [sp, #0x25c]
	adds r1, #2
	cmp r3, lr
	bcc .LselectDistance
	ldrd.w lr, r7, [sp, #0x254]
	adds r1, #2
	cmp r3, lr
	bcc .LselectDistance
	ldrd.w lr, r7, [sp, #0x24c]
	adds r1, #2
	cmp r3, lr
	bcc .LselectDistance
	ldrd.w lr, r7, [sp, #0x244]
	adds r1, #2
	cmp r3, lr
	bcc .LselectDistance
	ldrd.w lr, r7, [sp, #0x23c]
	adds r1, #2

.LselectDistance:
	cmp r3, r7
	adc.w r1, r1, #1
	it cs
	movcs r7, lr
	sub.w r3, r3, r7, lsl #17

.LdistanceSymbol:
	and.w r1, r1, #0xf
	adds r6, r6, r1
	rsb.w r1, r1, #0x20
	lsr.w r3, r3, r1
	ldrsh.w r3, [r12, r3, lsl #1]
	refill
	cmp r3, #3
	ble .LshortDistance
	clz.w r1, r3
	adds r6, #0x1e
	subs r6, r6, r1
	ror.w r7, r9, r6
	refill
	lsls r7, r7, #0xf
	lsrs r7, r1
	adds.w r3, r3, r7, lsr #2

.LcopyMatch:
	adds r2, #3
	adds r1, r2, r4
	subs r1, r5, r1
	bcc .Loverflow
	subs r0, r4, r3
	cmp r0, r10
	bls .Linvalid
	subs r0, #1
	cmp r3, #2
	bls .LcopyBytes
	cmp r1, #2
	bls .LcopyBytes

.LcopyWords:
	subs r2, #4
	ldr.w r3, [r0], #4
	str.w r3, [r4], #4
	bgt .LcopyWords
	subs r4, r5, r1
	b .Ldecode

.LcopyBytes:
	subs r2, #1
	ldrb.w r3, [r0], #1
	strb.w r3, [r4], #1
	bne .LcopyBytes
	b .Ldecode

.LinvalidCtx:
	movw r0, #0x104
	b .Lerror

.LshortDistance:
	bls .LcopyMatch

.Linvalid:
	movw r0, #0x100
	b .Lerror

.Loverflow:
	movw r0, #0x101

.Lerror:
	movt r0, #0x8056
	b .Lreturn

.LotherBlock:
	bcs .Linvalid
	cbz r3, .LstoredBlock
	bl _sceDeflateMakeHuffmanFixcode
	b .LbuildPrefixTable

.LstoredBlock:
	adds r6, #8
	bics.w r6, r6, #7
	refill
	ror.w r3, r9, r6
	load_halfword
	ror.w r1, r9, r6
	load_halfword
	eors r1, r3
	asrs r1, r1, #0x10
	adds r1, #1
	bne .Linvalid
	lsrs r3, r3, #0x10
	cbz r3, .LstoredEnd
	adds r2, r4, r3
	cmp r2, r5
	bhi .Loverflow

.LstoredByte:
	ror.w r1, r9, r6
	adds r6, #8
	refill
	lsrs r1, r1, #0x10
	strb.w r1, [r4], #1
	cmp r2, r4
	bne .LstoredByte

.LstoredEnd:
	subs r6, #1
	b .LendBlock

.LendCode:
	bne .Linvalid

.LendBlock:
	ldr.w r3, [sp, #0x4e0]
	lsls r3, r3, #0xe
	bpl.w .Lblock
	ldr.w r3, [sp, #0x4e8]
	ldr.w r0, [sp, #0x4e4]
	subs r0, r4, r0
	cbz r3, .Lreturn
	adds r6, #8
	add.w r6, r8, r6, asr #3
	str r6, [r3]

.Lreturn:
	addw sp, sp, #0x4ec
	pop.w {r4-r11, pc}

	.size sceDeflateDecompressStream, .-sceDeflateDecompressStream

	.global sceDeflateStreamRefill
	.type sceDeflateStreamRefill, %function
	.thumb_func
sceDeflateStreamRefill:
.LstreamRefill:
	push.w {r0-r3, r12, lr}
	ldr.w r0, [sp, #0x528]
	ldr.w r11, [r0, #0xc]
	ldr.w r1, [sp, #0x4fc]
	subs r1, r4, r1
	blx r11
	movs.w r8, r0
	beq .LrefillError
	ldr.w r11, [sp, #0x528]
	ldr.w r11, [r11, #4]
	subs.w lr, r8, r11
	beq .LrefillError
	ands.w lr, lr, #1
	bne .LrefillError
	sub.w r11, r11, #2
	ldrh.w lr, [r8]
	bfi.w r9, lr, #0, #0x10
	mov.w r9, r9, ror #16
	pop.w {r0-r3, r12, pc}

.LrefillError:
	add sp, sp, #0x18
	movw r0, #0x103
	b .Lerror
	.size sceDeflateStreamRefill, .-sceDeflateStreamRefill
	.balign 4, 0
