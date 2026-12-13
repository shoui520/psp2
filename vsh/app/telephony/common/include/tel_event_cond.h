/*
 * tel_event_cond.h: a condition a caller waits on until one of the events it
 * names arrives ("SceTelEventCondMutex"). The waiter holds the mutex it hands
 * the condition; the condition's own mutex guards the awaited list.
 */
#ifndef TEL_EVENT_COND_H
#define TEL_EVENT_COND_H

#include "tel_common.h"

namespace telephony {
namespace gui {
namespace common {

/* what a wait ends with besides TEL_OK */
enum TelEventCondError {
	TEL_ERR_WAIT_TIMEOUT = -2146424818,	/* 0x8010280E */
	TEL_ERR_WAIT_CANCELED = -2146424817	/* 0x8010280F */
};

class TelEventCond {
public:
	TelEventCond(paf::thread::Mutex &mutex, const char *name);
	~TelEventCond();

	/* every later wait ends at once with TEL_ERR_WAIT_CANCELED */
	void Disable();

	/* waits for a notify; TEL_ERR_WAIT_TIMEOUT when the time runs out */
	TelephonyResult Wait(int timeout);
	/* waits until one of the events arrives; the list then holds just that event */
	TelephonyResult WaitForEvents(
		int timeout, TelEventList *events);
	/* wakes the waiter when it awaits this event, or any waiter when none names events */
	void OnEvent(const TelEventInfo &event);
	/* wakes one waiter; a wait for events ends with TEL_ERR_WAIT_CANCELED */
	void Cancel();
	/* wakes every waiter; a wait for events ends with TEL_ERR_WAIT_CANCELED */
	void CancelAll();

private:
	TelEventList *m_events;
	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
	int m_result;
	bool m_enabled;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_EVENT_COND_H */
