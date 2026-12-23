#include <allocator/heap_allocator.h>
#include <graphics/surface/surface_pool.h>
#include <job/job.h>
#include "quick_signup_internal.h"

extern "C" paf::memory::HeapAllocator *GetGlobalHeapAllocator();

using paf::job::JobQueue;

static paf::memory::HeapAllocator *s_heapAllocator;
static paf::graph::SurfacePool *s_surfacePool;
static JobQueue *s_jobQueue;

void QuickSignupJobQueueInit()
{
	s_heapAllocator = QuickSignupPlugin::GetPlugin()->m_private_heap;
	if (s_heapAllocator == NULL)
		s_heapAllocator = GetGlobalHeapAllocator();
	s_surfacePool = QuickSignupPlugin::GetPlugin()->m_surface_pool;

	JobQueue::Option option;
	option.stackSize = 0x8000;
	s_jobQueue = new JobQueue("SceQuickSignupJobQueue", &option);
}

void QuickSignupJobQueueTerm()
{
	if (s_jobQueue != NULL) {
		if (s_jobQueue->NumItems() != 0) {
			s_jobQueue->CancelAllItems();
			s_jobQueue->WaitEmpty();
		}
		delete s_jobQueue;
		s_jobQueue = NULL;
	}
	s_surfacePool = NULL;
	s_heapAllocator = NULL;
}

JobQueue *QuickSignupGetJobQueue()
{
	return s_jobQueue;
}

void QuickSignupFree(void *ptr)
{
	if (ptr != NULL)
		s_heapAllocator->sce_paf_free(ptr);
}

void *QuickSignupAlloc(SceSize size)
{
	return s_heapAllocator->sce_paf_malloc(size);
}
