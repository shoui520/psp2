#include <stddef.h>
#include "tel_set_job_queue.h"

namespace telephony {
namespace settings {

namespace {

static paf::job::JobQueue *s_jobQueue = NULL;

} /* namespace */

/* 0x810F6364 */
int TelSetJobQueue::Initialize()
{
	if (s_jobQueue == NULL) {
		paf::job::JobQueue::Option option;

		option.numThreads = 1;
		option.priority = 0x10000100;
		option.stackSize = 0x4000;
		s_jobQueue = new paf::job::JobQueue("SceTelRegGuiJobQueue", &option);
	}
	return 0;
}

/* 0x810F63D4 */
int TelSetJobQueue::Terminate()
{
	if (s_jobQueue != NULL) {
		s_jobQueue->CancelAllItems();
		if (s_jobQueue != NULL) {
			delete s_jobQueue;
		}
		s_jobQueue = NULL;
	}
	return 0;
}

/* 0x810F640A */
int TelSetJobQueue::Enqueue(paf::common::SharedPtr<paf::job::JobItem> &item)
{
	if (s_jobQueue != NULL)
		s_jobQueue->Enqueue(item);
	return 0;
}

} /* namespace settings */
} /* namespace telephony */
