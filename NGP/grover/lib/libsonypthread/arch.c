/*
 * The end of a detached thread, which gives its own stack back: the code runs on a
 * small stack of the caller's, with the kernel called directly.
 */

#include "pthread_private.h"

/* held while a thread is made or ends, so that the debugger sees one event at a time */
pthread_mutex_t pthread_event_mutex = PTHREAD_MUTEX_INITIALIZER;

/*
 * void pthread_exit_unmap(void *address, size_t size, void *stack): munmap(address,
 * size) on the given stack, the slot of the address marked free, exit(0).
 */
__asm__(
"	.text\n"
"	.align	2\n"
"	.global	pthread_exit_unmap\n"
"	.type	pthread_exit_unmap, %function\n"
"pthread_exit_unmap:\n"
"	str	r0, [r2]\n"
"	mov	sp, r2\n"
"	sub	sp, sp, #8\n"
"	mov	r7, #91\n"		/* munmap */
"	svc	0\n"
"	ldr	r0, [r2]\n"
"	bl	pthread_stack_slot_free_at\n"
"	mov	r0, #0\n"
"	mov	r7, #1\n"		/* exit */
"	svc	0\n"
"	bx	lr\n"
"	.size	pthread_exit_unmap, . - pthread_exit_unmap\n");
