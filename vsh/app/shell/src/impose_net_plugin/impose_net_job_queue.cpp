/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * Job queue manager owning the 4 plugin worker queues.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <job/job.h>
#include "impose_net_plugin.h"

using namespace paf::job;

static ImposeNetJobQueueManager *s_jobQueueMgr = NULL;

static const char *s_queueNames[ImposeNetJobQueueManager::QUEUE_COUNT] = {
	"SceImposeNetRootJobQueue",
	"SceImposeNetDefaultJobQueue",
	"SceImposeNetAppLaunchJobQueue",
	"SceImposeNetWaitConnJobQueue"
};

void ImposeNetJobQueueManager::Create(void)
{
	if (s_jobQueueMgr == NULL) {
		ImposeNetJobQueueManager *mgr = new ImposeNetJobQueueManager();

		if (mgr != NULL) {
			mgr->m_queues[0] = NULL;
			mgr->m_queues[1] = NULL;
			mgr->m_queues[2] = NULL;
			mgr->m_queues[3] = NULL;
		}
		s_jobQueueMgr = mgr;
	}
}

void ImposeNetJobQueueManager::Destroy(void)
{
	if (s_jobQueueMgr != NULL) {
		delete s_jobQueueMgr;
		s_jobQueueMgr = NULL;
	}
}

ImposeNetJobQueueManager *ImposeNetJobQueueManager::GetInstance(void)
{
	return s_jobQueueMgr;
}

JobQueue *ImposeNetJobQueueManager::GetQueue(int32_t index)
{
	return m_queues[index];
}

void ImposeNetJobQueueManager::InitQueues(void)
{
	JobQueue::Option opt;

	opt.priority = 0x10000100;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;

	m_queues[QUEUE_ROOT] = new JobQueue(s_queueNames[QUEUE_ROOT], &opt);
	m_queues[QUEUE_DEFAULT] = new JobQueue(s_queueNames[QUEUE_DEFAULT], &opt);
	m_queues[QUEUE_APP_LAUNCH] = new JobQueue(s_queueNames[QUEUE_APP_LAUNCH], &opt);
	m_queues[QUEUE_WAIT_CONN] = new JobQueue(s_queueNames[QUEUE_WAIT_CONN], &opt);
}

ImposeNetJobQueueManager::~ImposeNetJobQueueManager()
{
	for (int32_t i = 0; i < QUEUE_COUNT; ++i) {
		if (m_queues[i] != NULL) {
			m_queues[i]->CancelAllItems();
			m_queues[i]->WaitEmpty();
			delete m_queues[i];
			m_queues[i] = NULL;
		}
	}
}
