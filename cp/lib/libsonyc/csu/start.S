/*
 * Where a program starts: the arguments and the environment are taken off the stack as
 * NetBSD's start code takes them, and the C library's ___start() gets them with the
 * dynamic loader's object and cleanup function, the program's main() and the functions
 * that run its constructors and destructors (elf-init.c).
 *
 * The build attribute for speed optimization is Sony's object's: the linker takes it from
 * a link's first object, which this is for a program, and every program has it.
 */

	.eabi_attribute 30, 2

	.text
	.align	2
	.globl	_start
	.type	_start, %function
_start:
	.fnstart
	mov	r4, r2			/* the loader's cleanup function */
	mov	r3, r1			/* the loader's object for the program */
	/* argc, argv and envp from the stack */
	ldr	r0, [sp]
	add	r1, sp, #4
	add	r2, r1, r0, lsl #2
	add	r2, r2, #4

	/* the stack aligned for C */
	bic	sp, sp, #7
	sub	sp, sp, #24
	str	r4, [sp]
	ldr	r4, .Lmain
	ldr	r5, .Linit
	ldr	ip, .Lfini
	mov	r6, #0
	str	r6, [sp, #16]
	str	ip, [sp, #12]
	str	r5, [sp, #8]
	str	r4, [sp, #4]
	b	___start
.Lmain:
	.word	main
.Linit:
	.word	__libc_csu_init
.Lfini:
	.word	__libc_csu_fini
	.cantunwind			/* nothing to unwind to from here */
	.fnend
	.size	_start, . - _start

/*
 * Where a program's initialized data starts: the name alone. (A program's first data word
 * is the compiler's own start file's, crtbegin.o's __dso_handle.)
 */
	.data
	.globl	__data_start
__data_start:
