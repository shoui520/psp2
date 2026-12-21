/* Hand-written ARM/NEON Edge Animation blending and decoding kernels.
 * Derived verbatim from Sony's ARM-mode routines in pd0:app/NPXS10007/eboot.bin.
 */
	.syntax unified
	.cpu cortex-a9
	.fpu neon
	.arm
	.text
	.p2align 2

/* 0x810bcb50: replace-blend 4 joints per iteration */
	.global wpCharaBlendJointsReplace
	.type wpCharaBlendJointsReplace, %function
wpCharaBlendJointsReplace:
	push {r4-r8, r10-r12, lr}
	vpush {d8-d15}
	ldr r4, [sp, #0x64]
	ldr r5, [sp, #0x68]
	ldr r6, [sp, #0x6c]
	ldr r7, [sp, #0x70]
	cmp r7, #0
	add r7, r7, #3
	mov r7, r7, lsr #2
	beq .Lblend_joints_rep_done
	cmp r6, #0
	movne r6, #0xffffffff
	vdup.32 q15, r6
	cmp r3, #0
	mov r8, #0
	moveq r3, r1
	moveq r8, #0xff
	cmp r5, #0
	mov r10, #0
	moveq r5, r1
	moveq r10, #0xff
	vdup.32 q13, r8
	vdup.32 q14, r10
.Lblend_joints_rep_loop:
	ldrb r8, [r3]
	ldrb r10, [r3, #1]
	ldrb r11, [r3, #2]
	ldrb r12, [r3, #3]
	add r3, r3, #4
	vmov d22, r8, r10
	vmov d23, r11, r12
	ldrb r8, [r5]
	ldrb r10, [r5, #1]
	ldrb r11, [r5, #2]
	ldrb r12, [r5, #3]
	add r5, r5, #4
	vmov d24, r8, r10
	vmov d25, r11, r12
	vbic q11, q11, q13
	vbic q12, q12, q14
	vorr q11, q11, q13
	vorr q12, q12, q14
	vtst.32 q9, q11, q11
	vtst.32 q10, q12, q12
	vorn q8, q15, q9
	vand q8, q8, q10
	vbit q11, q12, q8
	vmov r8, r10, d22
	vmov r11, r12, d23
	vldm r2!, {d0-d5}
	vldm r4!, {d6-d11}
	vdup.32 q7, d16[0]
	vbit q0, q3, q7
	vbit q1, q4, q7
	vbit q2, q5, q7
	vstm r0!, {d0-d5}
	vldm r2!, {d0-d5}
	vldm r4!, {d6-d11}
	vdup.32 q7, d16[1]
	vbit q0, q3, q7
	vbit q1, q4, q7
	vbit q2, q5, q7
	vstm r0!, {d0-d5}
	vldm r2!, {d0-d5}
	vldm r4!, {d6-d11}
	vdup.32 q7, d17[0]
	vbit q0, q3, q7
	vbit q1, q4, q7
	vbit q2, q5, q7
	vstm r0!, {d0-d5}
	vldm r2!, {d0-d5}
	vldm r4!, {d6-d11}
	vdup.32 q7, d17[1]
	vbit q0, q3, q7
	vbit q1, q4, q7
	vbit q2, q5, q7
	vstm r0!, {d0-d5}
	subs r7, r7, #1
	strb r8, [r1]
	strb r10, [r1, #1]
	strb r11, [r1, #2]
	strb r12, [r1, #3]
	add r1, r1, #4
	bne .Lblend_joints_rep_loop
.Lblend_joints_rep_done:
	vpop {d8-d15}
	pop {r4-r8, r10-r12, lr}
	bx lr
	.size wpCharaBlendJointsReplace, . - wpCharaBlendJointsReplace

/* 0x810bd5a0: replace-blend 4 user channels per iteration */
	.p2align 2
	.global wpCharaBlendFieldsReplace
	.type wpCharaBlendFieldsReplace, %function
wpCharaBlendFieldsReplace:
	push {r4-r8, r10-r12, lr}
	vpush {d8-d15}
	ldr r4, [sp, #0x64]
	ldr r5, [sp, #0x68]
	ldr r6, [sp, #0x6c]
	ldr r7, [sp, #0x70]
	cmp r7, #0
	add r7, r7, #3
	mov r7, r7, lsr #2
	beq .Lblend_fields_rep_done
	cmp r6, #0
	movne r6, #0xffffffff
	vdup.32 q15, r6
	cmp r3, #0
	mov r8, #0
	moveq r3, r1
	moveq r8, #0xff
	cmp r5, #0
	mov r10, #0
	moveq r5, r1
	moveq r10, #0xff
	vdup.32 q13, r8
	vdup.32 q14, r10
.Lblend_fields_rep_loop:
	ldrb r8, [r3]
	ldrb r10, [r3, #1]
	ldrb r11, [r3, #2]
	ldrb r12, [r3, #3]
	add r3, r3, #4
	vmov d22, r8, r10
	vmov d23, r11, r12
	ldrb r8, [r5]
	ldrb r10, [r5, #1]
	ldrb r11, [r5, #2]
	ldrb r12, [r5, #3]
	add r5, r5, #4
	vmov d24, r8, r10
	vmov d25, r11, r12
	vbic q11, q11, q13
	vbic q12, q12, q14
	vorr q11, q11, q13
	vorr q12, q12, q14
	vtst.32 q9, q11, q11
	vtst.32 q10, q12, q12
	vorn q8, q15, q9
	vand q8, q8, q10
	vbit q11, q12, q8
	vmov r8, r10, d22
	vmov r11, r12, d23
	vldm r2!, {d0-d1}
	vldm r4!, {d2-d3}
	vbit q0, q1, q8
	vstm r0!, {d0-d1}
	subs r7, r7, #1
	strb r8, [r1]
	strb r10, [r1, #1]
	strb r11, [r1, #2]
	strb r12, [r1, #3]
	add r1, r1, #4
	bne .Lblend_fields_rep_loop
.Lblend_fields_rep_done:
	vpop {d8-d15}
	pop {r4-r8, r10-r12, lr}
	bx lr
	.size wpCharaBlendFieldsReplace, . - wpCharaBlendFieldsReplace

/* 0x810bddcc: 3-way weighted joint accumulation (2 joints per iteration) */
	.p2align 2
	.global wpCharaBlendJoints3Way
	.type wpCharaBlendJoints3Way, %function
wpCharaBlendJoints3Way:
	push {r4-r8, r10-r12, lr}
	add r4, sp, #0x24
	vpush {d8-d15}
	vmov r12, lr, d0
	ldm r4, {r4-r8, r10, r11}
	cmp r11, #0
	add r11, r11, #1
	mov r11, r11, lsr #1
	beq .Lblend_joints_3way_done
	cmp r10, #0
	movne r10, #0xffffffff
	movne r12, #0
	vdup.32 d31, r10
	vmov d0, r12, lr
	cmp r4, #0
	mov r10, #0
	moveq r4, r0
	moveq r10, #0xff
	cmp r6, #0
	mov r12, #0
	moveq r6, r0
	moveq r12, #0xff
	cmp r8, #0
	mov lr, #0
	moveq r8, r0
	moveq lr, #0xff
	vdup.32 d28, r10
	vdup.32 d29, r12
	vdup.32 d30, lr
.Lblend_joints_3way_loop:
	ldrb r12, [r4]
	ldrb lr, [r4, #1]
	add r4, r4, #2
	vmov d2, r12, lr
	ldrb r12, [r6]
	ldrb lr, [r6, #1]
	add r6, r6, #2
	vmov d3, r12, lr
	ldrb r12, [r8]
	ldrb lr, [r8, #1]
	add r8, r8, #2
	vmov d4, r12, lr
	vbic d2, d2, d28
	vbic d3, d3, d29
	vbic d4, d4, d30
	vorr d2, d2, d28
	vorr d3, d3, d29
	vorr d4, d4, d30
	vpush {d28-d31}
	vtst.32 d5, d2, d2
	vtst.32 d6, d3, d3
	vtst.32 d7, d4, d4
	vcvt.f32.u32 d24, d2
	vcvt.f32.u32 d25, d3
	vcvt.f32.u32 d26, d4
	cmp r1, #0
	vmov.i32 d29, #0
	beq 1f
	vldm r1, {d29}
1:
	cmp r2, #0
	vmov.i32 d30, #0
	beq 2f
	vldm r2, {d30}
2:
	vmul.f32 d2, d24, d0[0]
	vmul.f32 d3, d25, d0[1]
	vmul.f32 d4, d26, d1[0]
	vand d27, d29, d31
	vand d28, d30, d31
	vand d29, d29, d31
	vand d30, d30, d31
	vmla.f32 d27, d24, d2
	vadd.f32 d28, d28, d2
	add r10, r3, #0x30
	add r12, r5, #0x30
	add lr, r7, #0x30
	vldm r3!, {d8-d9}
	vldm r10!, {d14-d15}
	vldm r5!, {d10-d11}
	vldm r12!, {d16-d17}
	vldm r7!, {d12-d13}
	vldm lr!, {d18-d19}
	vmla.f32 d27, d25, d3
	vadd.f32 d28, d28, d3
	vtrn.32 d8, d14
	vtrn.32 d9, d15
	vtrn.32 d10, d16
	vtrn.32 d11, d17
	vtrn.32 d12, d18
	vtrn.32 d13, d19
	vand d8, d8, d5
	vand d9, d9, d5
	vmla.f32 d27, d26, d4
	vadd.f32 d28, d28, d4
	vand d10, d10, d6
	vand d11, d11, d6
	vand d12, d12, d7
	vand d13, d13, d7
	vand d14, d14, d5
	vand d15, d15, d5
	vand d16, d16, d6
	vand d17, d17, d6
	vand d18, d18, d7
	vand d19, d19, d7
	cmp r1, #0
	beq 3f
	vstm r1!, {d27}
3:
	cmp r2, #0
	beq 4f
	vstm r2!, {d28}
4:
	vand d20, d8, d31
	vand d26, d14, d31
	vand d21, d9, d31
	vand d27, d15, d31
	vmax.f32 d28, d2, d30
	vcgt.f32 d22, d2, d30
	vcgt.f32 d23, d2, d30
	vcgt.f32 d24, d2, d30
	vcgt.f32 d25, d2, d30
	vcgt.f32 d29, d3, d28
	vmax.f32 d28, d3, d28
	vbsl d22, d8, d20
	vbsl d23, d14, d26
	vbsl d24, d9, d21
	vbsl d25, d15, d27
	vcgt.f32 d28, d4, d28
	vbit d22, d10, d29
	vbit d23, d16, d29
	vbit d24, d11, d29
	vbit d25, d17, d29
	vbit d22, d12, d28
	vbit d23, d18, d28
	vbit d24, d13, d28
	vbit d25, d19, d28
	vmul.f32 d28, d8, d22
	vmul.f32 d29, d10, d22
	vmul.f32 d30, d12, d22
	vmul.f32 d22, d20, d22
	vmla.f32 d28, d14, d23
	vmla.f32 d29, d16, d23
	vmla.f32 d30, d18, d23
	vmla.f32 d22, d26, d23
	vmla.f32 d28, d9, d24
	vmla.f32 d29, d11, d24
	vmla.f32 d30, d13, d24
	vmla.f32 d22, d21, d24
	vmla.f32 d28, d15, d25
	vmla.f32 d29, d17, d25
	vmla.f32 d30, d19, d25
	vmla.f32 d22, d27, d25
	vshr.u32 d28, d28, #0x1f
	vshr.u32 d29, d29, #0x1f
	vshr.u32 d30, d30, #0x1f
	vshr.u32 d22, d22, #0x1f
	vshl.i32 d28, d28, #0x1f
	vshl.i32 d29, d29, #0x1f
	vshl.i32 d30, d30, #0x1f
	vshl.i32 d22, d22, #0x1f
	veor d8, d8, d28
	veor d14, d14, d28
	veor d9, d9, d28
	veor d15, d15, d28
	veor d20, d20, d22
	veor d26, d26, d22
	veor d21, d21, d22
	veor d27, d27, d22
	vmla.f32 d20, d8, d2
	vmla.f32 d26, d14, d2
	vmla.f32 d21, d9, d2
	vmla.f32 d27, d15, d2
	veor d10, d10, d29
	veor d16, d16, d29
	veor d11, d11, d29
	veor d17, d17, d29
	veor d12, d12, d30
	veor d18, d18, d30
	veor d13, d13, d30
	veor d19, d19, d30
	vmla.f32 d20, d10, d3
	vmla.f32 d26, d16, d3
	vmla.f32 d21, d11, d3
	vmla.f32 d27, d17, d3
	vldm r3!, {d8-d11}
	vldm r10!, {d14-d17}
	vtrn.32 d8, d14
	vtrn.32 d9, d15
	vtrn.32 d10, d16
	vtrn.32 d11, d17
	vmla.f32 d20, d12, d4
	vmla.f32 d26, d18, d4
	vmla.f32 d21, d13, d4
	vmla.f32 d27, d19, d4
	vand d8, d8, d5
	vand d14, d14, d5
	vand d9, d9, d5
	vand d10, d10, d5
	vand d16, d16, d5
	vand d11, d11, d5
	vand d22, d8, d31
	vand d28, d14, d31
	vand d23, d9, d31
	vmov.f32 d29, #1.0
	vand d24, d10, d31
	vand d30, d16, d31
	vand d25, d11, d31
	vmov.f32 d31, #1.0
	vmla.f32 d22, d8, d2
	vmla.f32 d28, d14, d2
	vmla.f32 d23, d9, d2
	vmla.f32 d24, d10, d2
	vmla.f32 d30, d16, d2
	vmla.f32 d25, d11, d2
	vldm r5!, {d8-d11}
	vldm r12!, {d14-d17}
	vtrn.32 d8, d14
	vtrn.32 d9, d15
	vtrn.32 d10, d16
	vtrn.32 d11, d17
	vand d8, d8, d6
	vand d14, d14, d6
	vand d9, d9, d6
	vand d10, d10, d6
	vand d16, d16, d6
	vand d11, d11, d6
	vmla.f32 d22, d8, d3
	vmla.f32 d28, d14, d3
	vmla.f32 d23, d9, d3
	vmla.f32 d24, d10, d3
	vmla.f32 d30, d16, d3
	vmla.f32 d25, d11, d3
	vldm r7!, {d8-d11}
	vldm lr!, {d14-d17}
	vtrn.32 d8, d14
	vtrn.32 d9, d15
	vtrn.32 d10, d16
	vtrn.32 d11, d17
	vand d8, d8, d7
	vand d14, d14, d7
	vand d9, d9, d7
	vand d10, d10, d7
	vand d16, d16, d7
	vand d11, d11, d7
	vmla.f32 d22, d8, d4
	vmla.f32 d28, d14, d4
	vmla.f32 d23, d9, d4
	vmla.f32 d24, d10, d4
	vmla.f32 d30, d16, d4
	vmla.f32 d25, d11, d4
	mov r3, r10
	mov r5, r12
	mov r7, lr
	subs r11, r11, #1
	vtrn.32 d20, d26
	vtrn.32 d21, d27
	vtrn.32 d22, d28
	vtrn.32 d23, d29
	vtrn.32 d24, d30
	vtrn.32 d25, d31
	vstm r0!, {d20-d31}
	vpop {d28-d31}
	bne .Lblend_joints_3way_loop
.Lblend_joints_3way_done:
	vpop {d8-d15}
	pop {r4-r8, r10-r12, lr}
	bx lr
	.size wpCharaBlendJoints3Way, . - wpCharaBlendJoints3Way

/* 0x810be1e4: 3-way weighted user-channel accumulation (4 channels per iteration) */
	.p2align 2
	.global wpCharaBlendFields3Way
	.type wpCharaBlendFields3Way, %function
wpCharaBlendFields3Way:
	push {r4-r8, r10-r12, lr}
	add r4, sp, #0x24
	vpush {d8-d15}
	vmov r12, lr, d0
	ldm r4, {r4-r8, r10, r11}
	cmp r11, #0
	add r11, r11, #3
	mov r11, r11, lsr #2
	beq .Lblend_fields_3way_done
	cmp r10, #0
	movne r10, #0xffffffff
	movne r12, #0
	vdup.32 q15, r10
	vmov d0, r12, lr
	cmp r1, #0
	mov r10, #0xffffffff
	moveq r1, r0
	moveq r10, #0
	cmp r2, #0
	mov r12, #0xffffffff
	moveq r2, r0
	moveq r12, #0
	vdup.32 q13, r10
	vdup.32 q14, r12
	vand q13, q13, q15
	vand q14, q14, q15
	cmp r4, #0
	mov r10, #0
	moveq r4, r0
	moveq r10, #0xff
	cmp r6, #0
	mov r12, #0
	moveq r6, r0
	moveq r12, #0xff
	cmp r8, #0
	mov lr, #0
	moveq r8, r0
	moveq lr, #0xff
	vdup.32 q10, r10
	vdup.32 q11, r12
	vdup.32 q12, lr
.Lblend_fields_3way_loop:
	ldrb r12, [r4]
	ldrb lr, [r4, #1]
	vmov d2, r12, lr
	ldrb r12, [r4, #2]
	ldrb lr, [r4, #3]
	vmov d3, r12, lr
	add r4, r4, #4
	ldrb r12, [r6]
	ldrb lr, [r6, #1]
	vmov d4, r12, lr
	ldrb r12, [r6, #2]
	ldrb lr, [r6, #3]
	vmov d5, r12, lr
	add r6, r6, #4
	ldrb r12, [r8]
	ldrb lr, [r8, #1]
	vmov d6, r12, lr
	ldrb r12, [r8, #2]
	ldrb lr, [r8, #3]
	vmov d7, r12, lr
	add r8, r8, #4
	vbic q1, q1, q10
	vbic q2, q2, q11
	vbic q3, q3, q12
	vorr q1, q1, q10
	vorr q2, q2, q11
	vorr q3, q3, q12
	vpush {d20-d25}
	vtst.32 q4, q1, q1
	vtst.32 q5, q2, q2
	vtst.32 q6, q3, q3
	vcvt.f32.u32 q1, q1
	vcvt.f32.u32 q2, q2
	vcvt.f32.u32 q3, q3
	vldm r3!, {d14-d15}
	vldm r5!, {d16-d17}
	vldm r7!, {d18-d19}
	vand q4, q4, q7
	vand q5, q5, q8
	vand q6, q6, q9
	vmul.f32 q7, q1, d0[0]
	vmul.f32 q8, q2, d0[1]
	vmul.f32 q9, q3, d1[0]
	vldm r1, {d20-d21}
	vldm r2, {d22-d23}
	vand q10, q10, q13
	vand q11, q11, q14
	vand q12, q4, q15
	vmla.f32 q10, q1, q7
	vadd.f32 q11, q11, q7
	vmla.f32 q12, q4, q7
	vmla.f32 q10, q2, q8
	vadd.f32 q11, q11, q8
	vmla.f32 q12, q5, q8
	vmla.f32 q10, q3, q9
	vadd.f32 q11, q11, q9
	vmla.f32 q12, q6, q9
	subs r11, r11, #1
	vstm r1!, {d20-d21}
	vstm r2!, {d22-d23}
	vstm r0!, {d24-d25}
	vpop {d20-d25}
	bne .Lblend_fields_3way_loop
.Lblend_fields_3way_done:
	vpop {d8-d15}
	pop {r4-r8, r10-r12, lr}
	bx lr
	.size wpCharaBlendFields3Way, . - wpCharaBlendFields3Way

/* 0x810be390: normalize accumulated joints (2 joints per iteration) */
	.p2align 2
	.global wpCharaFinalizeJoints
	.type wpCharaFinalizeJoints, %function
wpCharaFinalizeJoints:
	push {r4-r7}
	vpush {d8-d15}
	ldr r4, [sp, #0x50]
	ldr r5, [sp, #0x54]
	cmp r5, #0
	add r5, r5, #1
	mov r5, r5, lsr #1
	beq .Lfinalize_joints_done
	vldr d27, .Lfinalize_joints_eps
	vmov.f32 d26, #1.0
	vmov.f32 d25, #0.5
	vmov.i32 d24, #0xff
	vmov.i32 d23, #0
	mov r6, #0xffffffff
	cmp r3, #0
	moveq r6, #0
	moveq r3, r0
	mov r7, #0xffffffff
	cmp r4, #0
	moveq r7, #0
	moveq r4, r0
	vdup.32 d30, r6
	vdup.32 d31, r7
	vbic d28, d26, d30
	vbic d29, d26, d31
.Lfinalize_joints_loop:
	vldm r2!, {d0-d11}
	vldm r3!, {d12}
	vldm r4!, {d13}
	vand d12, d12, d30
	vand d13, d13, d31
	vorr d12, d12, d28
	vorr d13, d13, d29
	vtrn.32 d0, d6
	vtrn.32 d1, d7
	vtrn.32 d2, d8
	vtrn.32 d3, d9
	vtrn.32 d4, d10
	vtrn.32 d5, d11
	vrecpe.f32 d14, d13
	vacge.f32 d15, d27, d13
	vrecps.f32 d16, d14, d13
	vmul.f32 d14, d14, d16
	vrecps.f32 d16, d14, d13
	vmul.f32 d14, d14, d16
	vbic d14, d14, d15
	vmul.f32 d9, d0, d0
	vmla.f32 d9, d6, d6
	vmla.f32 d9, d1, d1
	vmla.f32 d9, d7, d7
	vrsqrte.f32 d11, d9
	vmul.f32 d18, d11, d11
	vrsqrts.f32 d18, d18, d9
	vmul.f32 d11, d11, d18
	vmul.f32 d18, d11, d11
	vrsqrts.f32 d18, d18, d9
	vmul.f32 d9, d11, d18
	vmul.f32 d12, d12, d14
	vmul.f32 d0, d0, d9
	vmul.f32 d6, d6, d9
	vmul.f32 d1, d1, d9
	vmul.f32 d7, d7, d9
	vmul.f32 d2, d2, d14
	vmul.f32 d8, d8, d14
	vmul.f32 d3, d3, d14
	vmul.f32 d4, d4, d14
	vmul.f32 d10, d10, d14
	vmul.f32 d5, d5, d14
	vbic d12, d12, d15
	vbic d0, d0, d15
	vbic d6, d6, d15
	vbic d1, d1, d15
	vbit d7, d26, d15
	vadd.f32 d12, d12, d25
	vbic d2, d2, d15
	vbic d8, d8, d15
	vbic d3, d3, d15
	vmov d9, d26
	vcvt.s32.f32 d12, d12
	vbit d4, d26, d15
	vbit d10, d26, d15
	vbit d5, d26, d15
	vmov d11, d26
	vmax.s32 d12, d12, d23
	vmin.s32 d12, d12, d24
	vmov r6, r7, d12
	vtrn.32 d0, d6
	vtrn.32 d1, d7
	vtrn.32 d2, d8
	vtrn.32 d3, d9
	vtrn.32 d4, d10
	vtrn.32 d5, d11
	subs r5, r5, #1
	vstm r0!, {d0-d11}
	strb r6, [r1]
	strb r7, [r1, #1]
	add r1, r1, #2
	bne .Lfinalize_joints_loop
.Lfinalize_joints_done:
	vpop {d8-d15}
	pop {r4-r7}
	bx lr
	.p2align 3
.Lfinalize_joints_eps:
	.word 0x3727c5ac, 0x3727c5ac
	.size wpCharaFinalizeJoints, . - wpCharaFinalizeJoints

/* 0x810be530: normalize accumulated user channels (4 channels per iteration) */
	.p2align 2
	.global wpCharaFinalizeFields
	.type wpCharaFinalizeFields, %function
wpCharaFinalizeFields:
	push {r4-r8, r10-r12, lr}
	vpush {d8-d15}
	ldr r4, [sp, #0x64]
	ldr r5, [sp, #0x68]
	ldr r6, [sp, #0x6c]
	cmp r6, #0
	add r6, r6, #3
	mov r6, r6, lsr #2
	beq .Lfinalize_fields_done
	vldr d22, .Lfinalize_fields_eps
	vldr d23, .Lfinalize_fields_eps
	vmov.f32 q10, #1.0
	vmov.f32 q9, #0.5
	vmov.i32 q8, #0xff
	vmov.i32 q7, #0
	mov r7, #0xffffffff
	cmp r3, #0
	moveq r7, #0
	moveq r3, r0
	mov r8, #0xffffffff
	cmp r4, #0
	moveq r8, #0
	moveq r4, r0
	vdup.32 q14, r7
	vdup.32 q15, r8
	vbic q12, q10, q14
	vbic q13, q10, q15
	cmp r5, #0
	mov r12, #0xffffffff
	moveq r5, r1
	moveq r12, #0
.Lfinalize_fields_loop:
	vldm r2!, {d0-d1}
	vldm r3!, {d2-d3}
	vldm r4!, {d4-d5}
	vand q1, q1, q14
	vand q2, q2, q15
	vorr q1, q1, q12
	vorr q2, q2, q13
	vacge.f32 q4, q11, q2
	vrecpe.f32 q5, q2
	vrecps.f32 q6, q5, q2
	vmul.f32 q5, q5, q6
	vrecps.f32 q6, q5, q2
	vmul.f32 q5, q5, q6
	vbic q5, q5, q4
	ldrb r7, [r5]
	ldrb r8, [r5, #1]
	ldrb r10, [r5, #2]
	ldrb r11, [r5, #3]
	vdup.32 q6, r12
	addeq r5, r5, #4
	vmov d6, r7, r8
	vmov d7, r10, r11
	vand q3, q3, q6
	vmul.f32 q0, q0, q5
	vmul.f32 q1, q1, q5
	vbic q0, q0, q4
	vbic q1, q1, q4
	vadd.f32 q1, q1, q9
	vcvt.s32.f32 q1, q1
	vmax.s32 q1, q1, q7
	vmin.s32 q1, q1, q8
	vmov.i32 q6, #1
	vmax.f32 q2, q0, q7
	vtst.32 q3, q3, q6
	vmin.f32 q2, q2, q10
	vbit q0, q2, q3
	subs r6, r6, #1
	vmov r7, r8, d2
	vmov r10, r11, d3
	vstm r0!, {d0-d1}
	strb r7, [r1]
	strb r8, [r1, #1]
	strb r10, [r1, #2]
	strb r11, [r1, #3]
	add r1, r1, #4
	bne .Lfinalize_fields_loop
.Lfinalize_fields_done:
	vpop {d8-d15}
	pop {r4-r8, r10-r12, lr}
	bx lr
	.p2align 3
.Lfinalize_fields_eps:
	.word 0x3727c5ac, 0x3727c5ac
	.size wpCharaFinalizeFields, . - wpCharaFinalizeFields

/* 0x810c21c0: decode constant scalar channels */
	.p2align 2
	.global _Z24wpAnimDecodeConstScalarsjPKjPKtPh
	.type _Z24wpAnimDecodeConstScalarsjPKjPKtPh, %function
_Z24wpAnimDecodeConstScalarsjPKjPKtPh:
	cmp r0, #0
	push {r4, r5}
	beq .Ldecode_const_scalars_done
.Ldecode_const_scalars_loop:
	ldrh r4, [r2], #2
	ldr r5, [r1], #4
	subs r0, r0, #1
	str r5, [r3, r4, lsl #2]
	bne .Ldecode_const_scalars_loop
.Ldecode_const_scalars_done:
	pop {r4, r5}
	bx lr
	.size _Z24wpAnimDecodeConstScalarsjPKjPKtPh, . - _Z24wpAnimDecodeConstScalarsjPKjPKtPh

/* 0x810bccb0..0x810bd098: _Z18wpCharaBlendJointsjjjjjjjf */
	.p2align 2
	.global _Z18wpCharaBlendJointsjjjjjjjf
	.type _Z18wpCharaBlendJointsjjjjjjjf, %function
_Z18wpCharaBlendJointsjjjjjjjf:
	push {r4, r5, r6}
	ldr r6, [sp, #0x14]
	ldr r5, [sp, #0x10]
	ldr r4, [sp, #0xc]
	cmp r6, #0
	add r6, r6, #1
	lsr r6, r6, #1
	beq .L_810bd030
	push {r7, r8, sl, fp}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	cmp r3, #0
	mov sl, #0
	moveq r3, r1
	moveq sl, #0xff
	cmp r5, #0
	mov fp, #0
	moveq r5, r1
	moveq fp, #0xff
.L_810bccf8:
	ldrb r7, [r3]
	ldrb r8, [r3, #1]
	add r3, r3, #2
	bic r7, r7, sl
	bic r8, r8, sl
	orr r7, r7, sl
	orr r8, r8, sl
	vmov d2, r7, r8
	ldrb r7, [r5]
	ldrb r8, [r5, #1]
	add r5, r5, #2
	bic r7, r7, fp
	bic r8, r8, fp
	orr r7, r7, fp
	orr r8, r8, fp
	vmov d3, r7, r8
	vldr d1, .Lpool_810bd040
	vtst.32 d30, d2, d2
	vtst.32 d31, d3, d3
	vcvt.f32.u32 d4, d2
	vcvt.f32.u32 d5, d3
	vand d29, d30, d31
	vmul.f32 d4, d4, d1[0]
	vmul.f32 d5, d5, d1[0]
	vmax.f32 d6, d4, d5
	vrecpe.f32 d7, d6
	vrecps.f32 d8, d7, d6
	vmul.f32 d7, d7, d8
	vrecps.f32 d8, d7, d6
	vmul.f32 d6, d7, d8
	vbic d30, d30, d29
	vbic d31, d31, d29
	vorr d27, d5, d5
	vcgt.f32 d25, d5, d4
	vmla.f32 d27, d4, d0[0]
	vmul.f32 d26, d5, d0[0]
	vsub.f32 d27, d27, d4
	vbsl d25, d27, d26
	vmul.f32 d28, d25, d6
	vmov.i32 d26, #0xff
	vmov.i32 d27, #0
	vmls.f32 d4, d4, d28
	vmla.f32 d4, d5, d28
	vmul.f32 d4, d4, d1[1]
	vcvt.u32.f32 d4, d4
	vmin.u32 d4, d4, d26
	vmax.u32 d4, d4, d27
	vand d4, d4, d29
	vbit d4, d2, d30
	vbit d4, d3, d31
	vmov r7, r8, d4
	vldmia r2!, {d2, d3, d4, d5, d6, d7, d8, d9, d10, d11, d12, d13}
	vldmia r4!, {d14, d15, d16, d17, d18, d19, d20, d21, d22, d23, d24, d25}
	vtrn.32 d2, d8
	vtrn.32 d3, d9
	vtrn.32 d4, d10
	vtrn.32 d5, d11
	vtrn.32 d6, d12
	vtrn.32 d7, d13
	vtrn.32 d14, d20
	vtrn.32 d15, d21
	vtrn.32 d16, d22
	vtrn.32 d17, d23
	vtrn.32 d18, d24
	vtrn.32 d19, d25
	strb r7, [r1]
	strb r8, [r1, #1]
	add r1, r1, #2
	vorr d11, d4, d4
	vorr d13, d10, d10
	vorr d23, d5, d5
	vorr d25, d6, d6
	vorr d26, d12, d12
	vorr d27, d7, d7
	vmls.f32 d11, d11, d28
	vmls.f32 d13, d13, d28
	vmls.f32 d23, d23, d28
	vmls.f32 d25, d25, d28
	vmls.f32 d26, d26, d28
	vmls.f32 d27, d27, d28
	vmla.f32 d11, d16, d28
	vmla.f32 d13, d22, d28
	vmla.f32 d23, d17, d28
	vmla.f32 d25, d18, d28
	vmla.f32 d26, d24, d28
	vmla.f32 d27, d19, d28
	vbit d4, d11, d29
	vbit d10, d13, d29
	vbit d5, d23, d29
	vmov.f32 d11, #1.0
	vbit d6, d25, d29
	vbit d12, d26, d29
	vbit d7, d27, d29
	vmov.f32 d13, #1.0
	vbit d4, d16, d31
	vbit d10, d22, d31
	vbit d5, d17, d31
	vbit d6, d18, d31
	vbit d12, d24, d31
	vbit d7, d19, d31
	vtrn.32 d4, d10
	vtrn.32 d5, d11
	vtrn.32 d6, d12
	vtrn.32 d7, d13
	add r7, r0, #0x10
	add r8, r0, #0x40
	vstmia r7, {d4, d5, d6, d7}
	vstmia r8, {d10, d11, d12, d13}
	vmul.f32 d27, d2, d14
	vmla.f32 d27, d8, d20
	vmla.f32 d27, d3, d15
	vmla.f32 d27, d9, d21
	vshr.u32 d26, d27, #0x1f
	vshl.i32 d26, d26, #0x1f
	vabs.f32 d27, d27
	add r7, pc, #0x184
	vldmia r7, {d4, d5, d6, d7}
	vmul.f32 d7, d7, d27
	vmls.f32 d6, d7, d27
	vmls.f32 d5, d6, d27
	vmls.f32 d4, d5, d27
	vmov.f32 d10, #1.0
	vsub.f32 d10, d10, d27
	vrsqrte.f32 d11, d10
	vmul.f32 d12, d11, d11
	vrsqrts.f32 d12, d12, d10
	vmul.f32 d11, d11, d12
	vmul.f32 d12, d11, d11
	vrsqrts.f32 d12, d12, d10
	vmul.f32 d10, d11, d12
	vmls.f32 d10, d10, d27
	vmul.f32 d25, d10, d4
	add r7, pc, #0x160
	vldmia r7, {d4, d5, d6, d7}
	vldmia r7, {d10, d11, d12, d13}
	vldmia r7, {d16, d17, d18, d19}
	vmul.f32 d22, d25, d25
	vmul.f32 d23, d25, d28
	vmul.f32 d23, d23, d23
	vorr d24, d25, d25
	vmls.f32 d24, d24, d28
	vmul.f32 d1, d24, d24
	vmla.f32 d6, d7, d22
	vmla.f32 d12, d13, d23
	vmla.f32 d18, d19, d1
	vmov.f32 d7, #1.0
	vmov.f32 d13, #1.0
	vmov.f32 d19, #1.0
	vmla.f32 d5, d6, d22
	vmla.f32 d11, d12, d23
	vmla.f32 d17, d18, d1
	vmla.f32 d4, d5, d22
	vmla.f32 d10, d11, d23
	vmla.f32 d16, d17, d1
	vmla.f32 d7, d4, d22
	vmla.f32 d13, d10, d23
	vmla.f32 d19, d16, d1
	vmul.f32 d23, d25, d28
	vmul.f32 d4, d7, d25
	vmul.f32 d10, d13, d23
	vmul.f32 d16, d19, d24
	vrecpe.f32 d22, d4
	vrecps.f32 d23, d22, d4
	vmul.f32 d22, d22, d23
	vrecps.f32 d23, d22, d4
	vmul.f32 d22, d22, d23
	vldr d24, .Lpool_810bd048
	vldr d25, .Lpool_810bd048
	vmul.f32 d16, d16, d22
	vmul.f32 d10, d10, d22
	vcgt.f32 d24, d27, d24
	vcgt.f32 d25, d27, d25
	vmov.f32 d1, #1.0
	vsub.f32 d1, d1, d28
	vbsl d24, d1, d16
	vbsl d25, d28, d10
	veor d16, d14, d26
	veor d22, d20, d26
	veor d17, d15, d26
	veor d23, d21, d26
	vmul.f32 d4, d2, d24
	vmul.f32 d10, d8, d24
	vmul.f32 d5, d3, d24
	vmul.f32 d11, d9, d24
	vmla.f32 d4, d16, d25
	vmla.f32 d10, d22, d25
	vmla.f32 d5, d17, d25
	vmla.f32 d11, d23, d25
	vbit d2, d4, d29
	vbit d8, d10, d29
	vbit d3, d5, d29
	vbit d9, d11, d29
	vbit d2, d14, d31
	vbit d8, d20, d31
	vbit d3, d15, d31
	vbit d9, d21, d31
	vtrn.32 d2, d8
	vtrn.32 d3, d9
	subs r6, r6, #1
	add r7, r0, #0x30
	vstmia r0, {d2, d3}
	vstmia r7, {d8, d9}
	add r0, r0, #0x60
	bne .L_810bccf8
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r7, r8, sl, fp}
.L_810bd030:
	pop {r4, r5, r6}
	bx lr
	.word 0xe320f000
	.word 0xe320f000
.Lpool_810bd040:
	.word 0x3b808081
	.word 0x437f0000
.Lpool_810bd048:
	.word 0x3f7fbe77
	.word 0x3f7fbe77
	.word 0x3fc90fda
	.word 0x3fc90fda
	.word 0x3e5bbfca
	.word 0x3e5bbfca
	.word 0x3db63a9e
	.word 0x3db63a9e
	.word 0x3d4d8392
	.word 0x3d4d8392
	.word 0xbe2aaaab
	.word 0xbe2aaaab
	.word 0x3c088887
	.word 0x3c088887
	.word 0xb9500c03
	.word 0xb9500c03
	.word 0x3638b94f
	.word 0x3638b94f
	.word 0x3b808081
	.word 0x3b808081
	.size _Z18wpCharaBlendJointsjjjjjjjf, . - _Z18wpCharaBlendJointsjjjjjjjf
	.p2align 3
.Lpool_810bd090:
	.word 0x3b808081, 0x3b808081

/* 0x810bd098..0x810bd5a0: _Z24wpCharaBlendJointsMaskedjjjjjjijf */
	.p2align 2
	.global _Z24wpCharaBlendJointsMaskedjjjjjjijf
	.type _Z24wpCharaBlendJointsMaskedjjjjjjijf, %function
_Z24wpCharaBlendJointsMaskedjjjjjjijf:
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	ldr r6, [sp, #0x70]
	ldr lr, [sp, #0x6c]
	ldr r5, [sp, #0x68]
	ldr r4, [sp, #0x64]
	cmp r6, #0
	add r6, r6, #1
	lsr r6, r6, #1
	beq .L_810bd544
	vldr d1, .Lpool_810bd090
	vmul.f32 d0, d1, d0[0]
	cmp r3, #0
	mov sl, #0
	moveq r3, r1
	moveq sl, #0xff
	cmp r5, #0
	mov fp, #0
	moveq r5, r1
	moveq fp, #0xff
	vdup.32 d30, sl
	vdup.32 d31, fp
	vmov r7, r8, d0
	cmp lr, #0x11
	mov r8, #0x3f800000
	mov ip, #0
	orreq r8, r8, #0x80000000
	mvneq ip, #0
	cmp lr, #0x10
	mov lr, #0
	mvneq lr, #0
	orr lr, lr, ip
	vmov d0, r7, r8
.L_810bd11c:
	ldrb sl, [r3]
	ldrb fp, [r3, #1]
	add r3, r3, #2
	vmov d1, sl, fp
	ldrb sl, [r5]
	ldrb fp, [r5, #1]
	add r5, r5, #2
	vmov d2, sl, fp
	vbic d1, d1, d30
	vbic d2, d2, d31
	vorr d1, d1, d30
	vorr d2, d2, d31
	vcvt.f32.u32 d3, d2
	vtst.32 d28, d1, d1
	vtst.32 d29, d2, d2
	vmul.f32 d4, d3, d0[0]
	vand d23, d28, d29
	vmov.f32 d26, #1.0
	vdup.32 d27, lr
	vbsl d27, d26, d4
	vadd.i32 d4, d1, d2
	vmov.i32 d5, #0xff
	vdup.32 d26, lr
	vdup.32 d24, ip
	vand d26, d29, d26
	vbic d25, d28, d24
	vbic d26, d26, d24
	vbic d25, d25, d23
	vbic d26, d26, d23
	vorr d28, d23, d23
	vmin.u32 d4, d4, d5
	vand d4, d4, d23
	vbit d4, d1, d25
	vbit d4, d2, d26
	vmov sl, fp, d4
	vldmia r2!, {d1, d2, d3, d4, d5, d6, d7, d8, d9, d10, d11, d12}
	vldmia r4!, {d13, d14, d15, d16, d17, d18, d19, d20, d21, d22, d23, d24}
	vtrn.32 d1, d7
	vtrn.32 d2, d8
	vtrn.32 d3, d9
	vtrn.32 d4, d10
	vtrn.32 d5, d11
	vtrn.32 d6, d12
	strb sl, [r1]
	strb fp, [r1, #1]
	add r1, r1, #2
	vtrn.32 d13, d19
	vtrn.32 d14, d20
	vtrn.32 d15, d21
	vtrn.32 d16, d22
	vtrn.32 d17, d23
	vtrn.32 d18, d24
	vpush {d1, d2}
	vpush {d7, d8}
	vpush {d13, d14}
	vpush {d19, d20}
	vorr d8, d3, d3
	vorr d10, d9, d9
	vorr d12, d4, d4
	vmla.f32 d8, d15, d0[1]
	vmla.f32 d10, d21, d0[1]
	vmla.f32 d12, d16, d0[1]
	vorr d1, d3, d3
	vorr d7, d9, d9
	vorr d2, d4, d4
	vmls.f32 d1, d1, d27
	vmls.f32 d7, d7, d27
	vmls.f32 d2, d2, d27
	vmla.f32 d1, d8, d27
	vmla.f32 d7, d10, d27
	vmla.f32 d2, d12, d27
	vrecpe.f32 d13, d17
	vrecpe.f32 d19, d23
	vrecpe.f32 d14, d18
	vrecps.f32 d20, d13, d17
	vrecps.f32 d22, d19, d23
	vrecps.f32 d24, d14, d18
	vmul.f32 d13, d13, d20
	vmul.f32 d19, d19, d22
	vmul.f32 d14, d14, d24
	vrecps.f32 d20, d13, d17
	vrecps.f32 d22, d19, d23
	vrecps.f32 d24, d14, d18
	vmul.f32 d13, d13, d20
	vmul.f32 d19, d19, d22
	vmul.f32 d14, d14, d24
	vdup.32 d20, ip
	vdup.32 d22, ip
	vdup.32 d24, ip
	vbsl d20, d13, d17
	vbsl d22, d19, d23
	vbsl d24, d14, d18
	vmul.f32 d20, d5, d20
	vmul.f32 d22, d11, d22
	vmul.f32 d24, d6, d24
	vorr d13, d5, d5
	vorr d19, d11, d11
	vorr d14, d6, d6
	vmls.f32 d13, d13, d27
	vmls.f32 d19, d19, d27
	vmls.f32 d14, d14, d27
	vmla.f32 d13, d20, d27
	vmla.f32 d19, d22, d27
	vmla.f32 d14, d24, d27
	vbit d3, d1, d28
	vbit d9, d7, d28
	vbit d4, d2, d28
	vmov.f32 d10, #1.0
	vbit d5, d13, d28
	vbit d11, d19, d28
	vbit d6, d14, d28
	vmov.f32 d12, #1.0
	vbit d3, d15, d26
	vbit d9, d21, d26
	vbit d4, d16, d26
	vbit d5, d17, d26
	vbit d11, d23, d26
	vbit d6, d18, d26
	vtrn.32 d3, d9
	vtrn.32 d4, d10
	vtrn.32 d5, d11
	vtrn.32 d6, d12
	add sl, r0, #0x10
	add fp, r0, #0x40
	vstmia sl, {d3, d4, d5, d6}
	vstmia fp, {d9, d10, d11, d12}
	vpop {d7, d8}
	vpop {d5, d6}
	vpop {d3, d4}
	vpop {d1, d2}
	vmul.f32 d5, d5, d0[1]
	vmul.f32 d7, d7, d0[1]
	vmul.f32 d6, d6, d0[1]
	vdup.32 d9, ip
	vdup.32 d11, ip
	vdup.32 d10, ip
	vdup.32 d12, ip
	vdup.32 d13, ip
	vdup.32 d15, ip
	vdup.32 d14, ip
	vdup.32 d16, ip
	vbsl d9, d1, d5
	vbsl d11, d3, d7
	vbsl d10, d2, d6
	vbsl d12, d4, d8
	vbsl d13, d5, d1
	vbsl d15, d7, d3
	vbsl d14, d6, d2
	vbsl d16, d8, d4
	vmul.f32 d17, d9, d16
	vmul.f32 d19, d11, d16
	vmul.f32 d18, d10, d16
	vmul.f32 d20, d12, d16
	vmla.f32 d17, d12, d13
	vmls.f32 d19, d10, d13
	vmla.f32 d18, d11, d13
	vmls.f32 d20, d9, d13
	vmla.f32 d17, d10, d15
	vmla.f32 d19, d12, d15
	vmls.f32 d18, d9, d15
	vmls.f32 d20, d11, d15
	vmls.f32 d17, d11, d14
	vmla.f32 d19, d9, d14
	vmla.f32 d18, d12, d14
	vmls.f32 d20, d10, d14
	vmul.f32 d23, d1, d17
	vmla.f32 d23, d3, d19
	vmla.f32 d23, d2, d18
	vmla.f32 d23, d4, d20
	vpush {d1, d2, d3, d4}
	vpush {d5, d6, d7, d8}
	vpush {d17, d18, d19, d20}
	vshr.u32 d22, d23, #0x1f
	vshl.i32 d22, d22, #0x1f
	vabs.f32 d23, d23
	add sl, pc, #0x178
	vldmia sl, {d1, d2, d3, d4}
	vmul.f32 d4, d4, d23
	vmls.f32 d3, d4, d23
	vmls.f32 d2, d3, d23
	vmls.f32 d1, d2, d23
	vmov.f32 d21, #1.0
	vsub.f32 d21, d21, d23
	vrsqrte.f32 d5, d21
	vmul.f32 d6, d5, d5
	vrsqrts.f32 d6, d6, d21
	vmul.f32 d5, d5, d6
	vmul.f32 d6, d5, d5
	vrsqrts.f32 d6, d6, d21
	vmul.f32 d21, d5, d6
	vmls.f32 d21, d21, d23
	vmul.f32 d21, d21, d1
	vldr d7, .Lpool_810bd550
	vcgt.f32 d23, d23, d7
	add sl, pc, #0x14c
	vldmia sl, {d1, d2, d3, d4}
	vldmia sl, {d6, d7, d8, d9}
	vldmia sl, {d11, d12, d13, d14}
	vmul.f32 d20, d21, d21
	vmul.f32 d19, d21, d27
	vmul.f32 d19, d19, d19
	vorr d18, d21, d21
	vmls.f32 d18, d18, d27
	vmul.f32 d18, d18, d18
	vmla.f32 d3, d4, d20
	vmla.f32 d8, d9, d19
	vmla.f32 d13, d14, d18
	vmla.f32 d2, d3, d20
	vmla.f32 d7, d8, d19
	vmla.f32 d12, d13, d18
	vmov.f32 d3, #1.0
	vmov.f32 d8, #1.0
	vmov.f32 d13, #1.0
	vmla.f32 d1, d2, d20
	vmla.f32 d6, d7, d19
	vmla.f32 d11, d12, d18
	vorr d2, d21, d21
	vmul.f32 d7, d21, d27
	vmls.f32 d21, d21, d27
	vmla.f32 d3, d1, d20
	vmla.f32 d8, d6, d19
	vmla.f32 d13, d11, d18
	vmul.f32 d1, d3, d2
	vmul.f32 d6, d8, d7
	vmul.f32 d11, d13, d21
	vrecpe.f32 d4, d1
	vrecps.f32 d5, d4, d1
	vmul.f32 d4, d4, d5
	vrecps.f32 d5, d4, d1
	vmul.f32 d4, d4, d5
	vmul.f32 d7, d11, d4
	vmul.f32 d8, d6, d4
	vorr d1, d23, d23
	vorr d2, d23, d23
	vmov.f32 d4, #1.0
	vsub.f32 d4, d4, d27
	vbsl d1, d4, d7
	vbsl d2, d27, d8
	veor d1, d1, d22
	vpop {d11, d12, d13, d14}
	vpop {d7, d8, d9, d10}
	vpop {d3, d4, d5, d6}
	vmul.f32 d15, d3, d1
	vmul.f32 d17, d5, d1
	vmul.f32 d16, d4, d1
	vmul.f32 d18, d6, d1
	vmla.f32 d15, d11, d2
	vmla.f32 d17, d13, d2
	vmla.f32 d16, d12, d2
	vmla.f32 d18, d14, d2
	vbit d3, d15, d28
	vbit d5, d17, d28
	vbit d4, d16, d28
	vbit d6, d18, d28
	vbit d3, d7, d26
	vbit d5, d9, d26
	vbit d4, d8, d26
	vbit d6, d10, d26
	vtrn.32 d3, d5
	vtrn.32 d4, d6
	subs r6, r6, #1
	add fp, r0, #0x30
	vstmia r0, {d3, d4}
	vstmia fp, {d5, d6}
	add r0, r0, #0x60
	bne .L_810bd11c
.L_810bd544:
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	bx lr
.Lpool_810bd550:
	.word 0x3f7fbe77
	.word 0x3f7fbe77
	.word 0x3fc90fda
	.word 0x3fc90fda
	.word 0x3e5bbfca
	.word 0x3e5bbfca
	.word 0x3db63a9e
	.word 0x3db63a9e
	.word 0x3d4d8392
	.word 0x3d4d8392
	.word 0xbe2aaaab
	.word 0xbe2aaaab
	.word 0x3c088887
	.word 0x3c088887
	.word 0xb9500c03
	.word 0xb9500c03
	.word 0x3638b94f
	.word 0x3638b94f
	.word 0xe320f000
	.word 0xe320f000
	.size _Z24wpCharaBlendJointsMaskedjjjjjjijf, . - _Z24wpCharaBlendJointsMaskedjjjjjjijf

/* 0x810bd6a0..0x810bd860: _Z18wpCharaBlendFieldsjjjjjjPKvjf */
	.p2align 2
	.global _Z18wpCharaBlendFieldsjjjjjjPKvjf
	.type _Z18wpCharaBlendFieldsjjjjjjPKvjf, %function
_Z18wpCharaBlendFieldsjjjjjjPKvjf:
	push {r4, r5, r6, r7}
	ldr r7, [sp, #0x1c]
	ldr r6, [sp, #0x18]
	ldr r5, [sp, #0x14]
	ldr r4, [sp, #0x10]
	cmp r7, #0
	add r7, r7, #1
	lsr r7, r7, #1
	beq .L_810bd848
	push {r8, sl, fp}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	mov r8, #0xff
	mov sl, #0
	mov fp, #0
	cmp r6, #0
	moveq r6, r1
	moveq r8, #0
	cmp r3, #0
	moveq r3, r1
	moveq sl, #0xff
	cmp r5, #0
	moveq r5, r1
	moveq fp, #0xff
	vdup.32 d29, r8
	vdup.32 d30, sl
	vdup.32 d31, fp
	vldr d1, .Lpool_810bd850
.L_810bd70c:
	ldrb sl, [r3]
	ldrb fp, [r3, #1]
	add r3, r3, #2
	vmov d2, sl, fp
	ldrb sl, [r5]
	ldrb fp, [r5, #1]
	add r5, r5, #2
	vmov d3, sl, fp
	ldrb sl, [r6]
	ldrb fp, [r6, #1]
	add r6, r6, #2
	vmov d28, sl, fp
	vbic d2, d2, d30
	vbic d3, d3, d31
	vorr d2, d2, d30
	vorr d3, d3, d31
	vand d28, d28, d29
	vcvt.f32.u32 d4, d2
	vcvt.f32.u32 d5, d3
	vmul.f32 d4, d4, d1[0]
	vmul.f32 d5, d5, d1[0]
	vmax.f32 d6, d4, d5
	vrecpe.f32 d7, d6
	vrecps.f32 d8, d7, d6
	vmul.f32 d7, d7, d8
	vrecps.f32 d8, d7, d6
	vmul.f32 d6, d7, d8
	vorr d10, d5, d5
	vcgt.f32 d9, d5, d4
	vmla.f32 d10, d4, d0[0]
	vmul.f32 d11, d5, d0[0]
	vsub.f32 d10, d10, d4
	vbsl d9, d10, d11
	vmul.f32 d6, d6, d9
	vmov.i32 d27, #1
	vtst.32 d28, d28, d27
	vtst.32 d7, d2, d2
	vtst.32 d8, d3, d3
	vand d9, d7, d8
	vbic d7, d7, d9
	vbic d8, d8, d9
	vldmia r2!, {d10}
	vldmia r4!, {d11}
	vorr d12, d10, d10
	vorr d13, d4, d4
	vmls.f32 d12, d10, d6
	vmls.f32 d13, d4, d6
	vmla.f32 d12, d11, d6
	vmla.f32 d13, d5, d6
	vmul.f32 d13, d13, d1[1]
	vcvt.u32.f32 d13, d13
	vmov.i32 d14, #0xff
	vmov.i32 d15, #0
	vmin.u32 d13, d13, d14
	vmax.u32 d13, d13, d15
	vand d12, d12, d9
	vand d13, d13, d9
	vorr d14, d7, d7
	vorr d15, d7, d7
	vbsl d14, d10, d12
	vbsl d15, d2, d13
	vorr d16, d8, d8
	vorr d17, d8, d8
	vbsl d16, d11, d14
	vbsl d17, d3, d15
	vmov sl, fp, d17
	vmov.f32 d19, #1.0
	vmov.i32 d20, #0
	vmin.f32 d18, d16, d19
	vmax.f32 d18, d18, d20
	vbsl d28, d18, d16
	strb sl, [r1]
	strb fp, [r1, #1]
	add r1, r1, #2
	vstmia r0!, {d28}
	subs r7, r7, #1
	bne .L_810bd70c
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r8, sl, fp}
.L_810bd848:
	pop {r4, r5, r6, r7}
	bx lr
.Lpool_810bd850:
	.word 0x3b808081
	.word 0x437f0000
	.word 0xe320f000
	.word 0xe320f000
	.size _Z18wpCharaBlendFieldsjjjjjjPKvjf, . - _Z18wpCharaBlendFieldsjjjjjjPKvjf

/* 0x810bd860..0x810bda40: _Z24wpCharaBlendFieldsMaskedjjjjjjPKvijf */
	.p2align 2
	.global _Z24wpCharaBlendFieldsMaskedjjjjjjPKvijf
	.type _Z24wpCharaBlendFieldsMaskedjjjjjjPKvijf, %function
_Z24wpCharaBlendFieldsMaskedjjjjjjPKvijf:
	push {r4, r5, r6, r7, r8}
	ldr r8, [sp, #0x24]
	ldr r7, [sp, #0x20]
	ldr r6, [sp, #0x1c]
	ldr r5, [sp, #0x18]
	ldr r4, [sp, #0x14]
	cmp r8, #0
	add r8, r8, #1
	lsr r8, r8, #1
	beq .L_810bda20
	push {sl, fp, ip}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	cmp r6, #0
	mov sl, #0xff
	moveq r6, r1
	moveq sl, #0
	cmp r3, #0
	mov fp, #0
	moveq r3, r1
	moveq fp, #0xff
	cmp r5, #0
	mov ip, #0
	moveq r5, r1
	moveq ip, #0xff
	vdup.32 d29, sl
	vdup.32 d30, fp
	vdup.32 d31, ip
	vldr d1, .Lpool_810bda30
	vmul.f32 d1, d1, d0[0]
	mov sl, #0
	cmp r7, #0x11
	mvneq sl, #0
	mov fp, #0
	cmp r7, #0x10
	mvneq fp, #0
	orr fp, sl, fp
	vdup.32 d27, sl
	vdup.32 d28, fp
.L_810bd8f8:
	ldrb sl, [r3]
	ldrb fp, [r3, #1]
	add r3, r3, #2
	vmov d2, sl, fp
	ldrb sl, [r5]
	ldrb fp, [r5, #1]
	add r5, r5, #2
	vmov d3, sl, fp
	vbic d2, d2, d30
	vbic d3, d3, d31
	vorr d2, d2, d30
	vorr d3, d3, d31
	ldrb sl, [r6]
	ldrb fp, [r6, #1]
	add r6, r6, #2
	vmov d4, sl, fp
	vcvt.f32.u32 d5, d3
	vand d4, d4, d29
	vmul.f32 d5, d5, d1[0]
	vshl.i32 d6, d27, #0x1f
	vorr d7, d28, d28
	vmov.f32 d8, #1.0
	vbsl d7, d8, d5
	veor d6, d6, d7
	vmov.i32 d9, #1
	vmov.i32 d10, #2
	vtst.32 d7, d4, d9
	vtst.32 d8, d4, d10
	vtst.32 d9, d2, d2
	vtst.32 d10, d3, d3
	vand d11, d9, d10
	vldmia r2!, {d12}
	vldmia r4!, {d13}
	vcgt.f32 d14, d12, d13
	vcgt.f32 d15, d13, d12
	vbic d16, d9, d27
	vbic d16, d16, d11
	vand d17, d10, d28
	vbic d17, d17, d27
	vbic d17, d17, d11
	vand d18, d15, d27
	vbic d19, d14, d27
	vorr d18, d18, d19
	vand d19, d8, d11
	vbic d19, d19, d18
	vand d18, d18, d8
	vand d18, d18, d11
	vorr d18, d18, d16
	vorr d19, d19, d17
	vadd.i32 d21, d2, d3
	vmov.i32 d22, #0xff
	vorr d20, d12, d12
	vmin.u32 d21, d21, d22
	vmla.f32 d20, d13, d6
	vand d20, d20, d11
	vand d21, d21, d11
	vbsl d16, d2, d21
	vbsl d18, d12, d20
	vbsl d17, d3, d16
	vbsl d19, d13, d18
	vmov sl, fp, d17
	vmov.i32 d20, #0
	vmov.f32 d21, #1.0
	vmax.f32 d20, d19, d20
	vmin.f32 d20, d20, d21
	vbsl d7, d20, d19
	vstmia r0!, {d7}
	subs r8, r8, #1
	strb sl, [r1]
	strb fp, [r1, #1]
	add r1, r1, #2
	bne .L_810bd8f8
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {sl, fp, ip}
.L_810bda20:
	pop {r4, r5, r6, r7, r8}
	bx lr
	.word 0xe320f000
	.word 0xe320f000
.Lpool_810bda30:
	.word 0x3b808081
	.word 0x3b808081
	.word 0xe320f000
	.word 0xe320f000
	.size _Z24wpCharaBlendFieldsMaskedjjjjjjPKvijf, . - _Z24wpCharaBlendFieldsMaskedjjjjjjPKvijf

/* 0x810bda74..0x810bddcc: _Z23wpCharaEvalSkinMatricesPvjPfPti */
	.p2align 2
	.global _Z23wpCharaEvalSkinMatricesPvjPfPti
	.type _Z23wpCharaEvalSkinMatricesPvjPfPti, %function
_Z23wpCharaEvalSkinMatricesPvjPfPti:
	push {r4, r5, r6, r7, r8, sl, fp}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	ldr r4, [sp, #0x5c]
	cmp r4, #0
	add r4, r4, #1
	lsr r4, r4, #1
	beq .L_810bddc0
	vldmia r2, {d0, d1, d2, d3, d4, d5}
	vadd.f32 q2, q2, q2
	vext.32 q3, q0, q0, #1
	vorr d16, d0, d0
	vrev64.32 d17, d1
	vrev64.32 d7, d7
	vext.32 q8, q8, q8, #3
	vmov.f32 q9, #0.5
	vmul.f32 q11, q3, q0
	vmul.f32 q10, q3, d1[1]
	vmls.f32 q9, q3, q3
	vmls.f32 q11, q8, d1[1]
	vmla.f32 q10, q8, q0
	vmls.f32 q9, q8, q8
	vmov.i64 d24, #0xffffffff
	vmov.i64 d25, #0xffffffff
	vmov.i64 d26, #0xffffffff
	vmov.i64 d27, #0xffffffff
	vmov.i64 d28, #0xffffffff
	vmov.i64 d29, #0xffffffff
	vbsl d24, d18, d20
	vand d25, d25, d23
	vbsl d26, d22, d18
	vand d27, d27, d21
	vbsl d28, d20, d22
	vand d29, d29, d19
	vmul.f32 q12, q12, d4[0]
	vmul.f32 q13, q13, d4[1]
	vmul.f32 q14, q14, d5[0]
	vorr q15, q1, q1
	vpush {d24, d25, d26, d27, d28, d29, d30, d31}
.L_810bdb0c:
	ldrh r5, [r3]
	ldrh r7, [r3, #2]
	ldrh r6, [r3, #4]
	ldrh r8, [r3, #6]
	add r3, r3, #8
	add sl, r0, r5, lsl #6
	add fp, r0, r6, lsl #6
	add r5, r5, r5, lsl #1
	add r6, r6, r6, lsl #1
	vmov d31, r7, r8
	vshr.u32 d31, d31, #0xf
	vtst.32 d31, d31, d31
	add r5, r1, r5, lsl #4
	add r6, r1, r6, lsl #4
	ubfx r7, r7, #0, #0xf
	ubfx r8, r8, #0, #0xf
	vldmia r5, {d0, d1, d2, d3, d4, d5}
	vldmia r6, {d6, d7, d8, d9, d10, d11}
	mov r5, sl
	mov r6, fp
	cmp r7, #0x4000
	add sl, r0, r7, lsl #6
	add r7, r7, r7, lsl #1
	add r7, r1, r7, lsl #4
	movge sl, sp
	movge r7, r2
	cmp r8, #0x4000
	add fp, r0, r8, lsl #6
	add r8, r8, r8, lsl #1
	add r8, r1, r8, lsl #4
	movge fp, sp
	movge r8, r2
	vtrn.32 d0, d6
	vtrn.32 d1, d7
	vtrn.32 d2, d8
	vtrn.32 d3, d9
	vtrn.32 d4, d10
	vtrn.32 d5, d11
	add r7, r7, #0x20
	add r8, r8, #0x20
	vadd.f32 d4, d4, d4
	vadd.f32 d10, d10, d10
	vadd.f32 d5, d5, d5
	vldmia r7, {d12, d13}
	vldmia r8, {d14, d15}
	vtrn.32 d12, d14
	vtrn.32 d13, d15
	vrecpe.f32 d9, d12
	vrecpe.f32 d11, d14
	vrecpe.f32 d15, d13
	vrecps.f32 d28, d9, d12
	vrecps.f32 d29, d11, d14
	vrecps.f32 d30, d15, d13
	vmul.f32 d9, d9, d28
	vmul.f32 d11, d11, d29
	vmul.f32 d15, d15, d30
	vrecps.f32 d28, d9, d12
	vrecps.f32 d29, d11, d14
	vrecps.f32 d30, d15, d13
	vmul.f32 d12, d9, d28
	vmul.f32 d14, d11, d29
	vmul.f32 d13, d15, d30
	vmov.f32 d28, #1.0
	vorr d29, d31, d31
	vorr d30, d31, d31
	vbsl d29, d12, d28
	vbsl d30, d14, d28
	vbsl d31, d13, d28
	vldmia sl, {d12, d13, d14, d15, d16, d17, d18, d19}
	vldmia fp, {d20, d21, d22, d23, d24, d25, d26, d27}
	vtrn.32 d12, d20
	vtrn.32 d13, d21
	vtrn.32 d14, d22
	vtrn.32 d15, d23
	vtrn.32 d16, d24
	vtrn.32 d17, d25
	vtrn.32 d18, d26
	vtrn.32 d19, d27
	vmla.f32 d18, d12, d2
	vmla.f32 d26, d20, d2
	vmla.f32 d19, d13, d2
	vmul.f32 d12, d12, d29
	vmul.f32 d20, d20, d29
	vmul.f32 d13, d13, d29
	vmla.f32 d18, d14, d8
	vmla.f32 d26, d22, d8
	vmla.f32 d19, d15, d8
	vmul.f32 d14, d14, d30
	vmul.f32 d22, d22, d30
	vmul.f32 d15, d15, d30
	vmla.f32 d18, d16, d3
	vmla.f32 d26, d24, d3
	vmla.f32 d19, d17, d3
	vmul.f32 d16, d16, d31
	vmul.f32 d24, d24, d31
	vmul.f32 d17, d17, d31
	vmov.f32 d11, #0.5
	vmov.f32 d27, #0.5
	vmov.f32 d31, #0.5
	vmls.f32 d11, d6, d6
	vmul.f32 d21, d0, d6
	vmul.f32 d23, d0, d1
	vmul.f32 d25, d0, d6
	vmls.f32 d27, d0, d0
	vmul.f32 d28, d6, d1
	vmul.f32 d29, d0, d1
	vmul.f32 d30, d6, d1
	vmls.f32 d31, d0, d0
	vmls.f32 d11, d1, d1
	vmla.f32 d21, d1, d7
	vmls.f32 d23, d6, d7
	vmls.f32 d25, d1, d7
	vmls.f32 d27, d1, d1
	vmla.f32 d28, d0, d7
	vmla.f32 d29, d6, d7
	vmls.f32 d30, d0, d7
	vmls.f32 d31, d6, d6
	vmul.f32 d11, d11, d4
	vmul.f32 d21, d21, d4
	vmul.f32 d23, d23, d4
	vmul.f32 d25, d25, d10
	vmul.f32 d27, d27, d10
	vmul.f32 d28, d28, d10
	vmul.f32 d29, d29, d5
	vmul.f32 d30, d30, d5
	vmul.f32 d31, d31, d5
	vmul.f32 d0, d11, d12
	vmul.f32 d8, d11, d20
	vmul.f32 d1, d11, d13
	vmul.f32 d2, d25, d12
	vmul.f32 d10, d25, d20
	vmul.f32 d3, d25, d13
	vmul.f32 d4, d29, d12
	vmul.f32 d12, d29, d20
	vmul.f32 d5, d29, d13
	vmla.f32 d0, d21, d14
	vmla.f32 d8, d21, d22
	vmla.f32 d1, d21, d15
	vmla.f32 d2, d27, d14
	vmla.f32 d10, d27, d22
	vmla.f32 d3, d27, d15
	vmla.f32 d4, d30, d14
	vmla.f32 d12, d30, d22
	vmla.f32 d5, d30, d15
	vmla.f32 d0, d23, d16
	vmla.f32 d8, d23, d24
	vmla.f32 d1, d23, d17
	vmla.f32 d2, d28, d16
	vmla.f32 d10, d28, d24
	vmla.f32 d3, d28, d17
	vmla.f32 d4, d31, d16
	vmla.f32 d12, d31, d24
	vmla.f32 d5, d31, d17
	vorr d6, d18, d18
	vorr d14, d26, d26
	vorr d7, d19, d19
	vmov.i32 d9, #0
	vmov.i32 d11, #0
	vmov.i32 d13, #0
	vmov.f32 d15, #1.0
	vtrn.32 d0, d8
	vtrn.32 d1, d9
	vtrn.32 d2, d10
	vtrn.32 d3, d11
	vtrn.32 d4, d12
	vtrn.32 d5, d13
	vtrn.32 d6, d14
	vtrn.32 d7, d15
	subs r4, r4, #1
	vstmia r5, {d0, d1, d2, d3, d4, d5, d6, d7}
	vstmia r6, {d8, d9, d10, d11, d12, d13, d14, d15}
	bne .L_810bdb0c
	vpop {d24, d25, d26, d27, d28, d29, d30, d31}
.L_810bddc0:
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp}
	bx lr
	.size _Z23wpCharaEvalSkinMatricesPvjPfPti, . - _Z23wpCharaEvalSkinMatricesPvjPfPti
	.p2align 3
.Lpool_810bec30:
	.word 0x00010203, 0x04050607

/* 0x810bec38..0x810bf760: _Z26wpAnimDecodePackedAnimQuatjPKtPKjPKhS4_S4_S4_jjPh */
	.p2align 2
	.global _Z26wpAnimDecodePackedAnimQuatjPKtPKjPKhS4_S4_S4_jjPh
	.type _Z26wpAnimDecodePackedAnimQuatjPKtPKjPKhS4_S4_S4_jjPh, %function
_Z26wpAnimDecodePackedAnimQuatjPKtPKjPKhS4_S4_S4_jjPh:
	cmp r0, #0
	add r0, r0, #1
	lsr r0, r0, #1
	beq .L_810bf70c
	str r3, [sp, #-4]!
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	vdup.32 d4, d4[0]
	vmov.i32 d5, #0
	ldr r4, [sp, #0x74]
.L_810bec60:
	ldr ip, [sp, #0x78]
	ldr sl, [sp, #0x70]
	add r5, r4, ip
	and r6, r4, #7
	and r7, r5, #7
	add r8, sl, r4, lsr #3
	add sl, sl, r5, lsr #3
	add r4, r4, ip, lsl #1
	vmov.i32 d30, #0x20
	vmov d31, r6, r7
	and r6, r8, #7
	and r7, sl, #7
	vsub.i32 d30, d31, d30
	bic r8, r8, #7
	bic sl, sl, #7
	vdup.8 d27, r6
	vdup.8 d28, r7
	vldr d26, .Lpool_810bec30
	vadd.i8 d27, d27, d26
	vadd.i8 d28, d28, d26
	vldmia r8, {d6, d7, d8}
	vldmia sl, {d9, d10, d11}
	vtbl.8 d6, {d6, d7, d8}, d27
	vtbl.8 d7, {d7, d8}, d27
	vtbl.8 d8, {d8}, d27
	vtbl.8 d9, {d9, d10, d11}, d28
	vtbl.8 d10, {d10, d11}, d28
	vtbl.8 d11, {d11}, d28
	vtrn.32 d6, d9
	vtrn.32 d7, d10
	vtrn.32 d8, d11
	vshl.u32 d11, d9, d30
	vshl.u32 d12, d7, d30
	vshl.u32 d13, d10, d30
	vshl.u32 d14, d8, d30
	vshl.u32 d15, d6, d31
	vshl.u32 d16, d9, d31
	vshl.u32 d17, d7, d31
	vshl.u32 d18, d10, d31
	vorr d6, d15, d11
	vorr d7, d16, d12
	vorr d8, d17, d13
	vorr d9, d18, d14
	vdup.32 d10, d0[0]
	vdup.32 d11, d0[1]
	vdup.32 d12, d1[0]
	vdup.32 d13, d1[1]
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vand d10, d6, d10
	vand d11, d7, d11
	vand d12, d8, d12
	vand d13, d9, d13
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vcnt.8 d14, d10
	vcnt.8 d15, d11
	vcnt.8 d16, d12
	vcnt.8 d17, d13
	vcnt.8 d18, d6
	vcnt.8 d19, d7
	vcnt.8 d20, d8
	vcnt.8 d21, d9
	vpaddl.u8 q7, q7
	vpaddl.u8 q8, q8
	vpaddl.u8 q9, q9
	vpaddl.u8 q10, q10
	vpaddl.u16 q7, q7
	vpaddl.u16 q8, q8
	vpaddl.u16 q9, q9
	vpaddl.u16 q10, q10
	vadd.i32 d14, d14, d15
	vadd.i32 d16, d16, d17
	vadd.i32 d18, d18, d19
	vadd.i32 d20, d20, d21
	vadd.i32 d16, d14, d16
	vadd.i32 d20, d18, d20
	vmov sl, fp, d16
	vmov ip, lr, d20
	vneg.s32 d14, d6
	vneg.s32 d15, d7
	vneg.s32 d16, d8
	vneg.s32 d17, d9
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vbic d10, d10, d14
	vbic d11, d11, d15
	vbic d12, d12, d16
	vbic d13, d13, d17
	vdup.32 d14, d0[0]
	vdup.32 d15, d0[1]
	vdup.32 d16, d1[0]
	vdup.32 d17, d1[1]
	vorn d10, d10, d14
	vorn d11, d11, d15
	vorn d12, d12, d16
	vorn d13, d13, d17
	vceq.i32 d14, d6, #0
	vceq.i32 d15, d7, #0
	vceq.i32 d16, d8, #0
	vceq.i32 d17, d9, #0
	vceq.i32 d18, d10, #0
	vceq.i32 d19, d11, #0
	vceq.i32 d20, d12, #0
	vmov.i32 d21, #0x20
	vmov.i32 d25, #0x1f
	vclz.i32 d6, d6
	vclz.i32 d7, d7
	vclz.i32 d8, d8
	vclz.i32 d9, d9
	vclz.i32 d10, d10
	vclz.i32 d11, d11
	vclz.i32 d12, d12
	vclz.i32 d13, d13
	vsub.i32 d22, d25, d6
	vsub.i32 d23, d25, d7
	vsub.i32 d24, d25, d8
	vsub.i32 d25, d25, d9
	vorr d6, d14, d14
	vorr d7, d15, d15
	vorr d8, d16, d16
	vorr d9, d17, d17
	vbsl d6, d21, d22
	vbsl d7, d21, d23
	vbsl d8, d21, d24
	vbsl d9, d21, d25
	vand d21, d16, d17
	vand d22, d18, d19
	vand d25, d17, d8
	vand d26, d18, d11
	vand d23, d21, d15
	vand d24, d22, d20
	vadd.i32 d25, d25, d9
	vadd.i32 d26, d26, d10
	vand d27, d21, d7
	vand d28, d22, d12
	vand d29, d23, d6
	vand d30, d24, d13
	vadd.i32 d27, d27, d25
	vadd.i32 d28, d28, d26
	ldr r5, [sp, #0x7c]
	sub r6, r5, #0x80
	sub r5, r5, #1
	vdup.32 d7, r6
	vdup.32 d8, r5
	vadd.i32 d29, d29, d27
	vadd.i32 d30, d30, d28
	vadd.i32 d7, d29, d7
	vsub.i32 d8, d30, d8
	vcvt.f32.u32 d7, d7
	vcvt.f32.u32 d8, d8
	vadd.f32 d9, d7, d8
	vadd.f32 d10, d7, d4
	vrecpe.f32 d7, d9
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vmul.f32 d6, d10, d7
	vldr d15, .Lpool_810bec30
	ldr r5, [r2]
	ldr r6, [r2, #4]
	vmov d31, r5, r6
	add r2, r2, #8
	vshl.i32 d22, d31, #5
	vshl.i32 d23, d31, #0xf
	vshl.i32 d24, d31, #0x19
	vshl.i32 d25, d31, #1
	vshl.i32 d26, d31, #0xb
	vshl.i32 d27, d31, #0x15
	vshr.u32 d28, d31, #0x1f
	vshl.i32 d29, d31, #0xa
	vshl.i32 d30, d31, #0x14
	vshl.i32 d31, d31, #0x1e
	vshr.u32 d22, d22, #0x1b
	vshr.u32 d23, d23, #0x1b
	vshr.u32 d24, d24, #0x1b
	vshr.u32 d25, d25, #0x1c
	vshr.u32 d26, d26, #0x1c
	vshr.u32 d27, d27, #0x1c
	vshr.u32 d29, d29, #0x1f
	vshr.u32 d30, d30, #0x1f
	vshr.u32 d31, d31, #0x1e
	vadd.i32 d19, d24, d27
	vadd.i32 d20, d22, d25
	vadd.i32 d21, d23, d26
	vadd.i32 d19, d19, d30
	vadd.i32 d20, d20, d28
	vadd.i32 d21, d21, d29
	vadd.i32 d19, d19, d20
	vadd.i32 d19, d19, d21
	vdup.32 d7, d5[1]
	vdup.32 d5, d5[0]
	vshl.i64 d17, d19, #0x20
	vadd.i32 d17, d17, d19
	vshl.i64 d18, d17, #0x20
	vadd.i32 d18, d18, d7
	vdup.32 d17, d17[1]
	vadd.i32 d7, d7, d17
	vmov d8, sl, fp
	vmov d9, ip, lr
	vmul.i32 d10, d19, d8
	vshl.i64 d11, d10, #0x20
	vadd.i32 d10, d10, d11
	vshl.i64 d11, d10, #0x20
	vmla.i32 d11, d19, d9
	vadd.i32 d11, d11, d5
	vdup.32 d10, d10[1]
	vadd.i32 d5, d5, d10
	vtrn.32 d5, d7
	vsub.i32 d10, d11, d19
	vceq.i32 d8, d9, d8
	vceq.i32 d7, d9, #0
	vbsl d8, d18, d11
	vbsl d7, d18, d10
	ldr r5, [sp, #0x64]
	ldr r6, [sp, #0x68]
	ldr r7, [sp, #0x6c]
	cmp sl, ip
	mov sl, r6
	moveq sl, r7
	cmp fp, lr
	mov fp, r6
	moveq fp, r7
	cmp ip, #0
	mov ip, r6
	moveq ip, r5
	cmp lr, #0
	mov lr, r6
	moveq lr, r5
	vmov r5, r6, d7
	vmov r7, r8, d8
	vshl.i32 d7, d7, #0x1d
	vshl.i32 d8, d8, #0x1d
	vshr.u32 d7, d7, #0x1d
	vshr.u32 d8, d8, #0x1d
	add sl, sl, r7, lsr #3
	add fp, fp, r8, lsr #3
	add ip, ip, r5, lsr #3
	add lr, lr, r6, lsr #3
	and r5, ip, #7
	and r6, lr, #7
	and r7, sl, #7
	and r8, fp, #7
	vdup.8 d16, r5
	vdup.8 d17, r6
	vdup.8 d18, r7
	vdup.8 d19, r8
	vadd.i8 d16, d16, d15
	vadd.i8 d17, d17, d15
	vadd.i8 d18, d18, d15
	vadd.i8 d19, d19, d15
	bic sl, sl, #7
	bic fp, fp, #7
	bic ip, ip, #7
	bic lr, lr, #7
	vldmia ip, {d9, d10, d11}
	vtbl.8 d9, {d9, d10, d11}, d16
	vtbl.8 d10, {d10, d11}, d16
	vldmia lr, {d11, d12, d13}
	vtbl.8 d11, {d11, d12, d13}, d17
	vtbl.8 d12, {d12, d13}, d17
	vldmia sl, {d13, d14, d15}
	vtbl.8 d13, {d13, d14, d15}, d18
	vtbl.8 d14, {d14, d15}, d18
	vldmia fp, {d15, d16, d17}
	vtbl.8 d15, {d15, d16, d17}, d19
	vtbl.8 d16, {d16, d17}, d19
	vtrn.32 d9, d11
	vtrn.32 d10, d12
	vtrn.32 d13, d15
	vtrn.32 d14, d16
	vmov.i32 d17, #0x20
	vsub.i32 d17, d7, d17
	vshl.u32 d9, d9, d7
	vshl.u32 d18, d11, d17
	vshl.u32 d11, d11, d7
	vshl.u32 d19, d10, d17
	vshl.u32 d10, d10, d7
	vshl.u32 d12, d12, d17
	vorr d9, d9, d18
	vorr d11, d11, d19
	vorr d10, d10, d12
	vmov.i32 d17, #0x20
	vsub.i32 d17, d8, d17
	vshl.u32 d13, d13, d8
	vshl.u32 d18, d15, d17
	vshl.u32 d15, d15, d8
	vshl.u32 d19, d14, d17
	vshl.u32 d14, d14, d8
	vshl.u32 d16, d16, d17
	vorr d13, d13, d18
	vorr d15, d15, d19
	vorr d14, d14, d16
	vmov.i32 d17, #0x20
	vsub.i32 d17, d20, d17
	vshl.u32 d12, d9, d20
	vshl.u32 d18, d11, d17
	vshl.u32 d19, d11, d20
	vshl.u32 d10, d10, d17
	vorr d11, d12, d18
	vorr d12, d19, d10
	vshl.u32 d16, d13, d20
	vshl.u32 d18, d15, d17
	vshl.u32 d19, d15, d20
	vshl.u32 d14, d14, d17
	vorr d15, d16, d18
	vorr d16, d19, d14
	vmov.i32 d17, #0x20
	vsub.i32 d17, d21, d17
	vshl.u32 d10, d11, d21
	vshl.u32 d14, d15, d21
	vshl.u32 d12, d12, d17
	vshl.u32 d16, d16, d17
	vorr d10, d10, d12
	vorr d14, d14, d16
	vshr.u32 d16, d9, #0x10
	vshr.u32 d17, d11, #0x10
	vshr.u32 d18, d10, #0x10
	vshr.u32 d19, d13, #0x10
	vshr.u32 d20, d15, #0x10
	vshr.u32 d21, d14, #0x10
	vshl.u32 d16, d16, d28
	vshl.u32 d17, d17, d29
	vshl.u32 d18, d18, d30
	vshl.u32 d19, d19, d28
	vshl.u32 d20, d20, d29
	vshl.u32 d21, d21, d30
	vshr.u32 d16, d16, #0x10
	vshr.u32 d17, d17, #0x10
	vshr.u32 d18, d18, #0x10
	vshr.u32 d19, d19, #0x10
	vshr.u32 d20, d20, #0x10
	vshr.u32 d21, d21, #0x10
	vsli.32 d16, d17, #1
	vsli.32 d19, d20, #1
	vsli.32 d16, d18, #2
	vsli.32 d19, d21, #2
	vshl.u32 d7, d9, d28
	vshl.u32 d8, d11, d29
	vshl.u32 d9, d10, d30
	vshl.u32 d10, d13, d28
	vshl.u32 d11, d15, d29
	vshl.u32 d12, d14, d30
	vmov sl, fp, d16
	vmov ip, lr, d19
	vmov.i32 d18, #0x20
	vsub.i32 d16, d25, d18
	vsub.i32 d17, d26, d18
	vsub.i32 d18, d27, d18
	vshl.u32 d13, d7, d16
	vshl.u32 d14, d8, d17
	vshl.u32 d15, d9, d18
	vshl.u32 d28, d10, d16
	vshl.u32 d29, d11, d17
	vshl.u32 d30, d12, d18
	vshl.u32 d7, d7, d25
	vshl.u32 d8, d8, d26
	vshl.u32 d9, d9, d27
	vshl.u32 d10, d10, d25
	vshl.u32 d11, d11, d26
	vshl.u32 d12, d12, d27
	vmov.i32 d18, #0x20
	vsub.i32 d16, d22, d18
	vsub.i32 d17, d23, d18
	vsub.i32 d18, d24, d18
	vshl.u32 d7, d7, d16
	vshl.u32 d8, d8, d17
	vshl.u32 d9, d9, d18
	vshl.u32 d10, d10, d16
	vshl.u32 d11, d11, d17
	vshl.u32 d12, d12, d18
	vceq.i32 d16, d25, #0
	vceq.i32 d17, d26, #0
	vceq.i32 d18, d27, #0
	vpush {d16, d17, d18}
	vmov.i32 d19, #1
	vmov.i32 d20, #0x80
	vsub.i32 d25, d25, d19
	vsub.i32 d26, d26, d19
	vsub.i32 d27, d27, d19
	vshl.u32 d25, d19, d25
	vshl.u32 d26, d19, d26
	vshl.u32 d27, d19, d27
	vsub.i32 d25, d20, d25
	vsub.i32 d26, d20, d26
	vsub.i32 d27, d20, d27
	vadd.i32 d13, d13, d25
	vadd.i32 d14, d14, d26
	vadd.i32 d15, d15, d27
	vadd.i32 d28, d28, d25
	vadd.i32 d29, d29, d26
	vadd.i32 d30, d30, d27
	vshl.i32 d13, d13, #0x17
	vshl.i32 d14, d14, #0x17
	vshl.i32 d15, d15, #0x17
	vshl.i32 d28, d28, #0x17
	vshl.i32 d29, d29, #0x17
	vshl.i32 d30, d30, #0x17
	vmov.i32 d21, #0x17
	vsub.i32 d19, d21, d22
	vsub.i32 d20, d21, d23
	vsub.i32 d21, d21, d24
	vshl.u32 d16, d7, d19
	vshl.u32 d17, d8, d20
	vshl.u32 d18, d9, d21
	vshl.u32 d19, d10, d19
	vshl.u32 d20, d11, d20
	vshl.u32 d21, d12, d21
	vorr d13, d13, d16
	vorr d14, d14, d17
	vorr d15, d15, d18
	vorr d28, d28, d19
	vorr d29, d29, d20
	vorr d30, d30, d21
	sbfx r5, sl, #0, #1
	sbfx r6, fp, #0, #1
	sbfx r7, ip, #0, #1
	sbfx r8, lr, #0, #1
	vmov d16, r5, r6
	vmov d19, r7, r8
	sbfx r5, sl, #1, #1
	sbfx r6, fp, #1, #1
	sbfx r7, ip, #1, #1
	sbfx r8, lr, #1, #1
	sbfx sl, sl, #2, #1
	sbfx fp, fp, #2, #1
	sbfx ip, ip, #2, #1
	sbfx lr, lr, #2, #1
	vmov d17, r5, r6
	vmov d20, r7, r8
	vmov d18, sl, fp
	vmov d21, ip, lr
	vsli.32 d13, d16, #0x1f
	vsli.32 d14, d17, #0x1f
	vsli.32 d15, d18, #0x1f
	vsli.32 d28, d19, #0x1f
	vsli.32 d29, d20, #0x1f
	vsli.32 d30, d21, #0x1f
	vpush {d13, d14, d15}
	vpush {d28, d29, d30}
	vshl.u32 d13, d16, d22
	vshl.u32 d14, d17, d23
	vshl.u32 d15, d18, d24
	vshl.u32 d28, d19, d22
	vshl.u32 d29, d20, d23
	vshl.u32 d30, d21, d24
	vorr d13, d13, d7
	vorr d14, d14, d8
	vorr d15, d15, d9
	vorr d28, d28, d10
	vorr d29, d29, d11
	vorr d30, d30, d12
	vcvt.f32.s32 d13, d13
	vcvt.f32.s32 d14, d14
	vcvt.f32.s32 d15, d15
	vcvt.f32.s32 d28, d28
	vcvt.f32.s32 d29, d29
	vcvt.f32.s32 d30, d30
	vceq.i32 d16, d22, #0
	vceq.i32 d17, d23, #0
	vceq.i32 d18, d24, #0
	vpush {d16, d17, d18}
	vmov.i32 d20, #0x20
	vmvn.i32 d21, #0
	vsub.i32 d22, d22, d20
	vsub.i32 d23, d23, d20
	vsub.i32 d24, d24, d20
	vshl.u32 d19, d21, d22
	vshl.u32 d20, d21, d23
	vshl.u32 d21, d21, d24
	vcvt.f32.u32 d19, d19
	vcvt.f32.u32 d20, d20
	vcvt.f32.u32 d21, d21
	vrecpe.f32 d16, d19
	vrecpe.f32 d17, d20
	vrecpe.f32 d18, d21
	vrecps.f32 d22, d16, d19
	vrecps.f32 d23, d17, d20
	vrecps.f32 d24, d18, d21
	vmul.f32 d16, d22, d16
	vmul.f32 d17, d23, d17
	vmul.f32 d18, d24, d18
	vrecps.f32 d22, d16, d19
	vrecps.f32 d23, d17, d20
	vrecps.f32 d24, d18, d21
	vmul.f32 d16, d22, d16
	vmul.f32 d17, d23, d17
	vmul.f32 d18, d24, d18
	vpop {d22, d23, d24}
	vbic d19, d16, d22
	vbic d20, d17, d23
	vbic d21, d18, d24
	vmul.f32 d13, d13, d19
	vmul.f32 d14, d14, d20
	vmul.f32 d15, d15, d21
	vmul.f32 d28, d28, d19
	vmul.f32 d29, d29, d20
	vmul.f32 d30, d30, d21
	vpop {d25, d26, d27}
	vpop {d22, d23, d24}
	vpop {d7, d8, d9}
	vorr d10, d7, d7
	vorr d11, d8, d8
	vorr d12, d9, d9
	vbsl d7, d13, d22
	vbsl d8, d14, d23
	vbsl d9, d15, d24
	vbsl d10, d28, d25
	vbsl d11, d29, d26
	vbsl d12, d30, d27
	vmov.f32 d19, #1.0
	vmov.f32 d23, #1.0
	vmls.f32 d19, d7, d7
	vmls.f32 d23, d10, d10
	vorr d16, d7, d7
	vorr d20, d10, d10
	vmls.f32 d19, d8, d8
	vmls.f32 d23, d11, d11
	vorr d18, d8, d8
	vorr d22, d11, d11
	vmls.f32 d19, d9, d9
	vmls.f32 d23, d12, d12
	vorr d17, d9, d9
	vorr d21, d12, d12
	vmov.i32 d24, #0x800000
	vmov.f32 d25, #1.0
	vmax.f32 d19, d19, d24
	vmax.f32 d23, d23, d24
	vmin.f32 d19, d19, d25
	vmin.f32 d23, d23, d25
	vrsqrte.f32 d24, d19
	vrsqrte.f32 d25, d23
	vmul.f32 d26, d24, d24
	vmul.f32 d27, d25, d25
	vrsqrts.f32 d26, d26, d19
	vrsqrts.f32 d27, d27, d23
	vmul.f32 d24, d24, d26
	vmul.f32 d25, d25, d27
	vmul.f32 d26, d24, d24
	vmul.f32 d27, d25, d25
	vrsqrts.f32 d26, d26, d19
	vrsqrts.f32 d27, d27, d23
	vmul.f32 d24, d24, d26
	vmul.f32 d25, d25, d27
	vmul.f32 d19, d19, d24
	vmul.f32 d23, d23, d25
	vmov.i32 d28, #0
	vmov.i32 d29, #1
	vmov.i32 d30, #2
	vmov.i32 d7, #3
	vceq.i32 d8, d31, d28
	vceq.i32 d10, d31, d29
	vceq.i32 d9, d31, d30
	vceq.i32 d11, d31, d7
	vceq.i32 d12, d31, d28
	vceq.i32 d14, d31, d29
	vceq.i32 d13, d31, d30
	vceq.i32 d15, d31, d7
	vceq.i32 d29, d31, d28
	vceq.i32 d28, d31, d28
	vceq.i32 d30, d31, d7
	vceq.i32 d31, d31, d7
	vbsl d28, d16, d18
	vbsl d29, d20, d22
	vbsl d30, d17, d18
	vbsl d31, d21, d22
	vbsl d8, d19, d16
	vbsl d12, d23, d20
	vbsl d11, d19, d17
	vbsl d15, d23, d21
	vbsl d10, d19, d28
	vbsl d14, d23, d29
	vbsl d9, d19, d30
	vbsl d13, d23, d31
	vmul.f32 d31, d8, d12
	vmla.f32 d31, d10, d14
	vmla.f32 d31, d9, d13
	vmla.f32 d31, d11, d15
	vshr.u32 d7, d31, #0x1f
	vabs.f32 d31, d31
	vshl.i32 d7, d7, #0x1f
	veor d8, d8, d7
	veor d10, d10, d7
	veor d9, d9, d7
	veor d11, d11, d7
	add r6, pc, #0x158
	vldmia r6, {d16, d17, d18, d19}
	vmul.f32 d19, d19, d31
	vmls.f32 d18, d19, d31
	vmls.f32 d17, d18, d31
	vmls.f32 d16, d17, d31
	vmov.f32 d20, #1.0
	vsub.f32 d20, d20, d31
	vrsqrte.f32 d21, d20
	vmul.f32 d22, d21, d21
	vrsqrts.f32 d22, d22, d20
	vmul.f32 d21, d21, d22
	vmul.f32 d22, d21, d21
	vrsqrts.f32 d22, d22, d20
	vmul.f32 d20, d21, d22
	vmls.f32 d20, d20, d31
	vmul.f32 d7, d16, d20
	add r6, pc, #0x134
	vldmia r6, {d16, d17, d18, d19}
	vldmia r6, {d21, d22, d23, d24}
	vldmia r6, {d26, d27, d28, d29}
	vorr d30, d7, d7
	vmul.f32 d25, d7, d6
	vmls.f32 d30, d30, d6
	vmul.f32 d20, d7, d7
	vmul.f32 d25, d25, d25
	vmul.f32 d30, d30, d30
	vmla.f32 d18, d19, d20
	vmla.f32 d23, d24, d25
	vmla.f32 d28, d29, d30
	vmla.f32 d17, d18, d20
	vmla.f32 d22, d23, d25
	vmla.f32 d27, d28, d30
	vorr d23, d7, d7
	vmul.f32 d18, d7, d6
	vmls.f32 d23, d23, d6
	vmla.f32 d16, d17, d20
	vmla.f32 d21, d22, d25
	vmla.f32 d26, d27, d30
	vmov.f32 d19, #1.0
	vmov.f32 d24, #1.0
	vmov.f32 d29, #1.0
	vmla.f32 d19, d16, d20
	vmla.f32 d24, d21, d25
	vmla.f32 d29, d26, d30
	vmul.f32 d16, d19, d7
	vmul.f32 d21, d24, d18
	vmul.f32 d26, d29, d23
	vrecpe.f32 d17, d16
	vrecps.f32 d18, d17, d16
	vmul.f32 d17, d17, d18
	vrecps.f32 d18, d17, d16
	vmul.f32 d19, d17, d18
	vmul.f32 d26, d26, d19
	vmul.f32 d21, d21, d19
	vldr d18, .Lpool_810bf750
	vcgt.f32 d17, d31, d18
	vcgt.f32 d18, d31, d18
	vmov.f32 d16, #1.0
	vsub.f32 d16, d16, d6
	vbsl d17, d16, d26
	vbsl d18, d6, d21
	vmul.f32 d27, d8, d17
	vmul.f32 d29, d10, d17
	vmul.f32 d28, d9, d17
	vmul.f32 d30, d11, d17
	vmla.f32 d27, d12, d18
	vmla.f32 d29, d14, d18
	vmla.f32 d28, d13, d18
	vmla.f32 d30, d15, d18
	vtrn.32 d27, d29
	vtrn.32 d28, d30
	ldr r5, [sp, #0x80]
	ldrh r6, [r1]
	ldrh r7, [r1, #2]
	add sl, r6, r6, lsl #1
	add fp, r7, r7, lsl #1
	add r1, r1, #4
	add sl, r5, sl, lsl #4
	add fp, r5, fp, lsl #4
	subs r0, r0, #1
	vstmia sl, {d27, d28}
	vstmia fp, {d29, d30}
	bne .L_810bec60
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	pop {r3}
.L_810bf70c:
	bx lr
	.word 0x3fc90fda
	.word 0x3fc90fda
	.word 0x3e5bbfca
	.word 0x3e5bbfca
	.word 0x3db63a9e
	.word 0x3db63a9e
	.word 0x3d4d8392
	.word 0x3d4d8392
	.word 0xbe2aaaab
	.word 0xbe2aaaab
	.word 0x3c088887
	.word 0x3c088887
	.word 0xb9500c03
	.word 0xb9500c03
	.word 0x3638b94f
	.word 0x3638b94f
.Lpool_810bf750:
	.word 0x3f7fbe77
	.word 0x3f7fbe77
	.word 0xe320f000
	.word 0xe320f000
	.size _Z26wpAnimDecodePackedAnimQuatjPKtPKjPKhS4_S4_S4_jjPh, . - _Z26wpAnimDecodePackedAnimQuatjPKtPKjPKhS4_S4_S4_jjPh

/* 0x810bf760..0x810bfb68: _Z27wpAnimDecodePackedConstQuatjPKhPKtPKjPh */
	.p2align 2
	.global _Z27wpAnimDecodePackedConstQuatjPKhPKtPKjPh
	.type _Z27wpAnimDecodePackedConstQuatjPKhPKtPKjPh, %function
_Z27wpAnimDecodePackedConstQuatjPKhPKtPKjPh:
	cmp r0, #0
	add r0, r0, #1
	lsr r0, r0, #1
	beq .L_810bfb44
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	ldr r3, [r3]
	vdup.32 d31, r3
	ldr r3, [sp, #0x64]
	vshl.i32 d22, d31, #5
	vshl.i32 d23, d31, #0xf
	vshl.i32 d24, d31, #0x19
	vshl.i32 d25, d31, #1
	vshl.i32 d26, d31, #0xb
	vshl.i32 d27, d31, #0x15
	vshr.u32 d28, d31, #0x1f
	vshl.i32 d29, d31, #0xa
	vshl.i32 d30, d31, #0x14
	vshl.i32 d31, d31, #0x1e
	vshr.u32 d22, d22, #0x1b
	vshr.u32 d23, d23, #0x1b
	vshr.u32 d24, d24, #0x1b
	vshr.u32 d25, d25, #0x1c
	vshr.u32 d26, d26, #0x1c
	vshr.u32 d27, d27, #0x1c
	vshr.u32 d29, d29, #0x1f
	vshr.u32 d30, d30, #0x1f
	vshr.u32 d31, d31, #0x1e
	vadd.i32 d19, d24, d27
	vadd.i32 d20, d22, d25
	vadd.i32 d21, d23, d26
	vadd.i32 d19, d19, d30
	vadd.i32 d20, d20, d28
	vadd.i32 d21, d21, d29
	vadd.i32 d19, d19, d20
	vadd.i32 d19, d19, d21
	vmov r5, r6, d19
	vmov.i32 d15, #1
	vmov.i32 d16, #0x80
	vsub.i32 d17, d25, d15
	vsub.i32 d18, d26, d15
	vsub.i32 d19, d27, d15
	vshl.u32 d17, d15, d17
	vshl.u32 d18, d15, d18
	vshl.u32 d19, d15, d19
	vsub.i32 d17, d16, d17
	vsub.i32 d18, d16, d18
	vsub.i32 d19, d16, d19
	vmov.i32 d16, #0x20
	vsub.i32 d14, d22, d16
	vsub.i32 d15, d23, d16
	vsub.i32 d16, d24, d16
	vmvn.i32 d13, #0
	vshl.u32 d14, d13, d14
	vshl.u32 d15, d13, d15
	vshl.u32 d16, d13, d16
	vcvt.f32.u32 d14, d14
	vcvt.f32.u32 d15, d15
	vcvt.f32.u32 d16, d16
	vrecpe.f32 d11, d14
	vrecpe.f32 d12, d15
	vrecpe.f32 d13, d16
	vrecps.f32 d8, d11, d14
	vrecps.f32 d9, d12, d15
	vrecps.f32 d10, d13, d16
	vmul.f32 d11, d11, d8
	vmul.f32 d12, d12, d9
	vmul.f32 d13, d13, d10
	vrecps.f32 d8, d11, d14
	vrecps.f32 d9, d12, d15
	vrecps.f32 d10, d13, d16
	vmul.f32 d11, d11, d8
	vmul.f32 d12, d12, d9
	vmul.f32 d13, d13, d10
	vceq.i32 d8, d22, #0
	vceq.i32 d9, d23, #0
	vceq.i32 d10, d24, #0
	vbic d14, d11, d8
	vbic d15, d12, d9
	vbic d16, d13, d10
	mov r6, #0
.L_810bf8a4:
	mov r7, r6
	add r8, r6, r5
	add r6, r6, r5, lsl #1
	and sl, r7, #7
	and fp, r8, #7
	add ip, r1, r7, lsr #3
	add lr, r1, r8, lsr #3
	vmov d12, sl, fp
	vmov.i32 d13, #0x20
	and sl, ip, #7
	and fp, lr, #7
	vsub.i32 d13, d12, d13
	bic ip, ip, #7
	bic lr, lr, #7
	vdup.8 d2, sl
	vdup.8 d3, fp
	vldr d4, .Lpool_810bfb50
	vadd.i8 d2, d2, d4
	vadd.i8 d3, d3, d4
	vldmia ip, {d4, d5, d6}
	vldmia lr, {d7, d8, d9}
	vtbl.8 d4, {d4, d5, d6}, d2
	vtbl.8 d7, {d7, d8, d9}, d3
	vtbl.8 d5, {d5, d6}, d2
	vtbl.8 d8, {d8, d9}, d3
	vtrn.32 d4, d7
	vtrn.32 d5, d8
	vshl.u32 d3, d7, d13
	vshl.u32 d6, d5, d13
	vshl.u32 d8, d8, d13
	vmov.i32 d10, #0x20
	vshl.u32 d4, d4, d12
	vshl.u32 d7, d7, d12
	vshl.u32 d5, d5, d12
	vsub.i32 d10, d20, d10
	vorr d0, d4, d3
	vorr d7, d7, d6
	vorr d5, d5, d8
	vshl.u32 d3, d7, d10
	vshl.u32 d6, d5, d10
	vmov.i32 d10, #0x20
	vshl.u32 d4, d0, d20
	vshl.u32 d7, d7, d20
	vsub.i32 d10, d21, d10
	vorr d1, d4, d3
	vorr d7, d7, d6
	vshl.u32 d3, d7, d10
	vshl.u32 d4, d1, d21
	vorr d2, d3, d4
	vmov.i32 d11, #0x20
	vsub.i32 d9, d28, d11
	vsub.i32 d10, d29, d11
	vsub.i32 d11, d30, d11
	vshl.u32 d6, d0, d9
	vshl.u32 d7, d1, d10
	vshl.u32 d8, d2, d11
	vmov.i32 d11, #0x20
	vsub.i32 d9, d25, d11
	vsub.i32 d10, d26, d11
	vsub.i32 d11, d27, d11
	vshl.u32 d0, d0, d28
	vshl.u32 d1, d1, d29
	vshl.u32 d2, d2, d30
	vshl.u32 d3, d0, d9
	vshl.u32 d4, d1, d10
	vshl.u32 d5, d2, d11
	vmov.i32 d11, #0x20
	vsub.i32 d9, d22, d11
	vsub.i32 d10, d23, d11
	vsub.i32 d11, d24, d11
	vshl.u32 d0, d0, d25
	vshl.u32 d1, d1, d26
	vshl.u32 d2, d2, d27
	vshl.u32 d0, d0, d9
	vshl.u32 d1, d1, d10
	vshl.u32 d2, d2, d11
	vtst.32 d9, d6, d6
	vtst.32 d10, d7, d7
	vtst.32 d11, d8, d8
	vshl.u32 d9, d9, d22
	vshl.u32 d10, d10, d23
	vshl.u32 d11, d11, d24
	vorr d9, d9, d0
	vorr d10, d10, d1
	vorr d11, d11, d2
	vcvt.f32.s32 d9, d9
	vcvt.f32.s32 d10, d10
	vcvt.f32.s32 d11, d11
	vadd.i32 d3, d3, d17
	vadd.i32 d4, d4, d18
	vadd.i32 d5, d5, d19
	vshl.i32 d3, d3, #0x17
	vshl.i32 d4, d4, #0x17
	vshl.i32 d5, d5, #0x17
	vsli.32 d3, d6, #0x1f
	vsli.32 d4, d7, #0x1f
	vsli.32 d5, d8, #0x1f
	vmov.i32 d8, #0x17
	vmul.f32 d9, d9, d14
	vmul.f32 d10, d10, d15
	vmul.f32 d11, d11, d16
	vsub.i32 d6, d8, d22
	vsub.i32 d7, d8, d23
	vsub.i32 d8, d8, d24
	vshl.u32 d0, d0, d6
	vshl.u32 d1, d1, d7
	vshl.u32 d2, d2, d8
	vorr d3, d3, d0
	vorr d4, d4, d1
	vorr d5, d5, d2
	vceq.i32 d0, d25, #0
	vceq.i32 d1, d27, #0
	vceq.i32 d2, d26, #0
	vbsl d0, d9, d3
	vbsl d1, d11, d5
	vbsl d2, d10, d4
	vmov.f32 d3, #1.0
	vmls.f32 d3, d0, d0
	vorr d6, d0, d0
	vorr d7, d2, d2
	vorr d8, d1, d1
	vmls.f32 d3, d7, d7
	vmov.i32 d0, #0
	vmov.i32 d2, #1
	vmov.i32 d1, #2
	vmls.f32 d3, d8, d8
	vmov.i32 d4, #0x800000
	vmov.f32 d5, #1.0
	vmax.f32 d3, d3, d4
	vmin.f32 d3, d3, d5
	vrsqrte.f32 d4, d3
	vmul.f32 d5, d4, d4
	vrsqrts.f32 d5, d5, d3
	vmul.f32 d4, d4, d5
	vmul.f32 d5, d4, d4
	vrsqrts.f32 d5, d5, d3
	vmul.f32 d4, d4, d5
	vmul.f32 d9, d3, d4
	vmov.i32 d3, #3
	vmov.i32 d4, #0
	vmov.i32 d5, #3
	vceq.i32 d0, d0, d31
	vceq.i32 d1, d1, d31
	vceq.i32 d2, d2, d31
	vceq.i32 d3, d3, d31
	vceq.i32 d4, d4, d31
	vceq.i32 d5, d5, d31
	vbsl d4, d6, d7
	vbsl d5, d8, d7
	vbsl d0, d9, d6
	vbsl d3, d9, d8
	vbsl d1, d9, d5
	vbsl d2, d9, d4
	vtrn.32 d0, d2
	vtrn.32 d1, d3
	ldrh sl, [r2]
	ldrh fp, [r2, #2]
	add sl, sl, sl, lsl #1
	add fp, fp, fp, lsl #1
	add r2, r2, #4
	add sl, r3, sl, lsl #4
	add fp, r3, fp, lsl #4
	subs r0, r0, #1
	vstmia sl, {d0, d1}
	vstmia fp, {d2, d3}
	bne .L_810bf8a4
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
.L_810bfb44:
	bx lr
	.word 0xe320f000
	.word 0xe320f000
.Lpool_810bfb50:
	.word 0x00010203
	.word 0x04050607
	.word 0xe320f000
	.word 0xe320f000
	.word 0x00010203
	.word 0x04050607
	.size _Z27wpAnimDecodePackedConstQuatjPKhPKtPKjPh, . - _Z27wpAnimDecodePackedConstQuatjPKhPKtPKjPh
	.p2align 3
.Lpool_810bfb60:
	.word 0x00010203, 0x04050607

/* 0x810bfb68..0x810c0420: _Z26wpAnimDecodePackedAnimVec3jPKtPKjPKhS4_S4_S4_jjjPh */
	.p2align 2
	.global _Z26wpAnimDecodePackedAnimVec3jPKtPKjPKhS4_S4_S4_jjjPh
	.type _Z26wpAnimDecodePackedAnimVec3jPKtPKjPKhS4_S4_S4_jjjPh, %function
_Z26wpAnimDecodePackedAnimVec3jPKtPKjPKhS4_S4_S4_jjjPh:
	cmp r0, #0
	add r0, r0, #1
	lsr r0, r0, #1
	beq .L_810c0418
	str r3, [sp, #-4]!
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	vdup.32 d4, d4[0]
	vmov.i32 d5, #0
	ldr r4, [sp, #0x74]
.L_810bfb90:
	ldr ip, [sp, #0x78]
	ldr sl, [sp, #0x70]
	add r5, r4, ip
	and r6, r4, #7
	and r7, r5, #7
	add r8, sl, r4, lsr #3
	add sl, sl, r5, lsr #3
	add r4, r4, ip, lsl #1
	vmov.i32 d30, #0x20
	vmov d31, r6, r7
	and r6, r8, #7
	and r7, sl, #7
	vsub.i32 d30, d31, d30
	bic r8, r8, #7
	bic sl, sl, #7
	vdup.8 d27, r6
	vdup.8 d28, r7
	vldr d26, .Lpool_810bfb60
	vadd.i8 d27, d27, d26
	vadd.i8 d28, d28, d26
	vldmia r8, {d6, d7, d8}
	vldmia sl, {d9, d10, d11}
	vtbl.8 d6, {d6, d7, d8}, d27
	vtbl.8 d7, {d7, d8}, d27
	vtbl.8 d8, {d8}, d27
	vtbl.8 d9, {d9, d10, d11}, d28
	vtbl.8 d10, {d10, d11}, d28
	vtbl.8 d11, {d11}, d28
	vtrn.32 d6, d9
	vtrn.32 d7, d10
	vtrn.32 d8, d11
	vshl.u32 d11, d9, d30
	vshl.u32 d12, d7, d30
	vshl.u32 d13, d10, d30
	vshl.u32 d14, d8, d30
	vshl.u32 d15, d6, d31
	vshl.u32 d16, d9, d31
	vshl.u32 d17, d7, d31
	vshl.u32 d18, d10, d31
	vorr d6, d15, d11
	vorr d7, d16, d12
	vorr d8, d17, d13
	vorr d9, d18, d14
	vdup.32 d10, d0[0]
	vdup.32 d11, d0[1]
	vdup.32 d12, d1[0]
	vdup.32 d13, d1[1]
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vand d10, d6, d10
	vand d11, d7, d11
	vand d12, d8, d12
	vand d13, d9, d13
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vcnt.8 d14, d10
	vcnt.8 d15, d11
	vcnt.8 d16, d12
	vcnt.8 d17, d13
	vcnt.8 d18, d6
	vcnt.8 d19, d7
	vcnt.8 d20, d8
	vcnt.8 d21, d9
	vpaddl.u8 q7, q7
	vpaddl.u8 q8, q8
	vpaddl.u8 q9, q9
	vpaddl.u8 q10, q10
	vpaddl.u16 q7, q7
	vpaddl.u16 q8, q8
	vpaddl.u16 q9, q9
	vpaddl.u16 q10, q10
	vadd.i32 d14, d14, d15
	vadd.i32 d16, d16, d17
	vadd.i32 d18, d18, d19
	vadd.i32 d20, d20, d21
	vadd.i32 d16, d14, d16
	vadd.i32 d20, d18, d20
	vmov sl, fp, d16
	vmov ip, lr, d20
	vneg.s32 d14, d6
	vneg.s32 d15, d7
	vneg.s32 d16, d8
	vneg.s32 d17, d9
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vbic d10, d10, d14
	vbic d11, d11, d15
	vbic d12, d12, d16
	vbic d13, d13, d17
	vdup.32 d14, d0[0]
	vdup.32 d15, d0[1]
	vdup.32 d16, d1[0]
	vdup.32 d17, d1[1]
	vorn d10, d10, d14
	vorn d11, d11, d15
	vorn d12, d12, d16
	vorn d13, d13, d17
	vceq.i32 d14, d6, #0
	vceq.i32 d15, d7, #0
	vceq.i32 d16, d8, #0
	vceq.i32 d17, d9, #0
	vceq.i32 d18, d10, #0
	vceq.i32 d19, d11, #0
	vceq.i32 d20, d12, #0
	vmov.i32 d21, #0x20
	vmov.i32 d25, #0x1f
	vclz.i32 d6, d6
	vclz.i32 d7, d7
	vclz.i32 d8, d8
	vclz.i32 d9, d9
	vclz.i32 d10, d10
	vclz.i32 d11, d11
	vclz.i32 d12, d12
	vclz.i32 d13, d13
	vsub.i32 d22, d25, d6
	vsub.i32 d23, d25, d7
	vsub.i32 d24, d25, d8
	vsub.i32 d25, d25, d9
	vorr d6, d14, d14
	vorr d7, d15, d15
	vorr d8, d16, d16
	vorr d9, d17, d17
	vbsl d6, d21, d22
	vbsl d7, d21, d23
	vbsl d8, d21, d24
	vbsl d9, d21, d25
	vand d21, d16, d17
	vand d22, d18, d19
	vand d25, d17, d8
	vand d26, d18, d11
	vand d23, d21, d15
	vand d24, d22, d20
	vadd.i32 d25, d25, d9
	vadd.i32 d26, d26, d10
	vand d27, d21, d7
	vand d28, d22, d12
	vand d29, d23, d6
	vand d30, d24, d13
	vadd.i32 d27, d27, d25
	vadd.i32 d28, d28, d26
	ldr r5, [sp, #0x7c]
	sub r6, r5, #0x80
	sub r5, r5, #1
	vdup.32 d7, r6
	vdup.32 d8, r5
	vadd.i32 d29, d29, d27
	vadd.i32 d30, d30, d28
	vadd.i32 d7, d29, d7
	vsub.i32 d8, d30, d8
	vcvt.f32.u32 d7, d7
	vcvt.f32.u32 d8, d8
	vadd.f32 d9, d7, d8
	vadd.f32 d10, d7, d4
	vrecpe.f32 d7, d9
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vmul.f32 d6, d10, d7
	vldr d15, .Lpool_810bfb60
	ldr r5, [r2]
	ldr r6, [r2, #4]
	vmov d31, r5, r6
	add r2, r2, #8
	vshl.i32 d22, d31, #5
	vshl.i32 d23, d31, #0xf
	vshl.i32 d24, d31, #0x19
	vshl.i32 d25, d31, #1
	vshl.i32 d26, d31, #0xb
	vshl.i32 d27, d31, #0x15
	vshr.u32 d28, d31, #0x1f
	vshl.i32 d29, d31, #0xa
	vshl.i32 d30, d31, #0x14
	vshl.i32 d31, d31, #0x1e
	vshr.u32 d22, d22, #0x1b
	vshr.u32 d23, d23, #0x1b
	vshr.u32 d24, d24, #0x1b
	vshr.u32 d25, d25, #0x1c
	vshr.u32 d26, d26, #0x1c
	vshr.u32 d27, d27, #0x1c
	vshr.u32 d29, d29, #0x1f
	vshr.u32 d30, d30, #0x1f
	vshr.u32 d31, d31, #0x1e
	vadd.i32 d19, d24, d27
	vadd.i32 d20, d22, d25
	vadd.i32 d21, d23, d26
	vadd.i32 d19, d19, d30
	vadd.i32 d20, d20, d28
	vadd.i32 d21, d21, d29
	vadd.i32 d19, d19, d20
	vadd.i32 d19, d19, d21
	vdup.32 d7, d5[1]
	vdup.32 d5, d5[0]
	vshl.i64 d17, d19, #0x20
	vadd.i32 d17, d17, d19
	vshl.i64 d18, d17, #0x20
	vadd.i32 d18, d18, d7
	vdup.32 d17, d17[1]
	vadd.i32 d7, d7, d17
	vmov d8, sl, fp
	vmov d9, ip, lr
	vmul.i32 d10, d19, d8
	vshl.i64 d11, d10, #0x20
	vadd.i32 d10, d10, d11
	vshl.i64 d11, d10, #0x20
	vmla.i32 d11, d19, d9
	vadd.i32 d11, d11, d5
	vdup.32 d10, d10[1]
	vadd.i32 d5, d5, d10
	vtrn.32 d5, d7
	vsub.i32 d10, d11, d19
	vceq.i32 d8, d9, d8
	vceq.i32 d7, d9, #0
	vbsl d8, d18, d11
	vbsl d7, d18, d10
	ldr r5, [sp, #0x64]
	ldr r6, [sp, #0x68]
	ldr r7, [sp, #0x6c]
	cmp sl, ip
	mov sl, r6
	moveq sl, r7
	cmp fp, lr
	mov fp, r6
	moveq fp, r7
	cmp ip, #0
	mov ip, r6
	moveq ip, r5
	cmp lr, #0
	mov lr, r6
	moveq lr, r5
	vmov r5, r6, d7
	vmov r7, r8, d8
	vshl.i32 d7, d7, #0x1d
	vshl.i32 d8, d8, #0x1d
	vshr.u32 d7, d7, #0x1d
	vshr.u32 d8, d8, #0x1d
	add sl, sl, r7, lsr #3
	add fp, fp, r8, lsr #3
	add ip, ip, r5, lsr #3
	add lr, lr, r6, lsr #3
	and r5, ip, #7
	and r6, lr, #7
	and r7, sl, #7
	and r8, fp, #7
	vdup.8 d16, r5
	vdup.8 d17, r6
	vdup.8 d18, r7
	vdup.8 d19, r8
	vadd.i8 d16, d16, d15
	vadd.i8 d17, d17, d15
	vadd.i8 d18, d18, d15
	vadd.i8 d19, d19, d15
	bic sl, sl, #7
	bic fp, fp, #7
	bic ip, ip, #7
	bic lr, lr, #7
	vldmia ip, {d9, d10, d11}
	vtbl.8 d9, {d9, d10, d11}, d16
	vtbl.8 d10, {d10, d11}, d16
	vldmia lr, {d11, d12, d13}
	vtbl.8 d11, {d11, d12, d13}, d17
	vtbl.8 d12, {d12, d13}, d17
	vldmia sl, {d13, d14, d15}
	vtbl.8 d13, {d13, d14, d15}, d18
	vtbl.8 d14, {d14, d15}, d18
	vldmia fp, {d15, d16, d17}
	vtbl.8 d15, {d15, d16, d17}, d19
	vtbl.8 d16, {d16, d17}, d19
	vtrn.32 d9, d11
	vtrn.32 d10, d12
	vtrn.32 d13, d15
	vtrn.32 d14, d16
	vmov.i32 d17, #0x20
	vsub.i32 d17, d7, d17
	vshl.u32 d9, d9, d7
	vshl.u32 d18, d11, d17
	vshl.u32 d11, d11, d7
	vshl.u32 d19, d10, d17
	vshl.u32 d10, d10, d7
	vshl.u32 d12, d12, d17
	vorr d9, d9, d18
	vorr d11, d11, d19
	vorr d10, d10, d12
	vmov.i32 d17, #0x20
	vsub.i32 d17, d8, d17
	vshl.u32 d13, d13, d8
	vshl.u32 d18, d15, d17
	vshl.u32 d15, d15, d8
	vshl.u32 d19, d14, d17
	vshl.u32 d14, d14, d8
	vshl.u32 d16, d16, d17
	vorr d13, d13, d18
	vorr d15, d15, d19
	vorr d14, d14, d16
	vmov.i32 d17, #0x20
	vsub.i32 d17, d20, d17
	vshl.u32 d12, d9, d20
	vshl.u32 d18, d11, d17
	vshl.u32 d19, d11, d20
	vshl.u32 d10, d10, d17
	vorr d11, d12, d18
	vorr d12, d19, d10
	vshl.u32 d16, d13, d20
	vshl.u32 d18, d15, d17
	vshl.u32 d19, d15, d20
	vshl.u32 d14, d14, d17
	vorr d15, d16, d18
	vorr d16, d19, d14
	vmov.i32 d17, #0x20
	vsub.i32 d17, d21, d17
	vshl.u32 d10, d11, d21
	vshl.u32 d14, d15, d21
	vshl.u32 d12, d12, d17
	vshl.u32 d16, d16, d17
	vorr d10, d10, d12
	vorr d14, d14, d16
	vshr.u32 d16, d9, #0x10
	vshr.u32 d17, d11, #0x10
	vshr.u32 d18, d10, #0x10
	vshr.u32 d19, d13, #0x10
	vshr.u32 d20, d15, #0x10
	vshr.u32 d21, d14, #0x10
	vshl.u32 d16, d16, d28
	vshl.u32 d17, d17, d29
	vshl.u32 d18, d18, d30
	vshl.u32 d19, d19, d28
	vshl.u32 d20, d20, d29
	vshl.u32 d21, d21, d30
	vshr.u32 d16, d16, #0x10
	vshr.u32 d17, d17, #0x10
	vshr.u32 d18, d18, #0x10
	vshr.u32 d19, d19, #0x10
	vshr.u32 d20, d20, #0x10
	vshr.u32 d21, d21, #0x10
	vsli.32 d16, d17, #1
	vsli.32 d19, d20, #1
	vsli.32 d16, d18, #2
	vsli.32 d19, d21, #2
	vshl.u32 d7, d9, d28
	vshl.u32 d8, d11, d29
	vshl.u32 d9, d10, d30
	vshl.u32 d10, d13, d28
	vshl.u32 d11, d15, d29
	vshl.u32 d12, d14, d30
	vmov sl, fp, d16
	vmov ip, lr, d19
	vmov.i32 d18, #0x20
	vsub.i32 d16, d25, d18
	vsub.i32 d17, d26, d18
	vsub.i32 d18, d27, d18
	vshl.u32 d13, d7, d16
	vshl.u32 d14, d8, d17
	vshl.u32 d15, d9, d18
	vshl.u32 d28, d10, d16
	vshl.u32 d29, d11, d17
	vshl.u32 d30, d12, d18
	vshl.u32 d7, d7, d25
	vshl.u32 d8, d8, d26
	vshl.u32 d9, d9, d27
	vshl.u32 d10, d10, d25
	vshl.u32 d11, d11, d26
	vshl.u32 d12, d12, d27
	vmov.i32 d18, #0x20
	vsub.i32 d16, d22, d18
	vsub.i32 d17, d23, d18
	vsub.i32 d18, d24, d18
	vshl.u32 d7, d7, d16
	vshl.u32 d8, d8, d17
	vshl.u32 d9, d9, d18
	vshl.u32 d10, d10, d16
	vshl.u32 d11, d11, d17
	vshl.u32 d12, d12, d18
	vceq.i32 d16, d25, #0
	vceq.i32 d17, d26, #0
	vceq.i32 d18, d27, #0
	vpush {d16, d17, d18}
	vmov.i32 d19, #1
	vmov.i32 d20, #0x80
	vsub.i32 d25, d25, d19
	vsub.i32 d26, d26, d19
	vsub.i32 d27, d27, d19
	vshl.u32 d25, d19, d25
	vshl.u32 d26, d19, d26
	vshl.u32 d27, d19, d27
	vsub.i32 d25, d20, d25
	vsub.i32 d26, d20, d26
	vsub.i32 d27, d20, d27
	vadd.i32 d13, d13, d25
	vadd.i32 d14, d14, d26
	vadd.i32 d15, d15, d27
	vadd.i32 d28, d28, d25
	vadd.i32 d29, d29, d26
	vadd.i32 d30, d30, d27
	vshl.i32 d13, d13, #0x17
	vshl.i32 d14, d14, #0x17
	vshl.i32 d15, d15, #0x17
	vshl.i32 d28, d28, #0x17
	vshl.i32 d29, d29, #0x17
	vshl.i32 d30, d30, #0x17
	vmov.i32 d21, #0x17
	vsub.i32 d19, d21, d22
	vsub.i32 d20, d21, d23
	vsub.i32 d21, d21, d24
	vshl.u32 d16, d7, d19
	vshl.u32 d17, d8, d20
	vshl.u32 d18, d9, d21
	vshl.u32 d19, d10, d19
	vshl.u32 d20, d11, d20
	vshl.u32 d21, d12, d21
	vorr d13, d13, d16
	vorr d14, d14, d17
	vorr d15, d15, d18
	vorr d28, d28, d19
	vorr d29, d29, d20
	vorr d30, d30, d21
	sbfx r5, sl, #0, #1
	sbfx r6, fp, #0, #1
	sbfx r7, ip, #0, #1
	sbfx r8, lr, #0, #1
	vmov d16, r5, r6
	vmov d19, r7, r8
	sbfx r5, sl, #1, #1
	sbfx r6, fp, #1, #1
	sbfx r7, ip, #1, #1
	sbfx r8, lr, #1, #1
	sbfx sl, sl, #2, #1
	sbfx fp, fp, #2, #1
	sbfx ip, ip, #2, #1
	sbfx lr, lr, #2, #1
	vmov d17, r5, r6
	vmov d20, r7, r8
	vmov d18, sl, fp
	vmov d21, ip, lr
	vsli.32 d13, d16, #0x1f
	vsli.32 d14, d17, #0x1f
	vsli.32 d15, d18, #0x1f
	vsli.32 d28, d19, #0x1f
	vsli.32 d29, d20, #0x1f
	vsli.32 d30, d21, #0x1f
	vpush {d13, d14, d15}
	vpush {d28, d29, d30}
	vshl.u32 d13, d16, d22
	vshl.u32 d14, d17, d23
	vshl.u32 d15, d18, d24
	vshl.u32 d28, d19, d22
	vshl.u32 d29, d20, d23
	vshl.u32 d30, d21, d24
	vorr d13, d13, d7
	vorr d14, d14, d8
	vorr d15, d15, d9
	vorr d28, d28, d10
	vorr d29, d29, d11
	vorr d30, d30, d12
	vcvt.f32.s32 d13, d13
	vcvt.f32.s32 d14, d14
	vcvt.f32.s32 d15, d15
	vcvt.f32.s32 d28, d28
	vcvt.f32.s32 d29, d29
	vcvt.f32.s32 d30, d30
	vceq.i32 d16, d22, #0
	vceq.i32 d17, d23, #0
	vceq.i32 d18, d24, #0
	vpush {d16, d17, d18}
	vmov.i32 d20, #0x20
	vmvn.i32 d21, #0
	vsub.i32 d22, d22, d20
	vsub.i32 d23, d23, d20
	vsub.i32 d24, d24, d20
	vshl.u32 d19, d21, d22
	vshl.u32 d20, d21, d23
	vshl.u32 d21, d21, d24
	vcvt.f32.u32 d19, d19
	vcvt.f32.u32 d20, d20
	vcvt.f32.u32 d21, d21
	vrecpe.f32 d16, d19
	vrecpe.f32 d17, d20
	vrecpe.f32 d18, d21
	vrecps.f32 d22, d16, d19
	vrecps.f32 d23, d17, d20
	vrecps.f32 d24, d18, d21
	vmul.f32 d16, d22, d16
	vmul.f32 d17, d23, d17
	vmul.f32 d18, d24, d18
	vrecps.f32 d22, d16, d19
	vrecps.f32 d23, d17, d20
	vrecps.f32 d24, d18, d21
	vmul.f32 d16, d22, d16
	vmul.f32 d17, d23, d17
	vmul.f32 d18, d24, d18
	vpop {d22, d23, d24}
	vbic d19, d16, d22
	vbic d20, d17, d23
	vbic d21, d18, d24
	vmul.f32 d13, d13, d19
	vmul.f32 d14, d14, d20
	vmul.f32 d15, d15, d21
	vmul.f32 d28, d28, d19
	vmul.f32 d29, d29, d20
	vmul.f32 d30, d30, d21
	vpop {d25, d26, d27}
	vpop {d22, d23, d24}
	vpop {d7, d8, d9}
	vorr d10, d7, d7
	vorr d11, d8, d8
	vorr d12, d9, d9
	vbsl d7, d13, d22
	vbsl d8, d14, d23
	vbsl d9, d15, d24
	vbsl d10, d28, d25
	vbsl d11, d29, d26
	vbsl d12, d30, d27
	vmov.f32 d30, #1.0
	vsub.f32 d28, d30, d6
	vmul.f32 d27, d7, d28
	vmul.f32 d29, d8, d28
	vmul.f32 d28, d9, d28
	vmla.f32 d27, d10, d6
	vmla.f32 d29, d11, d6
	vmla.f32 d28, d12, d6
	vtrn.32 d27, d29
	vtrn.32 d28, d30
	ldr r5, [sp, #0x80]
	ldrh r6, [r1]
	ldrh r7, [r1, #2]
	add sl, r6, r6, lsl #1
	add fp, r7, r7, lsl #1
	add r1, r1, #4
	add sl, r5, sl, lsl #4
	add fp, r5, fp, lsl #4
	subs r0, r0, #1
	vstmia sl, {d27, d28}
	vstmia fp, {d29, d30}
	bne .L_810bfb90
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	pop {r3}
.L_810c0418:
	bx lr
	.word 0xe320f000
	.size _Z26wpAnimDecodePackedAnimVec3jPKtPKjPKhS4_S4_S4_jjjPh, . - _Z26wpAnimDecodePackedAnimVec3jPKtPKjPKhS4_S4_S4_jjjPh

/* 0x810c0420..0x810c0798: _Z27wpAnimDecodePackedConstVec3jPKhPKtPKjPh */
	.p2align 2
	.global _Z27wpAnimDecodePackedConstVec3jPKhPKtPKjPh
	.type _Z27wpAnimDecodePackedConstVec3jPKhPKtPKjPh, %function
_Z27wpAnimDecodePackedConstVec3jPKhPKtPKjPh:
	cmp r0, #0
	add r0, r0, #1
	lsr r0, r0, #1
	beq .L_810c0774
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	ldr r3, [r3]
	vdup.32 d31, r3
	ldr r3, [sp, #0x64]
	vshl.i32 d22, d31, #5
	vshl.i32 d23, d31, #0xf
	vshl.i32 d24, d31, #0x19
	vshl.i32 d25, d31, #1
	vshl.i32 d26, d31, #0xb
	vshl.i32 d27, d31, #0x15
	vshr.u32 d28, d31, #0x1f
	vshl.i32 d29, d31, #0xa
	vshl.i32 d30, d31, #0x14
	vshl.i32 d31, d31, #0x1e
	vshr.u32 d22, d22, #0x1b
	vshr.u32 d23, d23, #0x1b
	vshr.u32 d24, d24, #0x1b
	vshr.u32 d25, d25, #0x1c
	vshr.u32 d26, d26, #0x1c
	vshr.u32 d27, d27, #0x1c
	vshr.u32 d29, d29, #0x1f
	vshr.u32 d30, d30, #0x1f
	vshr.u32 d31, d31, #0x1e
	vadd.i32 d19, d24, d27
	vadd.i32 d20, d22, d25
	vadd.i32 d21, d23, d26
	vadd.i32 d19, d19, d30
	vadd.i32 d20, d20, d28
	vadd.i32 d21, d21, d29
	vadd.i32 d19, d19, d20
	vadd.i32 d19, d19, d21
	vmov r5, r6, d19
	vmov.i32 d15, #1
	vmov.i32 d16, #0x80
	vsub.i32 d17, d25, d15
	vsub.i32 d18, d26, d15
	vsub.i32 d19, d27, d15
	vshl.u32 d17, d15, d17
	vshl.u32 d18, d15, d18
	vshl.u32 d19, d15, d19
	vsub.i32 d17, d16, d17
	vsub.i32 d18, d16, d18
	vsub.i32 d19, d16, d19
	vmov.i32 d16, #0x20
	vsub.i32 d14, d22, d16
	vsub.i32 d15, d23, d16
	vsub.i32 d16, d24, d16
	vmvn.i32 d13, #0
	vshl.u32 d14, d13, d14
	vshl.u32 d15, d13, d15
	vshl.u32 d16, d13, d16
	vcvt.f32.u32 d14, d14
	vcvt.f32.u32 d15, d15
	vcvt.f32.u32 d16, d16
	vrecpe.f32 d11, d14
	vrecpe.f32 d12, d15
	vrecpe.f32 d13, d16
	vrecps.f32 d8, d11, d14
	vrecps.f32 d9, d12, d15
	vrecps.f32 d10, d13, d16
	vmul.f32 d11, d11, d8
	vmul.f32 d12, d12, d9
	vmul.f32 d13, d13, d10
	vrecps.f32 d8, d11, d14
	vrecps.f32 d9, d12, d15
	vrecps.f32 d10, d13, d16
	vmul.f32 d11, d11, d8
	vmul.f32 d12, d12, d9
	vmul.f32 d13, d13, d10
	vceq.i32 d8, d22, #0
	vceq.i32 d9, d23, #0
	vceq.i32 d10, d24, #0
	vbic d14, d11, d8
	vbic d15, d12, d9
	vbic d16, d13, d10
	mov r6, #0
.L_810c0564:
	mov r7, r6
	add r8, r6, r5
	add r6, r6, r5, lsl #1
	and sl, r7, #7
	and fp, r8, #7
	add ip, r1, r7, lsr #3
	add lr, r1, r8, lsr #3
	vmov d12, sl, fp
	vmov.i32 d13, #0x20
	and sl, ip, #7
	and fp, lr, #7
	vsub.i32 d13, d12, d13
	bic ip, ip, #7
	bic lr, lr, #7
	vdup.8 d2, sl
	vdup.8 d3, fp
	vldr d4, .Lpool_810c0780
	vadd.i8 d2, d2, d4
	vadd.i8 d3, d3, d4
	vldmia ip, {d4, d5, d6}
	vldmia lr, {d7, d8, d9}
	vtbl.8 d4, {d4, d5, d6}, d2
	vtbl.8 d7, {d7, d8, d9}, d3
	vtbl.8 d5, {d5, d6}, d2
	vtbl.8 d8, {d8, d9}, d3
	vtrn.32 d4, d7
	vtrn.32 d5, d8
	vshl.u32 d3, d7, d13
	vshl.u32 d6, d5, d13
	vshl.u32 d8, d8, d13
	vmov.i32 d10, #0x20
	vshl.u32 d4, d4, d12
	vshl.u32 d7, d7, d12
	vshl.u32 d5, d5, d12
	vsub.i32 d10, d20, d10
	vorr d0, d4, d3
	vorr d7, d7, d6
	vorr d5, d5, d8
	vshl.u32 d3, d7, d10
	vshl.u32 d6, d5, d10
	vmov.i32 d10, #0x20
	vshl.u32 d4, d0, d20
	vshl.u32 d7, d7, d20
	vsub.i32 d10, d21, d10
	vorr d1, d4, d3
	vorr d7, d7, d6
	vshl.u32 d3, d7, d10
	vshl.u32 d4, d1, d21
	vorr d2, d3, d4
	vmov.i32 d11, #0x20
	vsub.i32 d9, d28, d11
	vsub.i32 d10, d29, d11
	vsub.i32 d11, d30, d11
	vshl.u32 d6, d0, d9
	vshl.u32 d7, d1, d10
	vshl.u32 d8, d2, d11
	vmov.i32 d11, #0x20
	vsub.i32 d9, d25, d11
	vsub.i32 d10, d26, d11
	vsub.i32 d11, d27, d11
	vshl.u32 d0, d0, d28
	vshl.u32 d1, d1, d29
	vshl.u32 d2, d2, d30
	vshl.u32 d3, d0, d9
	vshl.u32 d4, d1, d10
	vshl.u32 d5, d2, d11
	vmov.i32 d11, #0x20
	vsub.i32 d9, d22, d11
	vsub.i32 d10, d23, d11
	vsub.i32 d11, d24, d11
	vshl.u32 d0, d0, d25
	vshl.u32 d1, d1, d26
	vshl.u32 d2, d2, d27
	vshl.u32 d0, d0, d9
	vshl.u32 d1, d1, d10
	vshl.u32 d2, d2, d11
	vtst.32 d9, d6, d6
	vtst.32 d10, d7, d7
	vtst.32 d11, d8, d8
	vshl.u32 d9, d9, d22
	vshl.u32 d10, d10, d23
	vshl.u32 d11, d11, d24
	vorr d9, d9, d0
	vorr d10, d10, d1
	vorr d11, d11, d2
	vcvt.f32.s32 d9, d9
	vcvt.f32.s32 d10, d10
	vcvt.f32.s32 d11, d11
	vadd.i32 d3, d3, d17
	vadd.i32 d4, d4, d18
	vadd.i32 d5, d5, d19
	vshl.i32 d3, d3, #0x17
	vshl.i32 d4, d4, #0x17
	vshl.i32 d5, d5, #0x17
	vsli.32 d3, d6, #0x1f
	vsli.32 d4, d7, #0x1f
	vsli.32 d5, d8, #0x1f
	vmov.i32 d8, #0x17
	vmul.f32 d9, d9, d14
	vmul.f32 d10, d10, d15
	vmul.f32 d11, d11, d16
	vsub.i32 d6, d8, d22
	vsub.i32 d7, d8, d23
	vsub.i32 d8, d8, d24
	vshl.u32 d0, d0, d6
	vshl.u32 d1, d1, d7
	vshl.u32 d2, d2, d8
	vorr d3, d3, d0
	vorr d4, d4, d1
	vorr d5, d5, d2
	vceq.i32 d0, d25, #0
	vceq.i32 d1, d27, #0
	vceq.i32 d2, d26, #0
	vbsl d0, d9, d3
	vbsl d1, d11, d5
	vbsl d2, d10, d4
	vmov.f32 d3, #1.0
	vtrn.32 d0, d2
	vtrn.32 d1, d3
	ldrh sl, [r2]
	ldrh fp, [r2, #2]
	add sl, sl, sl, lsl #1
	add fp, fp, fp, lsl #1
	add r2, r2, #4
	add sl, r3, sl, lsl #4
	add fp, r3, fp, lsl #4
	subs r0, r0, #1
	vstmia sl, {d0, d1}
	vstmia fp, {d2, d3}
	bne .L_810c0564
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
.L_810c0774:
	bx lr
	.word 0xe320f000
	.word 0xe320f000
.Lpool_810c0780:
	.word 0x00010203
	.word 0x04050607
	.word 0xe320f000
	.word 0xe320f000
	.word 0x00010203
	.word 0x04050607
	.size _Z27wpAnimDecodePackedConstVec3jPKhPKtPKjPh, . - _Z27wpAnimDecodePackedConstVec3jPKhPKtPKjPh
	.p2align 3
.Lpool_810c0790:
	.word 0x00010203, 0x04050607

/* 0x810c0798..0x810c0d20: _Z29wpAnimDecodePackedAnimScalarsjPKtPKjPKhS4_S4_S4_jjjPh */
	.p2align 2
	.global _Z29wpAnimDecodePackedAnimScalarsjPKtPKjPKhS4_S4_S4_jjjPh
	.type _Z29wpAnimDecodePackedAnimScalarsjPKtPKjPKhS4_S4_S4_jjjPh, %function
_Z29wpAnimDecodePackedAnimScalarsjPKtPKjPKhS4_S4_S4_jjjPh:
	cmp r0, #0
	add r0, r0, #1
	lsr r0, r0, #1
	beq .L_810c0d10
	str r3, [sp, #-4]!
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	vdup.32 d4, d4[0]
	vmov.i32 d5, #0
	ldr r4, [sp, #0x74]
.L_810c07c0:
	ldr ip, [sp, #0x78]
	ldr sl, [sp, #0x70]
	add r5, r4, ip
	and r6, r4, #7
	and r7, r5, #7
	add r8, sl, r4, lsr #3
	add sl, sl, r5, lsr #3
	add r4, r4, ip, lsl #1
	vmov.i32 d30, #0x20
	vmov d31, r6, r7
	and r6, r8, #7
	and r7, sl, #7
	vsub.i32 d30, d31, d30
	bic r8, r8, #7
	bic sl, sl, #7
	vdup.8 d27, r6
	vdup.8 d28, r7
	vldr d26, .Lpool_810c0790
	vadd.i8 d27, d27, d26
	vadd.i8 d28, d28, d26
	vldmia r8, {d6, d7, d8}
	vldmia sl, {d9, d10, d11}
	vtbl.8 d6, {d6, d7, d8}, d27
	vtbl.8 d7, {d7, d8}, d27
	vtbl.8 d8, {d8}, d27
	vtbl.8 d9, {d9, d10, d11}, d28
	vtbl.8 d10, {d10, d11}, d28
	vtbl.8 d11, {d11}, d28
	vtrn.32 d6, d9
	vtrn.32 d7, d10
	vtrn.32 d8, d11
	vshl.u32 d11, d9, d30
	vshl.u32 d12, d7, d30
	vshl.u32 d13, d10, d30
	vshl.u32 d14, d8, d30
	vshl.u32 d15, d6, d31
	vshl.u32 d16, d9, d31
	vshl.u32 d17, d7, d31
	vshl.u32 d18, d10, d31
	vorr d6, d15, d11
	vorr d7, d16, d12
	vorr d8, d17, d13
	vorr d9, d18, d14
	vdup.32 d10, d0[0]
	vdup.32 d11, d0[1]
	vdup.32 d12, d1[0]
	vdup.32 d13, d1[1]
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vand d10, d6, d10
	vand d11, d7, d11
	vand d12, d8, d12
	vand d13, d9, d13
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vcnt.8 d14, d10
	vcnt.8 d15, d11
	vcnt.8 d16, d12
	vcnt.8 d17, d13
	vcnt.8 d18, d6
	vcnt.8 d19, d7
	vcnt.8 d20, d8
	vcnt.8 d21, d9
	vpaddl.u8 q7, q7
	vpaddl.u8 q8, q8
	vpaddl.u8 q9, q9
	vpaddl.u8 q10, q10
	vpaddl.u16 q7, q7
	vpaddl.u16 q8, q8
	vpaddl.u16 q9, q9
	vpaddl.u16 q10, q10
	vadd.i32 d14, d14, d15
	vadd.i32 d16, d16, d17
	vadd.i32 d18, d18, d19
	vadd.i32 d20, d20, d21
	vadd.i32 d16, d14, d16
	vadd.i32 d20, d18, d20
	vmov sl, fp, d16
	vmov ip, lr, d20
	vneg.s32 d14, d6
	vneg.s32 d15, d7
	vneg.s32 d16, d8
	vneg.s32 d17, d9
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vbic d10, d10, d14
	vbic d11, d11, d15
	vbic d12, d12, d16
	vbic d13, d13, d17
	vdup.32 d14, d0[0]
	vdup.32 d15, d0[1]
	vdup.32 d16, d1[0]
	vdup.32 d17, d1[1]
	vorn d10, d10, d14
	vorn d11, d11, d15
	vorn d12, d12, d16
	vorn d13, d13, d17
	vceq.i32 d14, d6, #0
	vceq.i32 d15, d7, #0
	vceq.i32 d16, d8, #0
	vceq.i32 d17, d9, #0
	vceq.i32 d18, d10, #0
	vceq.i32 d19, d11, #0
	vceq.i32 d20, d12, #0
	vmov.i32 d21, #0x20
	vmov.i32 d25, #0x1f
	vclz.i32 d6, d6
	vclz.i32 d7, d7
	vclz.i32 d8, d8
	vclz.i32 d9, d9
	vclz.i32 d10, d10
	vclz.i32 d11, d11
	vclz.i32 d12, d12
	vclz.i32 d13, d13
	vsub.i32 d22, d25, d6
	vsub.i32 d23, d25, d7
	vsub.i32 d24, d25, d8
	vsub.i32 d25, d25, d9
	vorr d6, d14, d14
	vorr d7, d15, d15
	vorr d8, d16, d16
	vorr d9, d17, d17
	vbsl d6, d21, d22
	vbsl d7, d21, d23
	vbsl d8, d21, d24
	vbsl d9, d21, d25
	vand d21, d16, d17
	vand d22, d18, d19
	vand d25, d17, d8
	vand d26, d18, d11
	vand d23, d21, d15
	vand d24, d22, d20
	vadd.i32 d25, d25, d9
	vadd.i32 d26, d26, d10
	vand d27, d21, d7
	vand d28, d22, d12
	vand d29, d23, d6
	vand d30, d24, d13
	vadd.i32 d27, d27, d25
	vadd.i32 d28, d28, d26
	ldr r5, [sp, #0x7c]
	sub r6, r5, #0x80
	sub r5, r5, #1
	vdup.32 d7, r6
	vdup.32 d8, r5
	vadd.i32 d29, d29, d27
	vadd.i32 d30, d30, d28
	vadd.i32 d7, d29, d7
	vsub.i32 d8, d30, d8
	vcvt.f32.u32 d7, d7
	vcvt.f32.u32 d8, d8
	vadd.f32 d9, d7, d8
	vadd.f32 d10, d7, d4
	vrecpe.f32 d7, d9
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vmul.f32 d6, d10, d7
	vldr d15, .Lpool_810c0790
	ldr r5, [r2]
	ldr r6, [r2, #4]
	vmov d31, r5, r6
	add r2, r2, #8
	vshl.i32 d30, d31, #1
	vshl.i32 d29, d31, #5
	vshr.u32 d31, d31, #0x1f
	vshr.u32 d30, d30, #0x1c
	vshr.u32 d29, d29, #0x1b
	vadd.i32 d28, d30, d31
	vadd.i32 d28, d28, d29
	vshl.i64 d27, d28, #0x20
	vadd.i32 d27, d27, d28
	vdup.32 d7, d5[1]
	vdup.32 d5, d5[0]
	vshl.i64 d26, d27, #0x20
	vadd.i32 d26, d26, d7
	vdup.32 d25, d27[1]
	vadd.i32 d7, d7, d25
	vmov d8, sl, fp
	vmov d9, ip, lr
	vmul.i32 d10, d8, d28
	vshl.i64 d11, d10, #0x20
	vadd.i32 d10, d10, d11
	vshl.i64 d11, d10, #0x20
	vmla.i32 d11, d9, d28
	vadd.i32 d11, d11, d5
	vsub.i32 d12, d11, d28
	vdup.32 d13, d10[1]
	vadd.i32 d5, d5, d13
	vtrn.32 d5, d7
	vceq.i32 d8, d9, d8
	vceq.i32 d7, d9, #0
	vbsl d8, d26, d11
	vbsl d7, d26, d12
	ldr r5, [sp, #0x64]
	ldr r6, [sp, #0x68]
	ldr r7, [sp, #0x6c]
	cmp sl, ip
	mov sl, r6
	moveq sl, r7
	cmp fp, lr
	mov fp, r6
	moveq fp, r7
	cmp ip, #0
	mov ip, r6
	moveq ip, r5
	cmp lr, #0
	mov lr, r6
	moveq lr, r5
	vmov r5, r6, d7
	vmov r7, r8, d8
	vshl.i32 d7, d7, #0x1d
	vshl.i32 d8, d8, #0x1d
	vshr.u32 d7, d7, #0x1d
	vshr.u32 d8, d8, #0x1d
	add sl, sl, r7, lsr #3
	add fp, fp, r8, lsr #3
	add ip, ip, r5, lsr #3
	add lr, lr, r6, lsr #3
	and r5, ip, #7
	and r6, lr, #7
	and r7, sl, #7
	and r8, fp, #7
	vdup.8 d16, r5
	vdup.8 d17, r6
	vdup.8 d18, r7
	vdup.8 d19, r8
	vadd.i8 d16, d16, d15
	vadd.i8 d17, d17, d15
	vadd.i8 d18, d18, d15
	vadd.i8 d19, d19, d15
	bic sl, sl, #7
	bic fp, fp, #7
	bic ip, ip, #7
	bic lr, lr, #7
	vldmia ip, {d9, d10}
	vtbl.8 d9, {d9, d10}, d16
	vldmia lr, {d10, d11}
	vtbl.8 d10, {d10, d11}, d17
	vldmia sl, {d11, d12}
	vtbl.8 d11, {d11, d12}, d18
	vldmia fp, {d12, d13}
	vtbl.8 d12, {d12, d13}, d19
	vmov.i32 d16, #0x20
	vsub.i32 d14, d7, d16
	vsub.i32 d16, d8, d16
	vtrn.32 d9, d10
	vtrn.32 d11, d12
	vshl.u32 d10, d10, d14
	vshl.u32 d12, d12, d16
	vshl.u32 d9, d9, d7
	vshl.u32 d11, d11, d8
	vorr d7, d9, d10
	vorr d8, d11, d12
	vmov.i32 d15, #0x20
	vsub.i32 d13, d31, d15
	vsub.i32 d14, d30, d15
	vsub.i32 d15, d29, d15
	vshl.u32 d11, d7, d13
	vshl.u32 d12, d8, d13
	vshl.u32 d7, d7, d31
	vshl.u32 d8, d8, d31
	vshl.u32 d9, d7, d14
	vshl.u32 d10, d8, d14
	vshl.u32 d7, d7, d30
	vshl.u32 d8, d8, d30
	vshl.u32 d7, d7, d15
	vshl.u32 d8, d8, d15
	vceq.i32 d31, d30, #0
	vmov.i32 d13, #1
	vmov.i32 d14, #0x80
	vsub.i32 d30, d30, d13
	vshl.u32 d30, d13, d30
	vsub.i32 d30, d14, d30
	vadd.i32 d13, d9, d30
	vadd.i32 d14, d10, d30
	vshl.i32 d13, d13, #0x17
	vshl.i32 d14, d14, #0x17
	vmov.i32 d16, #0x17
	vsub.i32 d16, d16, d29
	vshl.u32 d15, d7, d16
	vshl.u32 d16, d8, d16
	vorr d13, d13, d15
	vorr d14, d14, d16
	vsli.32 d13, d11, #0x1f
	vsli.32 d14, d12, #0x1f
	vtst.32 d11, d11, d11
	vtst.32 d12, d12, d12
	vshl.u32 d11, d11, d29
	vshl.u32 d12, d12, d29
	vorr d11, d11, d7
	vorr d12, d12, d8
	vcvt.f32.s32 d11, d11
	vcvt.f32.s32 d12, d12
	vceq.i32 d18, d29, #0
	vmov.i32 d19, #0x20
	vmvn.i32 d20, #0
	vsub.i32 d19, d29, d19
	vshl.u32 d19, d20, d19
	vcvt.f32.u32 d19, d19
	vrecpe.f32 d20, d19
	vrecps.f32 d21, d20, d19
	vmul.f32 d20, d20, d21
	vrecps.f32 d21, d20, d19
	vmul.f32 d20, d20, d21
	vbic d18, d20, d18
	vmul.f32 d11, d11, d18
	vmul.f32 d12, d12, d18
	vorr d30, d31, d31
	vbsl d31, d12, d14
	vbsl d30, d11, d13
	vmov.f32 d23, #1.0
	vmul.f32 d31, d31, d6
	vsub.f32 d23, d23, d6
	vmla.f32 d31, d30, d23
	vmov ip, lr, d31
	ldr r5, [sp, #0x80]
	ldrh r6, [r1]
	ldrh r7, [r1, #2]
	add r1, r1, #4
	add sl, r5, r6, lsl #2
	add fp, r5, r7, lsl #2
	subs r0, r0, #1
	str ip, [sl]
	str lr, [fp]
	bne .L_810c07c0
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	pop {r3}
.L_810c0d10:
	bx lr
	.word 0xe320f000
	.word 0xe320f000
	.word 0xe320f000
	.size _Z29wpAnimDecodePackedAnimScalarsjPKtPKjPKhS4_S4_S4_jjjPh, . - _Z29wpAnimDecodePackedAnimScalarsjPKtPKjPKhS4_S4_S4_jjjPh

/* 0x810c0d20..0x810c0ec8: _Z30wpAnimDecodePackedConstScalarsjPKhPKtPKjPh */
	.p2align 2
	.global _Z30wpAnimDecodePackedConstScalarsjPKhPKtPKjPh
	.type _Z30wpAnimDecodePackedConstScalarsjPKhPKtPKjPh, %function
_Z30wpAnimDecodePackedConstScalarsjPKhPKtPKjPh:
	cmp r0, #0
	add r0, r0, #1
	lsr r0, r0, #1
	beq .L_810c0ea4
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	ldr r3, [r3]
	ldr r4, [sp, #0x64]
	ubfx r5, r3, #0x1f, #1
	ubfx r6, r3, #0x1b, #4
	ubfx r7, r3, #0x16, #5
	vdup.32 d31, r5
	add r5, r5, r6
	vdup.32 d30, r6
	add r5, r5, r7
	vdup.32 d29, r7
	vmov.i32 d0, #1
	vmov.i32 d1, #0x80
	vsub.i32 d28, d30, d0
	vshl.u32 d28, d0, d28
	vsub.i32 d28, d1, d28
	vmov.i32 d27, #0x17
	vsub.i32 d27, d27, d29
	vmov.i32 d26, #0x20
	vsub.i32 d26, d29, d26
	vmvn.i32 d3, #0
	vshl.u32 d26, d3, d26
	vceq.i32 d2, d26, #0
	vcvt.f32.u32 d26, d26
	vrecpe.f32 d3, d26
	vrecps.f32 d4, d3, d26
	vmul.f32 d3, d3, d4
	vrecps.f32 d4, d3, d26
	vmul.f32 d3, d3, d4
	vbic d26, d3, d2
	vceq.i32 d25, d30, #0
	mov r6, #0
.L_810c0db4:
	mov r7, r6
	add r8, r6, r5
	add r6, r6, r5, lsl #1
	and sl, r7, #7
	and fp, r8, #7
	add ip, r1, r7, lsr #3
	add lr, r1, r8, lsr #3
	vmov d0, sl, fp
	vmov.i32 d1, #0x20
	and sl, ip, #7
	and fp, lr, #7
	vsub.i32 d1, d0, d1
	bic ip, ip, #7
	bic lr, lr, #7
	vdup.8 d3, sl
	vdup.8 d4, fp
	vldr d5, .Lpool_810c0eb0
	vadd.i8 d3, d3, d5
	vadd.i8 d4, d4, d5
	vldmia ip, {d5, d6}
	vldmia lr, {d7, d8}
	vtbl.8 d3, {d5, d6}, d3
	vtbl.8 d4, {d7, d8}, d4
	vtrn.32 d3, d4
	vshl.u32 d1, d4, d1
	vshl.u32 d0, d3, d0
	vorr d0, d0, d1
	vmov.i32 d4, #0x20
	vsub.i32 d2, d31, d4
	vsub.i32 d3, d30, d4
	vsub.i32 d4, d29, d4
	vshl.u32 d2, d0, d2
	vshl.u32 d0, d0, d31
	vshl.u32 d1, d0, d3
	vshl.u32 d0, d0, d30
	vshl.u32 d0, d0, d4
	vtst.32 d3, d2, d2
	vshl.u32 d3, d3, d29
	vorr d3, d3, d0
	vcvt.f32.s32 d3, d3
	vmul.f32 d3, d3, d26
	vadd.i32 d4, d1, d28
	vshl.i32 d4, d4, #0x17
	vshl.u32 d5, d0, d27
	vsli.32 d4, d2, #0x1f
	vorr d4, d4, d5
	vorr d6, d25, d25
	vbsl d6, d3, d4
	vmov ip, lr, d6
	ldrh sl, [r2]
	ldrh fp, [r2, #2]
	add r2, r2, #4
	add sl, r4, sl, lsl #2
	add fp, r4, fp, lsl #2
	subs r0, r0, #1
	str ip, [sl]
	str lr, [fp]
	bne .L_810c0db4
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
.L_810c0ea4:
	bx lr
	.word 0xe320f000
	.word 0xe320f000
.Lpool_810c0eb0:
	.word 0x00010203
	.word 0x04050607
	.word 0xe320f000
	.word 0xe320f000
	.word 0x00010203
	.word 0x04050607
	.size _Z30wpAnimDecodePackedConstScalarsjPKhPKtPKjPh, . - _Z30wpAnimDecodePackedConstScalarsjPKhPKtPKjPh
	.p2align 3
.Lpool_810c0ec0:
	.word 0x00010203, 0x04050607

/* 0x810c0ec8..0x810c15f0: _Z20wpAnimDecodeAnimQuatjPKtPKhS2_S2_S2_jjPh */
	.p2align 2
	.global _Z20wpAnimDecodeAnimQuatjPKtPKhS2_S2_S2_jjPh
	.type _Z20wpAnimDecodeAnimQuatjPKtPKhS2_S2_S2_jjPh, %function
_Z20wpAnimDecodeAnimQuatjPKtPKhS2_S2_S2_jjPh:
	cmp r0, #0
	add r0, r0, #1
	lsr r0, r0, #1
	beq .L_810c157c
	str r3, [sp, #-4]!
	str r2, [sp, #-4]!
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	ldr r2, [sp, #0x7c]
	mov r3, #0
	mov r4, #0
	mov r5, #0
	vdup.32 d4, d4[0]
	ldr lr, [sp, #0x78]
	sub ip, lr, #1
	sub lr, lr, #0x80
	vmov d5, ip, lr
.L_810c0f0c:
	ldr r6, [sp, #0x74]
	ldr r7, [sp, #0x70]
	mov sl, r3
	add fp, r3, r6
	add r3, r3, r6, lsl #1
	and ip, sl, #7
	and lr, fp, #7
	vmov.i32 d30, #0x20
	vmov d31, ip, lr
	add sl, r7, sl, lsr #3
	add fp, r7, fp, lsr #3
	vsub.i32 d30, d31, d30
	and ip, sl, #7
	and lr, fp, #7
	bic sl, sl, #7
	bic fp, fp, #7
	vdup.8 d27, ip
	vdup.8 d28, lr
	vldmia sl, {d6, d7, d8}
	vldmia fp, {d9, d10, d11}
	vldr d26, .Lpool_810c0ec0
	vadd.i8 d27, d27, d26
	vadd.i8 d28, d28, d26
	vtbl.8 d6, {d6, d7, d8}, d27
	vtbl.8 d7, {d7, d8}, d27
	vtbl.8 d8, {d8}, d27
	vtbl.8 d9, {d9, d10, d11}, d28
	vtbl.8 d10, {d10, d11}, d28
	vtbl.8 d11, {d11}, d28
	vtrn.32 d6, d9
	vtrn.32 d7, d10
	vtrn.32 d8, d11
	vshl.u32 d11, d9, d30
	vshl.u32 d12, d7, d30
	vshl.u32 d13, d10, d30
	vshl.u32 d14, d8, d30
	vshl.u32 d15, d6, d31
	vshl.u32 d16, d9, d31
	vshl.u32 d17, d7, d31
	vshl.u32 d18, d10, d31
	vorr d6, d15, d11
	vorr d7, d16, d12
	vorr d8, d17, d13
	vorr d9, d18, d14
	vdup.32 d10, d0[0]
	vdup.32 d11, d0[1]
	vdup.32 d12, d1[0]
	vdup.32 d13, d1[1]
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vand d10, d6, d10
	vand d11, d7, d11
	vand d12, d8, d12
	vand d13, d9, d13
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vcnt.8 d14, d10
	vcnt.8 d15, d11
	vcnt.8 d16, d12
	vcnt.8 d17, d13
	vcnt.8 d18, d6
	vcnt.8 d19, d7
	vcnt.8 d20, d8
	vcnt.8 d21, d9
	vpaddl.u8 q7, q7
	vpaddl.u8 q8, q8
	vpaddl.u8 q9, q9
	vpaddl.u8 q10, q10
	vpaddl.u16 q7, q7
	vpaddl.u16 q8, q8
	vpaddl.u16 q9, q9
	vpaddl.u16 q10, q10
	vadd.i32 d14, d14, d15
	vadd.i32 d16, d16, d17
	vadd.i32 d18, d18, d19
	vadd.i32 d20, d20, d21
	vadd.i32 d16, d14, d16
	vadd.i32 d20, d18, d20
	vmov sl, fp, d16
	vmov ip, lr, d20
	vneg.s32 d14, d6
	vneg.s32 d15, d7
	vneg.s32 d16, d8
	vneg.s32 d17, d9
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vbic d10, d10, d14
	vbic d11, d11, d15
	vbic d12, d12, d16
	vbic d13, d13, d17
	vdup.32 d14, d0[0]
	vdup.32 d15, d0[1]
	vdup.32 d16, d1[0]
	vdup.32 d17, d1[1]
	vorn d10, d10, d14
	vorn d11, d11, d15
	vorn d12, d12, d16
	vorn d13, d13, d17
	vceq.i32 d14, d6, #0
	vceq.i32 d15, d7, #0
	vceq.i32 d16, d8, #0
	vceq.i32 d17, d9, #0
	vceq.i32 d18, d10, #0
	vceq.i32 d19, d11, #0
	vceq.i32 d20, d12, #0
	vmov.i32 d21, #0x20
	vmov.i32 d25, #0x1f
	vclz.i32 d6, d6
	vclz.i32 d7, d7
	vclz.i32 d8, d8
	vclz.i32 d9, d9
	vclz.i32 d10, d10
	vclz.i32 d11, d11
	vclz.i32 d12, d12
	vclz.i32 d13, d13
	vsub.i32 d22, d25, d6
	vsub.i32 d23, d25, d7
	vsub.i32 d24, d25, d8
	vsub.i32 d25, d25, d9
	vorr d6, d14, d14
	vorr d7, d15, d15
	vorr d8, d16, d16
	vorr d9, d17, d17
	vbsl d6, d21, d22
	vbsl d7, d21, d23
	vbsl d8, d21, d24
	vbsl d9, d21, d25
	vand d21, d16, d17
	vand d22, d18, d19
	vand d25, d17, d8
	vand d26, d18, d11
	vand d23, d21, d15
	vand d24, d22, d20
	vadd.i32 d25, d25, d9
	vadd.i32 d26, d26, d10
	vand d27, d21, d7
	vand d28, d22, d12
	vand d29, d23, d6
	vand d30, d24, d13
	vadd.i32 d27, d27, d25
	vadd.i32 d28, d28, d26
	vdup.32 d7, d5[1]
	vdup.32 d8, d5[0]
	vadd.i32 d29, d29, d27
	vadd.i32 d30, d30, d28
	vadd.i32 d7, d29, d7
	vsub.i32 d8, d30, d8
	vcvt.f32.u32 d7, d7
	vcvt.f32.u32 d8, d8
	vadd.f32 d9, d7, d8
	vadd.f32 d10, d7, d4
	vrecpe.f32 d7, d9
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vmul.f32 d6, d10, d7
	mov r6, ip
	add r7, lr, sl
	lsl r6, r6, #1
	lsl r7, r7, #1
	add r6, r6, r6, lsl #1
	add r7, r7, r7, lsl #1
	add r6, r6, r4
	add r7, r7, r4
	ldr r8, [sp, #0x68]
	add r6, r6, r8
	add r7, r7, r8
	add r8, sl, fp
	add r4, r4, r8, lsl #1
	add r4, r4, r8, lsl #2
	ldr r8, [sp, #0x6c]
	cmp sl, ip
	mov sl, r6
	addeq sl, r8, r5
	add r8, r8, #6
	cmp fp, lr
	mov fp, r7
	addeq fp, r8, r5
	ldr r8, [sp, #0x64]
	cmp ip, #0
	sub ip, r6, #6
	addeq ip, r8, r5
	add r8, r8, #6
	cmp lr, #0
	sub lr, r7, #6
	addeq lr, r8, r5
	add r5, r5, #0xc
	and r6, ip, #7
	and r7, lr, #7
	bic ip, ip, #7
	bic lr, lr, #7
	vdup.8 d28, r6
	vdup.8 d29, r7
	and r6, sl, #7
	and r7, fp, #7
	bic sl, sl, #7
	bic fp, fp, #7
	vdup.8 d30, r6
	vdup.8 d31, r7
	vldr d27, .Lpool_810c1580
	vadd.i8 d28, d28, d27
	vadd.i8 d29, d29, d27
	vadd.i8 d30, d30, d27
	vadd.i8 d31, d31, d27
	vldmia ip, {d7, d8, d9}
	vldmia lr, {d10, d11, d12}
	vldmia sl, {d13, d14, d15}
	vldmia fp, {d16, d17, d18}
	vtbl.8 d20, {d7, d8, d9}, d28
	vtbl.8 d21, {d8, d9}, d28
	vtbl.8 d22, {d10, d11, d12}, d29
	vtbl.8 d23, {d11, d12}, d29
	vtbl.8 d24, {d13, d14, d15}, d30
	vtbl.8 d25, {d14, d15}, d30
	vtbl.8 d26, {d16, d17, d18}, d31
	vtbl.8 d27, {d17, d18}, d31
	vldr d28, .Lpool_810c1590
	vldr d29, .Lpool_810c1588
	vtbl.8 d11, {d20, d21, d22, d23}, d28
	vtbl.8 d15, {d24, d25, d26, d27}, d28
	vtbl.8 d8, {d20, d21, d22, d23}, d29
	vtbl.8 d12, {d24, d25, d26, d27}, d29
	vshr.u32 d9, d11, #0x11
	vshr.u32 d13, d15, #0x11
	vshl.i32 d10, d11, #0xf
	vshl.i32 d14, d15, #0xf
	vshl.i32 d11, d11, #0x1e
	vshl.i32 d15, d15, #0x1e
	vshr.u32 d10, d10, #0x11
	vshr.u32 d14, d14, #0x11
	vshr.u32 d11, d11, #0x1e
	vshr.u32 d15, d15, #0x1e
	vcvt.f32.u32 d8, d8
	vcvt.f32.u32 d9, d9
	vcvt.f32.u32 d10, d10
	vcvt.f32.u32 d12, d12
	vcvt.f32.u32 d13, d13
	vcvt.f32.u32 d14, d14
	vldr d22, .Lpool_810c15e0
	vldr d16, .Lpool_810c15d8
	vldr d17, .Lpool_810c15d8
	vldr d18, .Lpool_810c15d8
	vldr d19, .Lpool_810c15d8
	vldr d20, .Lpool_810c15d8
	vldr d21, .Lpool_810c15d8
	vmla.f32 d16, d8, d22
	vmla.f32 d17, d12, d22
	vmla.f32 d18, d9, d22
	vmla.f32 d19, d13, d22
	vmla.f32 d20, d10, d22
	vmla.f32 d21, d14, d22
	vmov.i32 d28, #0
	vmov.i32 d29, #1
	vmov.i32 d30, #2
	vmov.i32 d31, #3
	vceq.i32 d8, d11, d28
	vceq.i32 d12, d15, d28
	vceq.i32 d10, d11, d29
	vceq.i32 d14, d15, d29
	vceq.i32 d9, d11, d30
	vceq.i32 d13, d15, d30
	vceq.i32 d11, d11, d31
	vceq.i32 d15, d15, d31
	vorr d28, d8, d8
	vorr d30, d12, d12
	vorr d29, d11, d11
	vorr d31, d15, d15
	vmov.f32 d22, #1.0
	vmov.f32 d23, #1.0
	vmls.f32 d22, d16, d16
	vmls.f32 d23, d17, d17
	vmls.f32 d22, d18, d18
	vmls.f32 d23, d19, d19
	vmls.f32 d22, d20, d20
	vmls.f32 d23, d21, d21
	vrsqrte.f32 d24, d22
	vrsqrte.f32 d25, d23
	vmul.f32 d26, d24, d24
	vmul.f32 d27, d25, d25
	vrsqrts.f32 d26, d26, d22
	vrsqrts.f32 d27, d27, d23
	vmul.f32 d24, d24, d26
	vmul.f32 d25, d25, d27
	vmul.f32 d26, d24, d24
	vmul.f32 d27, d25, d25
	vrsqrts.f32 d26, d26, d22
	vrsqrts.f32 d27, d27, d23
	vmul.f32 d24, d24, d26
	vmul.f32 d25, d25, d27
	vmul.f32 d22, d22, d24
	vmul.f32 d23, d23, d25
	vbsl d28, d16, d18
	vbsl d30, d17, d19
	vbsl d29, d20, d18
	vbsl d31, d21, d19
	vbsl d8, d22, d16
	vbsl d12, d23, d17
	vbsl d10, d22, d28
	vbsl d14, d23, d30
	vbsl d9, d22, d29
	vbsl d13, d23, d31
	vbsl d11, d22, d20
	vbsl d15, d23, d21
	vmul.f32 d31, d8, d12
	vmla.f32 d31, d10, d14
	vmla.f32 d31, d9, d13
	vmla.f32 d31, d11, d15
	vshr.u32 d7, d31, #0x1f
	vabs.f32 d31, d31
	vshl.i32 d7, d7, #0x1f
	veor d8, d8, d7
	veor d10, d10, d7
	veor d9, d9, d7
	veor d11, d11, d7
	add r6, pc, #0x170
	vldmia r6, {d16, d17, d18, d19}
	vmul.f32 d19, d19, d31
	vmls.f32 d18, d19, d31
	vmls.f32 d17, d18, d31
	vmls.f32 d16, d17, d31
	vmov.f32 d20, #1.0
	vsub.f32 d20, d20, d31
	vrsqrte.f32 d21, d20
	vmul.f32 d22, d21, d21
	vrsqrts.f32 d22, d22, d20
	vmul.f32 d21, d21, d22
	vmul.f32 d22, d21, d21
	vrsqrts.f32 d22, d22, d20
	vmul.f32 d20, d21, d22
	vmls.f32 d20, d20, d31
	vmul.f32 d7, d16, d20
	add r6, pc, #0x14c
	vldmia r6, {d16, d17, d18, d19}
	vldmia r6, {d21, d22, d23, d24}
	vldmia r6, {d26, d27, d28, d29}
	vorr d30, d7, d7
	vmul.f32 d25, d7, d6
	vmls.f32 d30, d30, d6
	vmul.f32 d20, d7, d7
	vmul.f32 d25, d25, d25
	vmul.f32 d30, d30, d30
	vmla.f32 d18, d19, d20
	vmla.f32 d23, d24, d25
	vmla.f32 d28, d29, d30
	vmla.f32 d17, d18, d20
	vmla.f32 d22, d23, d25
	vmla.f32 d27, d28, d30
	vorr d23, d7, d7
	vmul.f32 d18, d7, d6
	vmls.f32 d23, d23, d6
	vmla.f32 d16, d17, d20
	vmla.f32 d21, d22, d25
	vmla.f32 d26, d27, d30
	vmov.f32 d19, #1.0
	vmov.f32 d24, #1.0
	vmov.f32 d29, #1.0
	vmla.f32 d19, d16, d20
	vmla.f32 d24, d21, d25
	vmla.f32 d29, d26, d30
	vmul.f32 d16, d19, d7
	vmul.f32 d21, d24, d18
	vmul.f32 d26, d29, d23
	vrecpe.f32 d17, d16
	vrecps.f32 d18, d17, d16
	vmul.f32 d17, d17, d18
	vrecps.f32 d18, d17, d16
	vmul.f32 d19, d17, d18
	vmul.f32 d26, d26, d19
	vmul.f32 d21, d21, d19
	vldr d18, .Lpool_810c15e8
	vcgt.f32 d17, d31, d18
	vcgt.f32 d18, d31, d18
	vmov.f32 d16, #1.0
	vsub.f32 d16, d16, d6
	vbsl d17, d16, d26
	vbsl d18, d6, d21
	vmul.f32 d8, d8, d17
	vmul.f32 d10, d10, d17
	vmul.f32 d9, d9, d17
	vmul.f32 d11, d11, d17
	vmla.f32 d8, d12, d18
	vmla.f32 d10, d14, d18
	vmla.f32 d9, d13, d18
	vmla.f32 d11, d15, d18
	ldrh sl, [r1]
	ldrh fp, [r1, #2]
	add r1, r1, #4
	add sl, sl, sl, lsl #1
	add fp, fp, fp, lsl #1
	add sl, r2, sl, lsl #4
	add fp, r2, fp, lsl #4
	vtrn.32 d8, d10
	vtrn.32 d9, d11
	vstmia sl, {d8, d9}
	vstmia fp, {d10, d11}
	subs r0, r0, #1
	bne .L_810c0f0c
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	pop {r2}
	pop {r3}
.L_810c157c:
	bx lr
.Lpool_810c1580:
	.word 0x03020100
	.word 0x07060504
.Lpool_810c1588:
	.word 0x80800001
	.word 0x80801011
.Lpool_810c1590:
	.word 0x02030405
	.word 0x12131415
	.word 0x3fc90fda
	.word 0x3fc90fda
	.word 0x3e5bbfca
	.word 0x3e5bbfca
	.word 0x3db63a9e
	.word 0x3db63a9e
	.word 0x3d4d8392
	.word 0x3d4d8392
	.word 0xbe2aaaab
	.word 0xbe2aaaab
	.word 0x3c088887
	.word 0x3c088887
	.word 0xb9500c03
	.word 0xb9500c03
	.word 0x3638b94f
	.word 0x3638b94f
.Lpool_810c15d8:
	.word 0xbf3504f3
	.word 0xbf3504f3
.Lpool_810c15e0:
	.word 0x3835065d
	.word 0x3835065d
.Lpool_810c15e8:
	.word 0x3f7fbe77
	.word 0x3f7fbe77
	.size _Z20wpAnimDecodeAnimQuatjPKtPKhS2_S2_S2_jjPh, . - _Z20wpAnimDecodeAnimQuatjPKtPKhS2_S2_S2_jjPh

/* 0x810c15f0..0x810c1900: _Z21wpAnimDecodeConstQuatjPKhPKtPh */
	.p2align 2
	.global _Z21wpAnimDecodeConstQuatjPKhPKtPh
	.type _Z21wpAnimDecodeConstQuatjPKhPKtPh, %function
_Z21wpAnimDecodeConstQuatjPKhPKtPh:
	cmp r0, #0
	add r0, r0, #7
	lsr r0, r0, #3
	beq .L_810c1864
	push {r4, r5, r6, r7, r8, sl, fp}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	add r8, pc, #0x260
	add sl, pc, #0x29c
	add fp, pc, #0x2d8
.L_810c1614:
	subs r0, r0, #1
	vldr d0, [fp]
	vldmia r8, {d2, d3, d4, d5, d6, d7, d8, d9}
	vldmia r1!, {d26, d27, d28, d29, d30, d31}
	vtbl.8 d23, {d28, d29, d30, d31}, d9
	vtbl.8 d22, {d28, d29, d30, d31}, d8
	vtbl.8 d21, {d26, d27, d28, d29}, d7
	vtbl.8 d20, {d26, d27, d28, d29}, d6
	vtbl.8 d19, {d28, d29, d30, d31}, d5
	vtbl.8 d18, {d28, d29, d30, d31}, d4
	vtbl.8 d17, {d26, d27, d28, d29}, d3
	vtbl.8 d16, {d26, d27, d28, d29}, d2
	vshl.i32 q7, q11, #0x1e
	vshl.i32 q6, q10, #0x1e
	vshr.u32 q7, q7, #0x1e
	vshr.u32 q6, q6, #0x1e
	vshl.i32 q13, q11, #0xf
	vshl.i32 q12, q10, #0xf
	vshr.u32 q13, q13, #0x11
	vshr.u32 q12, q12, #0x11
	vshr.u32 q11, q11, #0x11
	vshr.u32 q10, q10, #0x11
	vcvt.f32.u32 q15, q13
	vcvt.f32.u32 q14, q12
	vcvt.f32.u32 q5, q11
	vcvt.f32.u32 q4, q10
	vcvt.f32.u32 q3, q9
	vcvt.f32.u32 q2, q8
	vdup.32 q13, d0[1]
	vdup.32 q12, d0[1]
	vdup.32 q11, d0[1]
	vdup.32 q10, d0[1]
	vdup.32 q9, d0[1]
	vdup.32 q8, d0[1]
	vmla.f32 q13, q15, d0[0]
	vmla.f32 q12, q14, d0[0]
	vmla.f32 q11, q5, d0[0]
	vmla.f32 q10, q4, d0[0]
	vmla.f32 q9, q3, d0[0]
	vmla.f32 q8, q2, d0[0]
	vmov.f32 q15, #1.0
	vmov.f32 q14, #1.0
	vmls.f32 q15, q13, q13
	vmls.f32 q14, q12, q12
	vmls.f32 q15, q11, q11
	vmls.f32 q14, q10, q10
	vmls.f32 q15, q9, q9
	vmls.f32 q14, q8, q8
	vrsqrte.f32 q5, q15
	vrsqrte.f32 q4, q14
	vmul.f32 q3, q5, q5
	vmul.f32 q2, q4, q4
	vrsqrts.f32 q3, q3, q15
	vrsqrts.f32 q2, q2, q14
	vmul.f32 q5, q5, q3
	vmul.f32 q4, q4, q2
	vmul.f32 q3, q5, q5
	vmul.f32 q2, q4, q4
	vrsqrts.f32 q3, q3, q15
	vrsqrts.f32 q2, q2, q14
	vmul.f32 q5, q5, q3
	vmul.f32 q4, q4, q2
	vmul.f32 q15, q15, q5
	vmul.f32 q14, q14, q4
	vtrn.32 q8, q10
	vtrn.32 q12, q14
	vswp d17, d24
	vswp d21, d28
	vtrn.32 q9, q11
	vtrn.32 q13, q15
	vswp d19, d26
	vswp d23, d30
	vmov.32 r4, d12[0]
	vmov.32 r5, d12[1]
	vmov.32 r6, d13[0]
	vmov.32 r7, d13[1]
	add r4, sl, r4, lsl #4
	add r5, sl, r5, lsl #4
	add r6, sl, r6, lsl #4
	add r7, sl, r7, lsl #4
	vldmia r4, {d0, d1}
	vldmia r5, {d2, d3}
	vldmia r6, {d4, d5}
	vldmia r7, {d6, d7}
	vmov.32 r4, d14[0]
	vmov.32 r5, d14[1]
	vmov.32 r6, d15[0]
	vmov.32 r7, d15[1]
	add r4, sl, r4, lsl #4
	add r5, sl, r5, lsl #4
	add r6, sl, r6, lsl #4
	add r7, sl, r7, lsl #4
	vldmia r4, {d8, d9}
	vldmia r5, {d10, d11}
	vldmia r6, {d12, d13}
	vldmia r7, {d14, d15}
	vtbl.8 d0, {d16, d17}, d0
	vtbl.8 d1, {d16, d17}, d1
	vtbl.8 d2, {d20, d21}, d2
	vtbl.8 d3, {d20, d21}, d3
	vtbl.8 d4, {d24, d25}, d4
	vtbl.8 d5, {d24, d25}, d5
	vtbl.8 d6, {d28, d29}, d6
	vtbl.8 d7, {d28, d29}, d7
	vtbl.8 d8, {d18, d19}, d8
	vtbl.8 d9, {d18, d19}, d9
	vtbl.8 d10, {d22, d23}, d10
	vtbl.8 d11, {d22, d23}, d11
	vtbl.8 d12, {d26, d27}, d12
	vtbl.8 d13, {d26, d27}, d13
	vtbl.8 d14, {d30, d31}, d14
	vtbl.8 d15, {d30, d31}, d15
	ldrh r4, [r2]
	ldrh r5, [r2, #2]
	ldrh r6, [r2, #4]
	ldrh r7, [r2, #6]
	add r4, r4, r4, lsl #1
	add r5, r5, r5, lsl #1
	add r6, r6, r6, lsl #1
	add r7, r7, r7, lsl #1
	add r4, r3, r4, lsl #4
	add r5, r3, r5, lsl #4
	add r6, r3, r6, lsl #4
	add r7, r3, r7, lsl #4
	vstmia r4, {d0, d1}
	vstmia r5, {d2, d3}
	vstmia r6, {d4, d5}
	vstmia r7, {d6, d7}
	ldrh r4, [r2, #8]
	ldrh r5, [r2, #0xa]
	ldrh r6, [r2, #0xc]
	ldrh r7, [r2, #0xe]
	add r2, r2, #0x10
	add r4, r4, r4, lsl #1
	add r5, r5, r5, lsl #1
	add r6, r6, r6, lsl #1
	add r7, r7, r7, lsl #1
	add r4, r3, r4, lsl #4
	add r5, r3, r5, lsl #4
	add r6, r3, r6, lsl #4
	add r7, r3, r7, lsl #4
	vstmia r4, {d8, d9}
	vstmia r5, {d10, d11}
	vstmia r6, {d12, d13}
	vstmia r7, {d14, d15}
	bne .L_810c1614
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp}
.L_810c1864:
	bx lr
	.word 0xe320f000
	.word 0xe320f000
	.word 0xffff0001
	.word 0xffff0607
	.word 0xffff0c0d
	.word 0xffff1213
	.word 0xffff0809
	.word 0xffff0e0f
	.word 0xffff1415
	.word 0xffff1a1b
	.word 0x02030405
	.word 0x08090a0b
	.word 0x0e0f1011
	.word 0x14151617
	.word 0x0a0b0c0d
	.word 0x10111213
	.word 0x16171819
	.word 0x1c1d1e1f
	.word 0x0f0e0d0c
	.word 0x03020100
	.word 0x07060504
	.word 0x0b0a0908
	.word 0x03020100
	.word 0x0f0e0d0c
	.word 0x07060504
	.word 0x0b0a0908
	.word 0x03020100
	.word 0x07060504
	.word 0x0f0e0d0c
	.word 0x0b0a0908
	.word 0x03020100
	.word 0x07060504
	.word 0x0b0a0908
	.word 0x0f0e0d0c
	.word 0x3835065d
	.word 0xbf3504f3
	.word 0x3835065d
	.word 0xbf3504f3
	.size _Z21wpAnimDecodeConstQuatjPKhPKtPh, . - _Z21wpAnimDecodeConstQuatjPKhPKtPh

/* 0x810c1900..0x810c1d60: _Z20wpAnimDecodeAnimVec3jPKtPKfS2_S2_PKhjjjPh */
	.p2align 2
	.global _Z20wpAnimDecodeAnimVec3jPKtPKfS2_S2_PKhjjjPh
	.type _Z20wpAnimDecodeAnimVec3jPKtPKfS2_S2_PKhjjjPh, %function
_Z20wpAnimDecodeAnimVec3jPKtPKfS2_S2_PKhjjjPh:
	cmp r0, #0
	add r0, r0, #1
	lsr r0, r0, #1
	beq .L_810c1d44
	str r3, [sp, #-4]!
	str r2, [sp, #-4]!
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	ldr r2, [sp, #0x80]
	ldr r3, [sp, #0x74]
	mov r4, #0
	mov r5, #0
	vdup.32 d4, d4[0]
	ldr lr, [sp, #0x7c]
	sub ip, lr, #1
	sub lr, lr, #0x80
	vmov d5, ip, lr
.L_810c1944:
	ldr r6, [sp, #0x78]
	ldr r7, [sp, #0x70]
	mov sl, r3
	add fp, r3, r6
	add r3, r3, r6, lsl #1
	and ip, sl, #7
	and lr, fp, #7
	vmov.i32 d30, #0x20
	vmov d31, ip, lr
	add sl, r7, sl, lsr #3
	add fp, r7, fp, lsr #3
	vsub.i32 d30, d31, d30
	and ip, sl, #7
	and lr, fp, #7
	bic sl, sl, #7
	bic fp, fp, #7
	vdup.8 d27, ip
	vdup.8 d28, lr
	vldmia sl, {d6, d7, d8}
	vldmia fp, {d9, d10, d11}
	vldr d26, .Lpool_810c1d50
	vadd.i8 d27, d27, d26
	vadd.i8 d28, d28, d26
	vtbl.8 d6, {d6, d7, d8}, d27
	vtbl.8 d7, {d7, d8}, d27
	vtbl.8 d8, {d8}, d27
	vtbl.8 d9, {d9, d10, d11}, d28
	vtbl.8 d10, {d10, d11}, d28
	vtbl.8 d11, {d11}, d28
	vtrn.32 d6, d9
	vtrn.32 d7, d10
	vtrn.32 d8, d11
	vshl.u32 d11, d9, d30
	vshl.u32 d12, d7, d30
	vshl.u32 d13, d10, d30
	vshl.u32 d14, d8, d30
	vshl.u32 d15, d6, d31
	vshl.u32 d16, d9, d31
	vshl.u32 d17, d7, d31
	vshl.u32 d18, d10, d31
	vorr d6, d15, d11
	vorr d7, d16, d12
	vorr d8, d17, d13
	vorr d9, d18, d14
	vdup.32 d10, d0[0]
	vdup.32 d11, d0[1]
	vdup.32 d12, d1[0]
	vdup.32 d13, d1[1]
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vand d10, d6, d10
	vand d11, d7, d11
	vand d12, d8, d12
	vand d13, d9, d13
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vcnt.8 d14, d10
	vcnt.8 d15, d11
	vcnt.8 d16, d12
	vcnt.8 d17, d13
	vcnt.8 d18, d6
	vcnt.8 d19, d7
	vcnt.8 d20, d8
	vcnt.8 d21, d9
	vpaddl.u8 q7, q7
	vpaddl.u8 q8, q8
	vpaddl.u8 q9, q9
	vpaddl.u8 q10, q10
	vpaddl.u16 q7, q7
	vpaddl.u16 q8, q8
	vpaddl.u16 q9, q9
	vpaddl.u16 q10, q10
	vadd.i32 d14, d14, d15
	vadd.i32 d16, d16, d17
	vadd.i32 d18, d18, d19
	vadd.i32 d20, d20, d21
	vadd.i32 d16, d14, d16
	vadd.i32 d20, d18, d20
	vmov sl, fp, d16
	vmov ip, lr, d20
	vneg.s32 d14, d6
	vneg.s32 d15, d7
	vneg.s32 d16, d8
	vneg.s32 d17, d9
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vbic d10, d10, d14
	vbic d11, d11, d15
	vbic d12, d12, d16
	vbic d13, d13, d17
	vdup.32 d14, d0[0]
	vdup.32 d15, d0[1]
	vdup.32 d16, d1[0]
	vdup.32 d17, d1[1]
	vorn d10, d10, d14
	vorn d11, d11, d15
	vorn d12, d12, d16
	vorn d13, d13, d17
	vceq.i32 d14, d6, #0
	vceq.i32 d15, d7, #0
	vceq.i32 d16, d8, #0
	vceq.i32 d17, d9, #0
	vceq.i32 d18, d10, #0
	vceq.i32 d19, d11, #0
	vceq.i32 d20, d12, #0
	vmov.i32 d21, #0x20
	vmov.i32 d25, #0x1f
	vclz.i32 d6, d6
	vclz.i32 d7, d7
	vclz.i32 d8, d8
	vclz.i32 d9, d9
	vclz.i32 d10, d10
	vclz.i32 d11, d11
	vclz.i32 d12, d12
	vclz.i32 d13, d13
	vsub.i32 d22, d25, d6
	vsub.i32 d23, d25, d7
	vsub.i32 d24, d25, d8
	vsub.i32 d25, d25, d9
	vorr d6, d14, d14
	vorr d7, d15, d15
	vorr d8, d16, d16
	vorr d9, d17, d17
	vbsl d6, d21, d22
	vbsl d7, d21, d23
	vbsl d8, d21, d24
	vbsl d9, d21, d25
	vand d21, d16, d17
	vand d22, d18, d19
	vand d25, d17, d8
	vand d26, d18, d11
	vand d23, d21, d15
	vand d24, d22, d20
	vadd.i32 d25, d25, d9
	vadd.i32 d26, d26, d10
	vand d27, d21, d7
	vand d28, d22, d12
	vand d29, d23, d6
	vand d30, d24, d13
	vadd.i32 d27, d27, d25
	vadd.i32 d28, d28, d26
	vdup.32 d7, d5[1]
	vdup.32 d8, d5[0]
	vadd.i32 d29, d29, d27
	vadd.i32 d30, d30, d28
	vadd.i32 d7, d29, d7
	vsub.i32 d8, d30, d8
	vcvt.f32.u32 d7, d7
	vcvt.f32.u32 d8, d8
	vadd.f32 d9, d7, d8
	vadd.f32 d10, d7, d4
	vrecpe.f32 d7, d9
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vmul.f32 d6, d10, d7
	mov r6, ip
	add r7, lr, sl
	lsl r6, r6, #2
	lsl r7, r7, #2
	add r6, r6, r6, lsl #1
	add r7, r7, r7, lsl #1
	add r6, r6, r4
	add r7, r7, r4
	ldr r8, [sp, #0x68]
	add r6, r6, r8
	add r7, r7, r8
	add r8, sl, fp
	lsl r8, r8, #2
	add r8, r8, r8, lsl #1
	add r4, r4, r8
	ldr r8, [sp, #0x6c]
	cmp sl, ip
	mov sl, r6
	addeq sl, r8, r5
	add r8, r8, #0xc
	cmp fp, lr
	mov fp, r7
	addeq fp, r8, r5
	ldr r8, [sp, #0x64]
	cmp ip, #0
	sub ip, r6, #0xc
	addeq ip, r8, r5
	add r8, r8, #0xc
	cmp lr, #0
	sub lr, r7, #0xc
	addeq lr, r8, r5
	add r5, r5, #0x18
	and r6, ip, #7
	and r7, lr, #7
	vdup.8 d28, r6
	vdup.8 d29, r7
	and r6, sl, #7
	and r7, fp, #7
	vdup.8 d30, r6
	vdup.8 d31, r7
	bic sl, sl, #7
	bic fp, fp, #7
	bic ip, ip, #7
	bic lr, lr, #7
	vldr d27, .Lpool_810c1d58
	vadd.i8 d28, d28, d27
	vadd.i8 d29, d29, d27
	vadd.i8 d30, d30, d27
	vadd.i8 d31, d31, d27
	vldmia ip, {d7, d8, d9}
	vldmia lr, {d10, d11, d12}
	vldmia sl, {d13, d14, d15}
	vldmia fp, {d16, d17, d18}
	vtbl.8 d7, {d7, d8, d9}, d28
	vtbl.8 d8, {d8, d9}, d28
	vtbl.8 d10, {d10, d11, d12}, d29
	vtbl.8 d11, {d11, d12}, d29
	vtbl.8 d13, {d13, d14, d15}, d30
	vtbl.8 d14, {d14, d15}, d30
	vtbl.8 d16, {d16, d17, d18}, d31
	vtbl.8 d17, {d17, d18}, d31
	vtrn.32 d7, d10
	vtrn.32 d8, d11
	vtrn.32 d13, d16
	vtrn.32 d14, d17
	vmls.f32 d7, d7, d6
	vmls.f32 d10, d10, d6
	vmls.f32 d8, d8, d6
	vmov.f32 d11, #1.0
	ldrh sl, [r1]
	ldrh fp, [r1, #2]
	add r1, r1, #4
	add sl, sl, sl, lsl #1
	add fp, fp, fp, lsl #1
	vmla.f32 d7, d13, d6
	vmla.f32 d10, d16, d6
	vmla.f32 d8, d14, d6
	subs r0, r0, #1
	add sl, r2, sl, lsl #4
	add fp, r2, fp, lsl #4
	vtrn.32 d7, d10
	vtrn.32 d8, d11
	vstmia sl, {d7, d8}
	vstmia fp, {d10, d11}
	bne .L_810c1944
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	pop {r2}
	pop {r3}
.L_810c1d44:
	bx lr
	.word 0xe320f000
	.word 0xe320f000
.Lpool_810c1d50:
	.word 0x00010203
	.word 0x04050607
.Lpool_810c1d58:
	.word 0x03020100
	.word 0x07060504
	.size _Z20wpAnimDecodeAnimVec3jPKtPKfS2_S2_PKhjjjPh, . - _Z20wpAnimDecodeAnimVec3jPKtPKfS2_S2_PKhjjjPh

/* 0x810c1d60..0x810c1e00: _Z21wpAnimDecodeConstVec3jPKfPKtPh */
	.p2align 2
	.global _Z21wpAnimDecodeConstVec3jPKfPKtPh
	.type _Z21wpAnimDecodeConstVec3jPKfPKtPh, %function
_Z21wpAnimDecodeConstVec3jPKfPKtPh:
	cmp r0, #0
	add r0, r0, #3
	lsr r0, r0, #2
	beq .L_810c1df4
	push {r4, r5, r6, r7}
.L_810c1d74:
	subs r0, r0, #1
	vldmia r1!, {d26, d27, d28, d29, d30, d31}
	ldrh r4, [r2]
	ldrh r5, [r2, #2]
	ldrh r6, [r2, #4]
	ldrh r7, [r2, #6]
	add r2, r2, #8
	vorr q0, q13, q13
	vext.32 q1, q13, q14, #3
	add r4, r4, r4, lsl #1
	add r5, r5, r5, lsl #1
	add r6, r6, r6, lsl #1
	add r7, r7, r7, lsl #1
	vmov.f32 q11, #1.0
	vmov.f32 q12, #1.0
	vorr d4, d29, d29
	vorr d5, d30, d30
	vext.32 q3, q15, q15, #1
	add r4, r3, r4, lsl #4
	add r5, r3, r5, lsl #4
	add r6, r3, r6, lsl #4
	add r7, r3, r7, lsl #4
	vtrn.32 d1, d22
	vtrn.32 d3, d23
	vtrn.32 d5, d24
	vtrn.32 d7, d25
	vstmia r4, {d0, d1}
	vstmia r5, {d2, d3}
	vstmia r6, {d4, d5}
	vstmia r7, {d6, d7}
	bne .L_810c1d74
	pop {r4, r5, r6, r7}
.L_810c1df4:
	bx lr
	.word 0x00000000
	.word 0x00000000
	.size _Z21wpAnimDecodeConstVec3jPKfPKtPh, . - _Z21wpAnimDecodeConstVec3jPKfPKtPh

/* 0x810c1e00..0x810c21c0: _Z23wpAnimDecodeAnimScalarsjPKtPKjS2_S2_PKhjjjPh */
	.p2align 2
	.global _Z23wpAnimDecodeAnimScalarsjPKtPKjS2_S2_PKhjjjPh
	.type _Z23wpAnimDecodeAnimScalarsjPKtPKjS2_S2_PKhjjjPh, %function
_Z23wpAnimDecodeAnimScalarsjPKtPKjS2_S2_PKhjjjPh:
	cmp r0, #0
	add r0, r0, #1
	lsr r0, r0, #1
	beq .L_810c21a0
	str r3, [sp, #-4]!
	str r2, [sp, #-4]!
	push {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	vpush {d8, d9, d10, d11, d12, d13, d14, d15}
	ldr r2, [sp, #0x80]
	ldr r3, [sp, #0x74]
	mov r4, #0
	mov r5, #0
	vdup.32 d4, d4[0]
	ldr lr, [sp, #0x7c]
	sub ip, lr, #1
	sub lr, lr, #0x80
	vmov d5, ip, lr
.L_810c1e44:
	ldr r6, [sp, #0x78]
	ldr r7, [sp, #0x70]
	mov sl, r3
	add fp, r3, r6
	add r3, r3, r6, lsl #1
	and ip, sl, #7
	and lr, fp, #7
	vmov.i32 d30, #0x20
	vmov d31, ip, lr
	add sl, r7, sl, lsr #3
	add fp, r7, fp, lsr #3
	vsub.i32 d30, d31, d30
	and ip, sl, #7
	and lr, fp, #7
	bic sl, sl, #7
	bic fp, fp, #7
	vdup.8 d27, ip
	vdup.8 d28, lr
	vldmia sl, {d6, d7, d8}
	vldmia fp, {d9, d10, d11}
	vldr d26, .Lpool_810c21b0
	vadd.i8 d27, d27, d26
	vadd.i8 d28, d28, d26
	vtbl.8 d6, {d6, d7, d8}, d27
	vtbl.8 d7, {d7, d8}, d27
	vtbl.8 d8, {d8}, d27
	vtbl.8 d9, {d9, d10, d11}, d28
	vtbl.8 d10, {d10, d11}, d28
	vtbl.8 d11, {d11}, d28
	vtrn.32 d6, d9
	vtrn.32 d7, d10
	vtrn.32 d8, d11
	vshl.u32 d11, d9, d30
	vshl.u32 d12, d7, d30
	vshl.u32 d13, d10, d30
	vshl.u32 d14, d8, d30
	vshl.u32 d15, d6, d31
	vshl.u32 d16, d9, d31
	vshl.u32 d17, d7, d31
	vshl.u32 d18, d10, d31
	vorr d6, d15, d11
	vorr d7, d16, d12
	vorr d8, d17, d13
	vorr d9, d18, d14
	vdup.32 d10, d0[0]
	vdup.32 d11, d0[1]
	vdup.32 d12, d1[0]
	vdup.32 d13, d1[1]
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vand d10, d6, d10
	vand d11, d7, d11
	vand d12, d8, d12
	vand d13, d9, d13
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vcnt.8 d14, d10
	vcnt.8 d15, d11
	vcnt.8 d16, d12
	vcnt.8 d17, d13
	vcnt.8 d18, d6
	vcnt.8 d19, d7
	vcnt.8 d20, d8
	vcnt.8 d21, d9
	vpaddl.u8 q7, q7
	vpaddl.u8 q8, q8
	vpaddl.u8 q9, q9
	vpaddl.u8 q10, q10
	vpaddl.u16 q7, q7
	vpaddl.u16 q8, q8
	vpaddl.u16 q9, q9
	vpaddl.u16 q10, q10
	vadd.i32 d14, d14, d15
	vadd.i32 d16, d16, d17
	vadd.i32 d18, d18, d19
	vadd.i32 d20, d20, d21
	vadd.i32 d16, d14, d16
	vadd.i32 d20, d18, d20
	vmov sl, fp, d16
	vmov ip, lr, d20
	vneg.s32 d14, d6
	vneg.s32 d15, d7
	vneg.s32 d16, d8
	vneg.s32 d17, d9
	vand d6, d6, d14
	vand d7, d7, d15
	vand d8, d8, d16
	vand d9, d9, d17
	vdup.32 d14, d2[0]
	vdup.32 d15, d2[1]
	vdup.32 d16, d3[0]
	vdup.32 d17, d3[1]
	vbic d10, d10, d14
	vbic d11, d11, d15
	vbic d12, d12, d16
	vbic d13, d13, d17
	vdup.32 d14, d0[0]
	vdup.32 d15, d0[1]
	vdup.32 d16, d1[0]
	vdup.32 d17, d1[1]
	vorn d10, d10, d14
	vorn d11, d11, d15
	vorn d12, d12, d16
	vorn d13, d13, d17
	vceq.i32 d14, d6, #0
	vceq.i32 d15, d7, #0
	vceq.i32 d16, d8, #0
	vceq.i32 d17, d9, #0
	vceq.i32 d18, d10, #0
	vceq.i32 d19, d11, #0
	vceq.i32 d20, d12, #0
	vmov.i32 d21, #0x20
	vmov.i32 d25, #0x1f
	vclz.i32 d6, d6
	vclz.i32 d7, d7
	vclz.i32 d8, d8
	vclz.i32 d9, d9
	vclz.i32 d10, d10
	vclz.i32 d11, d11
	vclz.i32 d12, d12
	vclz.i32 d13, d13
	vsub.i32 d22, d25, d6
	vsub.i32 d23, d25, d7
	vsub.i32 d24, d25, d8
	vsub.i32 d25, d25, d9
	vorr d6, d14, d14
	vorr d7, d15, d15
	vorr d8, d16, d16
	vorr d9, d17, d17
	vbsl d6, d21, d22
	vbsl d7, d21, d23
	vbsl d8, d21, d24
	vbsl d9, d21, d25
	vand d21, d16, d17
	vand d22, d18, d19
	vand d25, d17, d8
	vand d26, d18, d11
	vand d23, d21, d15
	vand d24, d22, d20
	vadd.i32 d25, d25, d9
	vadd.i32 d26, d26, d10
	vand d27, d21, d7
	vand d28, d22, d12
	vand d29, d23, d6
	vand d30, d24, d13
	vadd.i32 d27, d27, d25
	vadd.i32 d28, d28, d26
	vdup.32 d7, d5[1]
	vdup.32 d8, d5[0]
	vadd.i32 d29, d29, d27
	vadd.i32 d30, d30, d28
	vadd.i32 d7, d29, d7
	vsub.i32 d8, d30, d8
	vcvt.f32.u32 d7, d7
	vcvt.f32.u32 d8, d8
	vadd.f32 d9, d7, d8
	vadd.f32 d10, d7, d4
	vrecpe.f32 d7, d9
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vrecps.f32 d8, d7, d9
	vmul.f32 d7, d7, d8
	vmul.f32 d6, d10, d7
	mov r6, ip
	add r7, lr, sl
	ldr r8, [sp, #0x68]
	add r6, r4, r6, lsl #2
	add r7, r4, r7, lsl #2
	add r6, r6, r8
	add r7, r7, r8
	add r8, sl, fp
	add r4, r4, r8, lsl #2
	ldr r8, [sp, #0x6c]
	cmp sl, ip
	mov sl, r6
	addeq sl, r8, r5
	ldr sl, [sl]
	add r8, r8, #4
	vmov.f32 d7, #1.0
	cmp fp, lr
	mov fp, r7
	addeq fp, r8, r5
	ldr fp, [fp]
	vsub.f32 d7, d7, d6
	vmov d9, sl, fp
	ldr r8, [sp, #0x64]
	cmp ip, #0
	sub ip, r6, #4
	addeq ip, r8, r5
	ldr ip, [ip]
	vmul.f32 d9, d9, d6
	add r8, r8, #4
	cmp lr, #0
	sub lr, r7, #4
	addeq lr, r8, r5
	ldr lr, [lr]
	vmov d8, ip, lr
	add r5, r5, #8
	vmla.f32 d9, d8, d7
	ldrh sl, [r1]
	ldrh fp, [r1, #2]
	add r1, r1, #4
	vmov ip, lr, d9
	str ip, [r2, sl, lsl #2]
	str lr, [r2, fp, lsl #2]
	subs r0, r0, #1
	bne .L_810c1e44
	vpop {d8, d9, d10, d11, d12, d13, d14, d15}
	pop {r4, r5, r6, r7, r8, sl, fp, ip, lr}
	pop {r2}
	pop {r3}
.L_810c21a0:
	bx lr
	.word 0xe320f000
	.word 0xe320f000
	.word 0xe320f000
.Lpool_810c21b0:
	.word 0x00010203
	.word 0x04050607
	.word 0xe320f000
	.word 0xe320f000
	.size _Z23wpAnimDecodeAnimScalarsjPKtPKjS2_S2_PKhjjjPh, . - _Z23wpAnimDecodeAnimScalarsjPKtPKjS2_S2_PKhjjjPh
