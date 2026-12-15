/*
 * tel_init_job_queue.cpp: TelInitJobQueue ("SceTelInitJobQueue")
 * (3.650.011-CEX: 0x810004d4..0x810005a7).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <job/job.h>
#include "src/tel_init_gui.h"

using namespace telephony;
using namespace telephony::initial_check;

namespace {
static paf::job::JobQueue *s_jobQueue = NULL;
} /* namespace */

TelephonyResult TelInitJobQueue::Initialize()
{
	TelephonyResult ret;

	if (s_jobQueue == NULL) {
		paf::job::JobQueue::Option opt;

		opt.priority = 0x1000010A;
		opt.stackSize = 0x1000;
		opt.numThreads = 1;
		s_jobQueue = new (telGetAllocator()) paf::job::JobQueue("SceTelInitJobQueue", &opt);
		if (s_jobQueue == NULL)
			ret.SetCode(TEL_INIT_ERR_NO_MEMORY);
	}
	return ret;
}

TelephonyResult TelInitJobQueue::Terminate()
{
	TelephonyResult ret;

	if (s_jobQueue != NULL) {
		s_jobQueue->CancelAllItems();
		s_jobQueue->WaitEmpty();
		delete s_jobQueue;
		s_jobQueue = NULL;
	}
	return ret;
}

paf::job::JobQueue *TelInitJobQueue::GetJobQueue()
{
	return s_jobQueue;
}
