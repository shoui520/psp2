/*
 * tel_main_thread_dispatcher.cpp: TelMainThreadDispatcher, which moves an event
 * onto paf's main thread (SceTelReg 3.650.011-CEX: 0x81034FBE..0x810351BD).
 */
#include <stddef.h>
#include <scetypes.h>
#include <thread/thread.h>
#include "tel_main_thread_dispatcher.h"

namespace telephony {
namespace gui {
namespace common {

namespace {

/* the receiver and the event copy a queued call carries */
struct TelMainThreadDispatchParam {
	TelMainThreadDispatchParam(TelMainThreadDispatcher *dispatcher,
				   paf::common::SharedPtr<const TelObject> event)
		: receiver(dispatcher), eventInfo(event)
	{
	}

	TelMainThreadDispatcher *receiver;
	paf::common::SharedPtr<const TelObject> eventInfo;
};

} /* namespace */

/* 0x81034FBE */
TelMainThreadDispatcher::TelMainThreadDispatcher()
{
}

/* 0x81034FCC */
TelMainThreadDispatcher::~TelMainThreadDispatcher()
{
}

/* 0x81034FFE */
TelephonyResult TelMainThreadDispatcher::PostMainThread(const TelEventInfo &event)
{
	TelephonyResult result;
	paf::thread::CallQueue *callQueue = &paf::thread::CallQueue::main_thread_callqueue;

	if (callQueue != NULL) {
		TelMainThreadDispatchParam *param =
			new (telGetAllocator()) TelMainThreadDispatchParam(this, event.Clone());
		callQueue->Enqueue(NULL, OnMainTheadDispatcher, param);
	}
	return result;
}

/* 0x8103514E */
void TelMainThreadDispatcher::OnMainTheadDispatcher(void *arg)
{
	TelMainThreadDispatchParam *param = static_cast<TelMainThreadDispatchParam *>(arg);

	if (param == NULL)
		return;
	if (param->receiver != NULL)
		param->receiver->OnMainThreadEvent(
			static_cast<const TelEventInfo *>(param->eventInfo.get()));
	delete param;
}

/* 0x810351B8 */
void TelMainThreadDispatcher::OnMainThreadEvent(const TelEventInfo *event)
{
	(void)event;
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
