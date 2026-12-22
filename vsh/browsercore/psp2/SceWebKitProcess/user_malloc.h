/* The process's heap (user_malloc.c), given to libc in place of its own (main.cpp). */
#ifndef SCEWEBKITPROCESS_USER_MALLOC_H
#define SCEWEBKITPROCESS_USER_MALLOC_H

#include <stddef.h>
#include <stdlib.h>
#include <scetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

void user_malloc_init(void);
void user_malloc_finalize(void);
void *user_malloc(size_t size);
void user_free(void *ptr);
void *user_calloc(size_t count, size_t size);
void *user_realloc(void *ptr, size_t size);
void *user_memalign(size_t alignment, size_t size);
void *user_reallocalign(void *ptr, size_t size, size_t alignment);
int user_malloc_stats(struct malloc_managed_size *stats);
int user_malloc_stats_fast(struct malloc_managed_size *stats);
size_t user_malloc_usable_size(void *ptr);

/* the app's memory budget grown for a block of the size (main.cpp) */
int user_malloc_grow_memory(SceSize size);

#ifdef __cplusplus
}
#endif

#endif
