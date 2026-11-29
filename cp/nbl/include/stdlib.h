/*
 * stdlib.h - NBL's allocator (libsa's alloc(), free()), for the open-source code it builds
 */
#ifndef NBL_STDLIB_H
#define NBL_STDLIB_H

#include <stddef.h>

void *malloc(size_t size);
void free(void *ptr);
void abort(void);

#endif /* NBL_STDLIB_H */
