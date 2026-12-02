/*
 * SceAuthResetPlugin: singleton background job queue.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <job/job.h>
#include "auth_reset_plugin.h"

using namespace paf;

AuthResetJobQueue::~AuthResetJobQueue()
{
}

AuthResetJobQueue *AuthResetJobQueue::GetInstance()
{
	static AuthResetJobQueue s_instance;
	return &s_instance;
}

void AuthResetJobQueue::Initialize()
{
	job::JobQueue::Option opt;

	opt.priority = 0x1000010A;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	m_queue = common::SharedPtr<job::JobQueue>(new job::JobQueue("SceAuthResetJobQueue", &opt));
}

int AuthResetJobQueue::Finalize()
{
	m_queue->CancelAllItems();
	m_queue->WaitEmpty();
	m_queue.reset();
	return 0;
}

job::JobQueue *AuthResetJobQueue::GetQueue()
{
	return m_queue.get();
}
