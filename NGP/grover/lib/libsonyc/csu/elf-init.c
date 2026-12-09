/*
 * A program's constructors and destructors, run from the C library's ___start() and at
 * exit: _init() and the functions of .init_array, the functions of .fini_array from the
 * last one and _fini().
 */

#include <stddef.h>

extern void (*__init_array_start[])(void);
extern void (*__init_array_end[])(void);
extern void (*__fini_array_start[])(void);
extern void (*__fini_array_end[])(void);

extern void _init(void);
extern void _fini(void);

void
__libc_csu_fini(void)
{
	size_t i = __fini_array_end - __fini_array_start;

	while (i-- > 0)
		(*__fini_array_start[i])();
	_fini();
}

void
__libc_csu_init(void)
{
	size_t size;
	size_t i;

	_init();
	size = __init_array_end - __init_array_start;
	for (i = 0; i < size; i++)
		(*__init_array_start[i])();
}
