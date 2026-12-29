/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): 4-slot job queue pool ("ScePanoramaJobQueue%u").
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/job_call_queue.h>
#include <job/job.h>
#include <thread/thread.h>
#include "panorama_job_queue.h"

using namespace paf;
using namespace paf::common;

struct PanoramaJobQueuePool {
	PanoramaJobQueuePool();
	void WaitAllIdle();

	job::JobQueue *queues[4];
	JobCallQueue *callQueues[4];
};

static PanoramaJobQueuePool *s_jobQueuePool = NULL;

PanoramaJobQueuePool::PanoramaJobQueuePool()
{
	job::JobQueue::Option opt;

	opt.priority = 0x10000100;
	for (uint32_t i = 0; i < 4; ++i) {
		char name[32];

		sce_paf_memset(name, 0, sizeof(name));
		sce_paf_snprintf(name, sizeof(name), "ScePanoramaJobQueue%u", i);
		queues[i] = new job::JobQueue(name, &opt);
		callQueues[i] = new JobCallQueue(string(name), queues[i]);
		int nextPrio = opt.priority + 1;

		if (nextPrio < 0x10000100)
			nextPrio = 0x10000100;
		if (nextPrio > 0x10000104)
			nextPrio = 0x10000104;
		opt.priority = nextPrio;
	}
}

void PanoramaJobQueuePool::WaitAllIdle()
{
	for (;;) {
		uint32_t i = 0;

		for (; i < 4; ++i) {
			if (callQueues[i]->NumItems() != 0)
				break;
		}
		if (i >= 4) {
			uint32_t j = 0;

			for (; j < 4; ++j) {
				if (queues[j]->NumItems() != 0)
					break;
			}
			if (j >= 4)
				break;
		}
		paf::thread::Sleep(10);
	}
}

void PanoramaJobQueueInit(void)
{
	if (s_jobQueuePool == NULL)
		s_jobQueuePool = new PanoramaJobQueuePool();
}

void PanoramaJobQueueTerm(void)
{
	if (s_jobQueuePool != NULL) {
		s_jobQueuePool->WaitAllIdle();
		for (uint32_t i = 0; i < 4; ++i) {
			if (s_jobQueuePool->callQueues[i] != NULL)
				delete s_jobQueuePool->callQueues[i];
			if (s_jobQueuePool->queues[i] != NULL)
				delete s_jobQueuePool->queues[i];
		}
		delete s_jobQueuePool;
	}
	s_jobQueuePool = NULL;
}

job::JobQueue *PanoramaJobQueueGet(int index)
{
	if (s_jobQueuePool == NULL || index < 0 || index >= 4)
		return NULL;
	return s_jobQueuePool->queues[index];
}

job::JobQueue *PanoramaJobQueueGetDefault(void)
{
	if (s_jobQueuePool != NULL)
		return job::JobQueue::default_queue;
	return NULL;
}
