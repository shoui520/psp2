/*
 * strlen(): the length of a string, counted a byte at a time. The library's own; NetBSD 3.1
 * has no strlen() in assembly for ARM, and the GNU C Library's reads a word at a time.
 */

#include <machine/asm.h>

ENTRY(strlen)
	sub	r2, r0, #1
1:
	ldrb	r1, [r2, #1]!
	teq	r1, #0
	bne	1b
	sub	r0, r2, r0
	RET
END(strlen)
