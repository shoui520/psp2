/*
 * Shared PAF heap allocator callback wrapper used by Mp3Promoter and AACPromoter.
 */
#include "music_promoter_common.h"

namespace metagen {

static paf::memory::HeapAllocator *s_musicHeap = NULL;
MusicHeapOps g_musicHeapOps;

static void *MusicHeapMalloc(size_t size)
{
	return s_musicHeap->sce_paf_malloc(size);
}

static void MusicHeapFree(void *ptr)
{
	s_musicHeap->sce_paf_free(ptr);
}

static size_t MusicHeapGetFreeSize(void)
{
	return s_musicHeap->GetFreeSize();
}

static paf::memory::HeapAllocator *MusicHeapGetAllocator(void)
{
	return s_musicHeap;
}

MusicHeapOps * __attribute__((noinline)) InitMusicHeap(paf::memory::HeapAllocator *allocator)
{
	if (allocator == NULL)
		allocator = GetGlobalHeapAllocator();
	s_musicHeap = allocator;
	g_musicHeapOps.mallocFn = &MusicHeapMalloc;
	g_musicHeapOps.freeFn = &MusicHeapFree;
	g_musicHeapOps.getFreeSizeFn = &MusicHeapGetFreeSize;
	g_musicHeapOps.getAllocatorFn = &MusicHeapGetAllocator;
	return &g_musicHeapOps;
}

} /* namespace metagen */
