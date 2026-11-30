/* where _init() and _fini() begin; the objects' .init and .fini code follows, then crtn.S */

	.section .init, "ax", %progbits
	.align	2
	.globl	_init
	.type	_init, %function
_init:
	mov	ip, sp
	stmfd	sp!, {fp, ip, lr, pc}
	sub	fp, ip, #4

	.section .fini, "ax", %progbits
	.align	2
	.globl	_fini
	.type	_fini, %function
_fini:
	mov	ip, sp
	stmfd	sp!, {fp, ip, lr, pc}
	sub	fp, ip, #4
