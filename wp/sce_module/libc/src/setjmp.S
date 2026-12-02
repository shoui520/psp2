	.syntax unified
	.thumb

	.global setjmp
	.type setjmp, %function
setjmp:
	stmia r0!, {r4-r11, lr}
	mov r1, sp
	str r1, [r0], #4
	vstmia r0!, {d8-d15}
	movs r0, #0
	bx lr

	.global longjmp
	.type longjmp, %function
longjmp:
	ldmia r0!, {r4-r11, lr}
	ldr r2, [r0], #4
	mov sp, r2
	vldmia r0!, {d8-d15}
	movs r0, r1
	it eq
	moveq r0, #1
	bx lr
