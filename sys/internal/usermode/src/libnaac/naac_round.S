/*
 * float to int conversions with the FPSCR rounding mode switched around the conversion (ceil: towards plus
 * infinity, floor: towards minus infinity). VCVT without R converts towards zero whatever the mode, so both
 * return the truncated value; the encoder relies on that behaviour as shipped.
 */
	.syntax unified
	.arch armv7-a
	.fpu neon
	.thumb
	.text

	.align	2
	.global	naacCeilToInt
	.thumb_func
	.type	naacCeilToInt, %function
naacCeilToInt:
	.fnstart
	vmrs	r2, fpscr
	bic	r3, r2, #0xc00000
	orr	r3, r3, #0x400000
	vmsr	fpscr, r3
	vcvt.s32.f32	s0, s0
	vmsr	fpscr, r2
	vmov.32	r0, d0[0]
	bx	lr
	.fnend
	.size	naacCeilToInt, .-naacCeilToInt

	.align	2
	.global	naacFloorToInt
	.thumb_func
	.type	naacFloorToInt, %function
naacFloorToInt:
	.fnstart
	vmrs	r2, fpscr
	bic	r3, r2, #0xc00000
	orr	r3, r3, #0x800000
	vmsr	fpscr, r3
	vcvt.s32.f32	s0, s0
	vmsr	fpscr, r2
	vmov.32	r0, d0[0]
	bx	lr
	.fnend
	.size	naacFloorToInt, .-naacFloorToInt
