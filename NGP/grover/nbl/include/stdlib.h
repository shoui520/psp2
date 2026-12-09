/*
 * stdlib.h - the C library's allocator as the open-source code NBL builds declares it
 * (OpenSSL's mem.c maps it onto tlp/tlp_malloc.c's)
 */
#ifndef NBL_STDLIB_H
#define NBL_STDLIB_H

#include <stddef.h>

void *malloc(size_t size);
void free(void *ptr);
void abort(void);

#endif /* NBL_STDLIB_H */
