/*
 * start.S - stage 2's entry, and what C cannot do
 *
 * The miniboot jumps here, to NBL where it loaded it, with the MMU and the caches off.
 * startup() (grover/startup.c) sets up the board and the MMU and moves NBL's sections into
 * place; then each mode gets its stack below NBL's heap and platform_init() runs in
 * supervisor mode, interrupts off.
 */

#define	PSR_FIQ32_MODE	0x11
#define	PSR_IRQ32_MODE	0x12
#define	PSR_SVC32_MODE	0x13
#define	PSR_ABT32_MODE	0x17
#define	PSR_UND32_MODE	0x1b
#define	I32_bit		(1 << 7)
#define	F32_bit		(1 << 6)

#define	IRQ_STACK	0xc1ff0000
#define	FIQ_STACK	0xc1ff2000
#define	UND_STACK	0xc1fec000
#define	ABT_STACK	0xc1fee000
#define	SVC_STACK	0xc1ff8000

	.text
	.align	2

	.globl	_start
_start:
	bl	startup

	mov	r0, #(I32_bit | F32_bit | PSR_IRQ32_MODE)
	msr	cpsr, r0
	ldr	sp, =IRQ_STACK
	mov	r0, #(I32_bit | F32_bit | PSR_FIQ32_MODE)
	msr	cpsr, r0
	ldr	sp, =FIQ_STACK
	mov	r0, #(I32_bit | F32_bit | PSR_UND32_MODE)
	msr	cpsr, r0
	ldr	sp, =UND_STACK
	mov	r0, #(I32_bit | F32_bit | PSR_ABT32_MODE)
	msr	cpsr, r0
	ldr	sp, =ABT_STACK
	mov	r0, #(I32_bit | F32_bit | PSR_SVC32_MODE)
	msr	cpsr, r0
	ldr	sp, =SVC_STACK
	msr	spsr, r0
	ldr	sp, =SVC_STACK
	ldr	pc, =platform_init

/* void memcpy32(void *dst, const void *src, u_int size): size a multiple of 4 */
	.globl	memcpy32
	.type	memcpy32, %function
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

/* void memset32(void *dst, u_int value, u_int size): size a multiple of 4 */
	.globl	memset32
	.type	memset32, %function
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

/* void cache_sync(void): drain the write buffer, flush the prefetch buffer */
	.globl	cache_sync
	.type	cache_sync, %function
cache_sync:
	mov	r0, #0
	mcr	p15, 0, r0, c7, c10, 4
	mcr	p15, 0, r0, c7, c5, 4
	bx	lr

/*
 * void cycle_wait(u_int cycles): the ARM11's cycle counter, started from 0 (PMNC: enable,
 * reset the cycle counter), counts up to cycles
 */
	.globl	cycle_wait
	.type	cycle_wait, %function
cycle_wait:
	mrc	p15, 0, r2, c15, c12, 0
	mov	r1, #5
	mcr	p15, 0, r1, c15, c12, 0
1:	mrc	p15, 0, r1, c15, c12, 1
	cmp	r0, r1
	bhi	1b
	mcr	p15, 0, r2, c15, c12, 0
	bx	lr

	.ltorg
