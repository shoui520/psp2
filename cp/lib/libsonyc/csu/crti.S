/* where _init() and _fini() begin; the objects' .init and .fini code follows, then crtn.S */

/*
 * The functions' halves are a compiler's output (a C function with a frame pointer, cut in
 * two, as the GNU C Library makes these files of initfini.c), and so is the build
 * attribute saying it was optimized for speed: the linker takes that one from a link's
 * first object, which this is for the library, and the library has it.
 */
	.eabi_attribute 30, 2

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
