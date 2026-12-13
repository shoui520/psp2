/*
 * tel_event_cond.cpp: TelEventCond (SceTelReg 3.650.011-CEX: 0x8102808C..0x81028430).
 */
#include <stddef.h>
#include "tel_event_cond.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<telephony::TelEventInfo>, paf::allocator<paf::common::SharedPtr<telephony::TelEventInfo> >)
PAF_VECTOR_NOINLINE_CLEAR(paf::common::SharedPtr<telephony::TelEventInfo>, paf::allocator<paf::common::SharedPtr<telephony::TelEventInfo> >)

namespace telephony {
namespace gui {
namespace common {

/* 0x8102808C */
TelEventCond::TelEventCond(paf::thread::Mutex &mutex, const char *name)
	: m_events(NULL), m_mutex("SceTelEventCondMutex", 0), m_cond(mutex, name, 0),
	  m_result(TEL_OK), m_enabled(true)
{
}

/* 0x810280C8 */
TelEventCond::~TelEventCond()
{
}

/* 0x810280E0 */
void TelEventCond::Disable()
{
	m_mutex.Lock();
	m_enabled = false;
	m_mutex.Unlock();
}

/* 0x810280FC */
TelephonyResult TelEventCond::Wait(int timeout)
{
	TelephonyResult ret;

	m_result = TEL_OK;
	m_mutex.Lock();
	if (m_enabled) {
		m_mutex.Unlock();
		int waitResult = m_cond.Wait(timeout);
		if (waitResult != SCE_OK) {
			if (waitResult == 1)
				ret.SetCode(TEL_ERR_WAIT_TIMEOUT);
			else
				ret.SetCode(waitResult);
		}
	} else {
		m_result = TEL_ERR_WAIT_CANCELED;
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		m_mutex.Unlock();
	}
	return ret;
}

/* 0x81028172 */
TelephonyResult TelEventCond::WaitForEvents(
	int timeout, TelEventList *events)
{
	TelephonyResult ret;

	m_mutex.Lock();
	m_events = events;
	m_mutex.Unlock();

	ret = Wait(timeout);

	m_mutex.Lock();
	m_events = NULL;
	if (m_result != TEL_OK)
		ret.SetCode(m_result);
	m_mutex.Unlock();
	return ret;
}

/* 0x81028246 */
void TelEventCond::OnEvent(const TelEventInfo &event)
{
	m_mutex.Lock();
	if (m_events != NULL) {
		bool awaited = false;

		for (TelEventList::iterator it =
			     m_events->begin();
		     it != m_events->end(); ++it) {
			if ((*it)->GetEventId() == event.GetEventId())
				awaited = true;
		}
		if (awaited) {
			m_events->clear();
			m_events->push_back(
				paf::common::static_pointer_cast<TelEventInfo>(event.Clone()));
			m_cond.Notify();
		}
	} else {
		m_cond.Notify();
	}
	m_mutex.Unlock();
}

/* 0x810283C4 */
void TelEventCond::Cancel()
{
	m_mutex.Lock();
	if (m_events != NULL && m_events->size() != 0) {
		m_result = TEL_ERR_WAIT_CANCELED;
		m_events->clear();
	}
	m_cond.Notify();
	m_mutex.Unlock();
}

/* 0x810283F8 */
void TelEventCond::CancelAll()
{
	m_mutex.Lock();
	if (m_events != NULL && m_events->size() != 0) {
		m_result = TEL_ERR_WAIT_CANCELED;
		m_events->clear();
	}
	m_cond.NotifyAll();
	m_mutex.Unlock();
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
