/*
 * tel_reg_job_queue.cpp: TelRegJobQueue (3.650.011-CEX: 0x81004BA0..0x81004D57).
 */
#include <stddef.h>
#include <thread/thread.h>
#include "tel_reg_job_queue.h"

namespace telephony {
namespace reg {
namespace gui {

namespace {

static paf::job::JobQueue *s_jobQueue = NULL;
static paf::thread::Mutex s_jobQueueMutex("SceTelRegJobQueueMuex", 0);

} /* namespace */

/* 0x81004BA0 */
TelephonyResult TelRegJobQueue::Initialize()
{
	TelephonyResult ret;

	s_jobQueueMutex.Lock();
	if (s_jobQueue == NULL) {
		paf::job::JobQueue::Option option;

		option.numThreads = 1;
		option.priority = 0x10000100;
		option.stackSize = 0x4000;
		s_jobQueue = new paf::job::JobQueue("SceTelRegJobQueue", &option);
		if (s_jobQueue == NULL)
			ret.SetCode(ERROR_NO_MEMORY);
	}
	s_jobQueueMutex.Unlock();
	return ret;
}

/* 0x81004C40 */
TelephonyResult TelRegJobQueue::Terminate()
{
	TelephonyResult ret;

	s_jobQueueMutex.Lock();
	if (s_jobQueue != NULL) {
		s_jobQueue->CancelAllItems();
		s_jobQueue->WaitEmpty();
		delete s_jobQueue;
		s_jobQueue = NULL;
	}
	s_jobQueueMutex.Unlock();
	return ret;
}

/* 0x81004C92 */
TelephonyResult TelRegJobQueue::Enqueue(paf::common::SharedPtr<paf::job::JobItem> &item)
{
	TelephonyResult ret;

	s_jobQueueMutex.Lock();
	if (s_jobQueue != NULL)
		s_jobQueue->Enqueue(item);
	else
		ret.SetCode(ERROR_NOT_INITIALIZED);
	s_jobQueueMutex.Unlock();
	return ret;
}

/* 0x81004CD2 */
TelephonyResult TelRegJobQueue::CancelAll()
{
	TelephonyResult ret;

	s_jobQueueMutex.Lock();
	if (s_jobQueue != NULL)
		s_jobQueue->CancelAllItems();
	s_jobQueueMutex.Unlock();
	return ret;
}

/* 0x81004D02 */
paf::job::JobQueue *TelRegJobQueue::GetJobQueue()
{
	paf::job::JobQueue *jobQueue;

	s_jobQueueMutex.Lock();
	jobQueue = s_jobQueue;
	s_jobQueueMutex.Unlock();
	return jobQueue;
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
