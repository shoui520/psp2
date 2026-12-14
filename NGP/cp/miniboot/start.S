/*
 * start.S - the miniboot's entry, and what C cannot do
 *
 * The boot ROM loads the miniboot to the SRAM and jumps to it with the MMU and the caches
 * off. It starts PLL1, sets up the stack at the top of the SRAM, moves itself to
 * MINIBOOT_BASE when it was started elsewhere, and calls main().
 */
#include "mp200.h"
#include "miniboot.h"

#define CR_M	(1 << 0)	/* MMU */
#define CR_C	(1 << 2)	/* data cache */
#define CR_Z	(1 << 11)	/* branch prediction */
#define CR_I	(1 << 12)	/* instruction cache */

	.text
	.arm

	.globl	_start
_start:
	mrc	p15, 0, r0, c1, c0, 0
	bic	r0, r0, #CR_M
	bic	r0, r0, #CR_C
	bic	r0, r0, #CR_I
	bic	r0, r0, #CR_Z
	mcr	p15, 0, r0, c1, c0, 0

	ldr	r0, =MP200_CHG_BASE
	mov	r1, #0
	str	r1, [r0, #CHG_L1_HOLD - MP200_CHG_BASE]

	/* PLL1, and the clocks from it */
	ldr	r0, =MP200_SMU_BASE
	mov	r1, #121
	str	r1, [r0, #SMU_PLL1CTRL0 - MP200_SMU_BASE]
	mov	r1, #0
	str	r1, [r0, #SMU_PLL1CTRL1 - MP200_SMU_BASE]
	ldr	r1, =0x00244200
	str	r1, [r0, #SMU_NORMALA_DIV - MP200_SMU_BASE]
	mov	r1, #1
	str	r1, [r0, #SMU_CLK_MODE_SEL - MP200_SMU_BASE]
1:	ldr	r1, [r0, #SMU_CLK_MODE_SEL - MP200_SMU_BASE]
	and	r1, r1, #0xf00
	cmp	r1, #0x100
	bne	1b

	ldr	r0, =SSRAM_CTRL
	mov	r1, #0
	str	r1, [r0]

	ldr	sp, =MP200_SSRAM_BASE + MP200_SSRAM_SIZE

	ldr	r0, =_start
	adr	r1, _start
	cmp	r0, r1
	bne	relocate
	b	miniboot_main

relocate:
	ldr	r0, =_start
	adr	r1, _start
	ldr	r2, =miniboot_size
	bl	memcpy32
	bl	cache_sync
	ldr	pc, =_start

/* void memcpy32(void *dst, const void *src, unsigned int size): size a multiple of 4 */
	.globl	memcpy32
memcpy32:
	stmfd	sp!, {r4, r5, r6, r7, r8, lr}
	add	r2, r0, r2
1:	subs	r3, r2, r0
	beq	2f
	cmp	r3, #31
	ldmhiia	r1!, {r3, r4, r5, r6, r7, r8, ip, lr}
	stmhiia	r0!, {r3, r4, r5, r6, r7, r8, ip, lr}
	ldmlsia	r1!, {r3}
	stmlsia	r0!, {r3}
	b	1b
2:	ldmfd	sp!, {r4, r5, r6, r7, r8, pc}

/* void memset32(void *dst, unsigned int value, unsigned int size): size a multiple of 4 */
	.globl	memset32
memset32:
	stmfd	sp!, {r4, r5, r6, r7, r8, lr}
	mov	r3, r1
	mov	r4, r1
	mov	r5, r1
	mov	r6, r1
	mov	r7, r1
	mov	r8, r1
	mov	ip, r1
	mov	lr, r1
	add	r2, r0, r2
1:	subs	r1, r2, r0
	beq	2f
	cmp	r1, #31
	stmhiia	r0!, {r3, r4, r5, r6, r7, r8, ip, lr}
	stmlsia	r0!, {r3}
	b	1b
2:	ldmfd	sp!, {r4, r5, r6, r7, r8, pc}

/*
 * void cycle_wait(unsigned int cycles): the ARM11's cycle counter, started from 0
 * (PMNC: enable, reset the cycle counter), counts up to cycles
 */
	.globl	cycle_wait
cycle_wait:
	mrc	p15, 0, r2, c15, c12, 0
	mov	r1, #5
	mcr	p15, 0, r1, c15, c12, 0
1:	mrc	p15, 0, r1, c15, c12, 1
	cmp	r0, r1
	bhi	1b
	mcr	p15, 0, r2, c15, c12, 0
	bx	lr

/* void cache_sync(void): drain the write buffer, flush the prefetch buffer */
	.globl	cache_sync
cache_sync:
	mov	r0, #0
	mcr	p15, 0, r0, c7, c10, 4
	mcr	p15, 0, r0, c7, c5, 4
	bx	lr

	.ltorg
