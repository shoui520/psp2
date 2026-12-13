/*
 * tel_main_thread_dispatcher.h: the base of the telephony classes that handle
 * their events on paf's main thread. PostMainThread clones an event and queues
 * it on paf's main-thread call queue; OnMainTheadDispatcher hands the copy to
 * the receiver's OnMainThreadEvent there.
 */
#ifndef TEL_MAIN_THREAD_DISPATCHER_H
#define TEL_MAIN_THREAD_DISPATCHER_H

#include "tel_common.h"

namespace telephony {
namespace gui {
namespace common {

class TelMainThreadDispatcher {
public:
	TelMainThreadDispatcher();
	virtual ~TelMainThreadDispatcher();

	/* queues a copy of the event for OnMainThreadEvent on the main thread */
	TelephonyResult PostMainThread(const TelEventInfo &event);

	/* the main-thread call queue's callback */
	static void OnMainTheadDispatcher(void *arg);

protected:
	virtual void OnMainThreadEvent(const TelEventInfo *event);
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_MAIN_THREAD_DISPATCHER_H */
