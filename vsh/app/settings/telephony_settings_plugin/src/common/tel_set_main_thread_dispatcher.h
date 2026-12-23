#ifndef TEL_SET_MAIN_THREAD_DISPATCHER_H
#define TEL_SET_MAIN_THREAD_DISPATCHER_H

#include "tel_common.h"

namespace telephony {
namespace settings {

class TelSetMainThreadDispatcher {
public:
	TelSetMainThreadDispatcher() {}
	virtual ~TelSetMainThreadDispatcher();

	int PostMainThread(const TelEventInfo &event);
	static void OnMainThreadCallback(void *arg);

	virtual void OnHandleEvent(const TelEventInfo &event) {}
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_SET_MAIN_THREAD_DISPATCHER_H */
