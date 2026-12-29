/*
 * signup_job_queue.cpp: plugin heap, surface pool, and shared job queue
 * (SceSignupJobQueue, 0x810336b0..0x810337fa).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <allocator/heap_allocator.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface_pool.h>
#include <job/job.h>
#include <plugin.h>
#include "signup_plugin.h"
#include "signup_internal.h"

extern "C" {
paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);
int32_t sceShellUtilInitEvents(int32_t version);
int32_t SceShellUtil_5C5373B9(void);
}

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::job;
using namespace paf::memory;

void SignupHttpInit();
void SignupHttpTerm();
void SignupBxceInit();
void SignupBxceTerm();

static HeapAllocator *s_heapAllocator = NULL;
static SurfacePool *s_surfacePool = NULL;
static JobQueue *s_jobQueue = NULL;

void SignupJobQueueInit()
{
	Plugin *plugin = SignupPlugin::s_instance != NULL ? SignupPlugin::s_instance->m_plugin : NULL;
	s_heapAllocator = plugin->m_private_heap;
	if (s_heapAllocator == NULL)
		s_heapAllocator = GetGlobalHeapAllocator();
	s_surfacePool = plugin->m_surface_pool;
	s_jobQueue = new JobQueue("SceSignupJobQueue", NULL);
	SignupHttpInit();
	SignupBxceInit();
	sceShellUtilInitEvents(0);
}

void SignupJobQueueTerm()
{
	SceShellUtil_5C5373B9();
	SignupBxceTerm();
	SignupHttpTerm();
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

void *SignupMalloc(SceSize size)
{
	return s_heapAllocator->sce_paf_malloc(size);
}

void SignupFree(void *ptr)
{
	if (ptr != NULL)
		s_heapAllocator->sce_paf_free(ptr);
}

SharedPtr<HeapAllocBuffer> SignupAllocBuffer(SceSize size)
{
	return HeapAllocBuffer::Allocate(size, s_heapAllocator);
}

SurfacePool *SignupGetSurfacePool()
{
	return s_surfacePool;
}

JobQueue *SignupGetJobQueue()
{
	return s_jobQueue;
}
