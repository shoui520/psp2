#ifndef GAIKAI_HEAP_H
#define GAIKAI_HEAP_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif
int gk_create_heap(void *base, size_t size);
void gk_destroy_heap(int id);
void *gk_malloc(size_t size);
void *gk_calloc(size_t count, size_t size);
void *gk_memalign(size_t alignment, size_t size);
void *gk_reallocalign(void *ptr, size_t size, size_t alignment);
void *gk_realloc(void *ptr, size_t size);
void gk_free(void *ptr);
void *gk_alloc(size_t size);
void gk_dealloc(void *ptr);
void *gk_aligned_malloc(size_t alignment, size_t size);
void gk_aligned_free(void *ptr);
#ifdef __cplusplus
}
#endif

#endif
