/*
 * SceSysmem: dlmalloc heap helpers (Sony's dlmalloc/heaplib_dlmalloc.h).
 */

#pragma once

#include <kernel/sysmem/debug.h>

/* a chunk of size freed from the heap's accounting */
static inline void KernelHeapDecChunk(KernelHeap *heap, SceSize size)
{
	if (heap->chunks == 0) {
		SCE_DBG_PRINTF_LEVEL(2, 0xb, 232, "nChunk=%d\n", heap->chunks);
		return;
	}
	heap->chunks--;
	heap->used -= size;
}
