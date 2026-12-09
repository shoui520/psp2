/*
 * IAR's intrinsic functions, what the program uses of them.
 */
#ifndef __INTRINSICS_INCLUDED
#define __INTRINSICS_INCLUDED

/* one NOP instruction: no C statement compiles to it */
static inline __attribute__((always_inline)) void __no_operation(void)
{
	__asm__ __volatile__ ("nop");
}

#endif
