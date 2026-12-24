/*
 * The application's job queues (kids_app_job_queue.h).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/job_call_queue.h>
#include <job/job.h>
#include <thread/thread.h>
#include "kids_app_job_queue.h"

using namespace paf;

#define JOB_QUEUE_COUNT			4
#define JOB_QUEUE_PRIORITY_HIGHEST	0x10000100
#define JOB_QUEUE_PRIORITY_LOWEST	0x10000104
#define JOB_QUEUE_STACK_SIZE		0x4000
/* the second queue's threads have more */
#define JOB_QUEUE_LARGE_INDEX		1
#define JOB_QUEUE_LARGE_STACK_SIZE	0x14000

class KidsAppJobQueuePool {
public:
	KidsAppJobQueuePool(const KidsAppJobQueueOption &option);
	~KidsAppJobQueuePool();

	void WaitAllIdle();

	job::JobQueue *m_queues[JOB_QUEUE_COUNT];
	common::JobCallQueue *m_callQueues[JOB_QUEUE_COUNT];
};

static KidsAppJobQueuePool *s_jobQueuePool = NULL;

static inline int ClampPriority(int priority)
{
	if (priority < JOB_QUEUE_PRIORITY_HIGHEST)
		priority = JOB_QUEUE_PRIORITY_HIGHEST;
	return priority < JOB_QUEUE_PRIORITY_LOWEST ? priority : JOB_QUEUE_PRIORITY_LOWEST;
}

KidsAppJobQueuePool::KidsAppJobQueuePool(const KidsAppJobQueueOption &queueOption)
{
	job::JobQueue::Option option;

	option.priority = JOB_QUEUE_PRIORITY_HIGHEST;
	for (uint32_t i = 0; i < JOB_QUEUE_COUNT; ++i) {
		char name[32] = { '\0' };

		sce_paf_snprintf(name, sizeof(name), "SceKidsAppJobQueue%u", i);
		option.stackSize = i == JOB_QUEUE_LARGE_INDEX ? JOB_QUEUE_LARGE_STACK_SIZE :
								  JOB_QUEUE_STACK_SIZE;
		m_queues[i] = new job::JobQueue(name, &option);
		m_callQueues[i] = new common::JobCallQueue(string(name), m_queues[i]);

		option.priority = ClampPriority(option.priority + 1);
	}
}

inline KidsAppJobQueuePool::~KidsAppJobQueuePool()
{
	WaitAllIdle();
	for (uint32_t i = 0; i < JOB_QUEUE_COUNT; ++i) {
		if (m_callQueues[i] != NULL)
			delete m_callQueues[i];
		if (m_queues[i] != NULL)
			delete m_queues[i];
	}
}

void KidsAppJobQueueInitialize(const KidsAppJobQueueOption &option)
{
	if (s_jobQueuePool == NULL)
		s_jobQueuePool = new KidsAppJobQueuePool(option);
}

void KidsAppJobQueuePool::WaitAllIdle()
{
	for (;;) {
		uint32_t i = 0;

		for (; i < JOB_QUEUE_COUNT; ++i) {
			if (m_callQueues[i]->NumItems() != 0)
				break;
		}
		if (i >= JOB_QUEUE_COUNT) {
			uint32_t j = 0;

			for (; j < JOB_QUEUE_COUNT; ++j) {
				if (m_queues[j]->NumItems() != 0)
					break;
			}
			if (j >= JOB_QUEUE_COUNT)
				break;
		}
		thread::Sleep(10);
	}
}

void KidsAppJobQueueTerminate()
{
	if (s_jobQueuePool != NULL)
		delete s_jobQueuePool;
	s_jobQueuePool = NULL;
}

job::JobQueue *KidsAppJobQueueGetDefault()
{
	if (s_jobQueuePool == NULL)
		return NULL;
	return job::JobQueue::default_queue;
}
