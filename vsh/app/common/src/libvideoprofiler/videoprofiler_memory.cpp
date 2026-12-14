/*
 * The module's heap and memory hooks.
 */
#include <allocator/heap_allocator.h>

#include "videoprofiler_memory.h"

/* ScePafStdc: the heap paf allocates from by default */

void *(*g_videoProfilerMalloc)(size_t size) = VideoProfilerMalloc;
void *(*g_videoProfilerCalloc)(size_t count, size_t size) = VideoProfilerCalloc;
void *(*g_videoProfilerRealloc)(void *ptr, size_t size) = VideoProfilerRealloc;
void *(*g_videoProfilerMemalign)(size_t align, size_t size) = VideoProfilerMemalign;
void (*g_videoProfilerFree)(void *ptr) = VideoProfilerFree;

paf::memory::HeapAllocator *g_videoProfilerHeap = GetGlobalHeapAllocator();

void *VideoProfilerMalloc(size_t size)
{
	return g_videoProfilerHeap->sce_paf_malloc(size);
}

void *VideoProfilerCalloc(size_t count, size_t size)
{
	return g_videoProfilerHeap->sce_paf_calloc(count, size);
}

void *VideoProfilerRealloc(void *ptr, size_t size)
{
	return g_videoProfilerHeap->sce_paf_realloc(ptr, size);
}

void *VideoProfilerMemalign(size_t align, size_t size)
{
	return g_videoProfilerHeap->sce_paf_memalign(align, size);
}

void VideoProfilerFree(void *ptr)
{
	g_videoProfilerHeap->sce_paf_free(ptr);
}

paf::memory::HeapAllocator *VideoProfilerGetHeap(void)
{
	return g_videoProfilerHeap;
}

/* NULL: paf's global heap */
int VideoProfilerSetHeap(paf::memory::HeapAllocator *heap)
{
	if (heap == NULL)
		heap = GetGlobalHeapAllocator();
	g_videoProfilerHeap = heap;
	return 0;
}

int VideoProfilerResetMemoryHooks(void)
{
	g_videoProfilerMalloc = VideoProfilerMalloc;
	g_videoProfilerCalloc = VideoProfilerCalloc;
	g_videoProfilerRealloc = VideoProfilerRealloc;
	g_videoProfilerFree = VideoProfilerFree;
	g_videoProfilerMemalign = VideoProfilerMemalign;
	return 0;
}

/* NULL: the module's own functions on its heap */
int VideoProfilerSetMemoryHooks(const VideoProfilerMemoryHooks *hooks, size_t heapSize)
{
	VideoProfilerResetMemoryHooks();
	if (hooks == NULL)
		return 0;
	g_videoProfilerMalloc = hooks->malloc;
	g_videoProfilerCalloc = hooks->calloc;
	g_videoProfilerRealloc = hooks->realloc;
	g_videoProfilerFree = hooks->free;
	g_videoProfilerMemalign = hooks->memalign;
	return 0;
}
