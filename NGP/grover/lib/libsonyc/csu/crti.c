/*
 * crti.o: where _init() and _fini() begin; the objects' .init and .fini code follows, then
 * crtn.o's. A C file of assembly statements, as NetBSD's crti.c is with the ARM dot_init.h
 * (the frame it opens is that header's), with the two functions' names at the frames: the
 * object carries the compiler's string and its build attribute for a file optimized for
 * speed, which a link takes from its first object, this one in a library.
 */

__asm__(
"	.section .init, \"ax\", %progbits\n"
"	.align	2\n"
"	.globl	_init\n"
"	.type	_init, %function\n"
"_init:\n"
"	mov	ip, sp\n"
"	stmfd	sp!, {fp, ip, lr, pc}\n"
"	sub	fp, ip, #4\n"
"	.previous");

__asm__(
"	.section .fini, \"ax\", %progbits\n"
"	.align	2\n"
"	.globl	_fini\n"
"	.type	_fini, %function\n"
"_fini:\n"
"	mov	ip, sp\n"
"	stmfd	sp!, {fp, ip, lr, pc}\n"
"	sub	fp, ip, #4\n"
"	.previous");
