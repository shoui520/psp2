/*
 * The 3.65 SDK's entry point. In crt0_main_snc.o it follows the C start code (after getargv)
 * and was written in assembly: it has no frame, can't be unwound, and has a NOP after the call
 * to _initialize, which runs the program and ends the process.
 */
	.syntax unified
	.thumb
	.text
	.align	2

	.globl	_start
	.type	_start, %function
	.thumb_func
_start:
	.fnstart
	.cantunwind
	bl	_initialize
	nop
	.fnend
	.size	_start, . - _start
	.balign	4
