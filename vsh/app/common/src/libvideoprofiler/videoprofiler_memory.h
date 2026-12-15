/*
 * SceVideoProfiler's heap (a paf heap the caller may choose) and the memory hooks its MP4 file
 * code allocates through (the caller may replace them).
 */
#ifndef LIBVIDEOPROFILER_VIDEOPROFILER_MEMORY_H
#define LIBVIDEOPROFILER_VIDEOPROFILER_MEMORY_H

#include <stddef.h>

namespace paf {
namespace memory {
class HeapAllocator;
}
}

/* the caller's allocation functions */
struct VideoProfilerMemoryHooks {
	void *(*malloc)(size_t size);
	void *(*calloc)(size_t count, size_t size);
	void *(*realloc)(void *ptr, size_t size);
	void *(*memalign)(size_t align, size_t size);
	void (*free)(void *ptr);
};

extern void *(*g_videoProfilerMalloc)(size_t size);
extern void *(*g_videoProfilerCalloc)(size_t count, size_t size);
extern void *(*g_videoProfilerRealloc)(void *ptr, size_t size);
extern void *(*g_videoProfilerMemalign)(size_t align, size_t size);
extern void (*g_videoProfilerFree)(void *ptr);
/* the heap the default functions use */
extern paf::memory::HeapAllocator *g_videoProfilerHeap;

void *VideoProfilerMalloc(size_t size);
void *VideoProfilerCalloc(size_t count, size_t size);
void *VideoProfilerRealloc(void *ptr, size_t size);
void *VideoProfilerMemalign(size_t align, size_t size);
void VideoProfilerFree(void *ptr);
/* ScePafStdc's operator new[] from a heap (NULL without one) */
extern "C" void *_ZnajPN3paf6memory13HeapAllocatorE(size_t size, paf::memory::HeapAllocator *heap);

/* paf's own heap */
extern "C" paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);

paf::memory::HeapAllocator *VideoProfilerGetHeap(void);
int VideoProfilerSetHeap(paf::memory::HeapAllocator *heap);
int VideoProfilerResetMemoryHooks(void);
int VideoProfilerSetMemoryHooks(const VideoProfilerMemoryHooks *hooks, size_t heapSize);

#endif /* LIBVIDEOPROFILER_VIDEOPROFILER_MEMORY_H */
