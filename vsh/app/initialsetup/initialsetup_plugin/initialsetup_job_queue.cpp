/*
 * initialsetup_job_queue: shared background job queue singleton
 * (0x81021110..0x8102138c).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <common/shared_ptr.h>
#include <job/job.h>
#include "initialsetup_plugin.h"

using namespace paf;

InitialSetupJobQueue::~InitialSetupJobQueue()
{
}

InitialSetupJobQueue *InitialSetupJobQueue::Instance()
{
	static InitialSetupJobQueue s_instance;
	return &s_instance;
}

void InitialSetupJobQueue::Init()
{
	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x10000100;
	opt.stackSize = 0x4000;
	m_queue = common::SharedPtr<job::JobQueue>(
		new job::JobQueue("SceInitialSetupJobQueue", &opt));
}

int32_t InitialSetupJobQueue::Shutdown()
{
	m_queue->CancelAllItems();
	m_queue->WaitEmpty();
	m_queue.reset();
	return 0;
}

job::JobQueue *InitialSetupJobQueue::GetQueue()
{
	return m_queue.get();
}
