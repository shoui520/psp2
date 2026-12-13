/*
 * tel_sync_object.cpp: TelSyncObject (SceTelReg 3.650.011-CEX: 0x81038A48..0x81038CF0).
 */
#include <stddef.h>
#include "tel_sync_object.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<telephony::TelEventInfo>, paf::allocator<paf::common::SharedPtr<telephony::TelEventInfo> >)

namespace telephony {
namespace gui {
namespace common {

/* 0x81038A48 */
TelSyncObject::TelSyncObject()
	: m_mutex("SceTelSyncObject", 0), m_cond(m_mutex, "SceTelSyncObjectCond")
{
}

/* 0x81038A84 */
TelSyncObject::~TelSyncObject()
{
}

/* 0x81038AEE */
TelephonyResult TelSyncObject::Wait(int timeout, const TelSyncObjectAnswer *answers,
				    SceUInt32 answerCount)
{
	TelephonyResult ret;

	if (answerCount == 0)
		return ret;

	paf::vector<paf::common::SharedPtr<TelEventInfo> > events;

	for (SceUInt32 idx = 0; idx < answerCount; ++idx)
		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(answers[idx].m_eventId, -1, -1)));

	m_mutex.Lock();
	ret = m_cond.WaitForEvents(timeout, &events);
	m_mutex.Unlock();
	if (ret.GetCode() != TEL_OK)
		return ret;

	if (events.size() != 1) {
		ret.SetCode(TEL_SYNC_OBJECT_ERR_NO_ANSWER);
		return ret;
	}

	int result = TEL_OK;

	for (SceUInt32 idx = 0; idx < answerCount; ++idx) {
		if (events[0]->GetEventId() == answers[idx].m_eventId) {
			result = answers[idx].m_result;
			if (result == TelSyncObjectAnswer::RESULT_EVENT_ARG)
				result = events[0]->GetEventArg();
			else if (result == TelSyncObjectAnswer::RESULT_EVENT_RESULT)
				result = events[0]->GetEventResult();
			break;
		}
		result = TEL_ERR_IO_FAILED;
	}
	ret.SetCode(result);
	return ret;
}

/* 0x81038CDA */
void TelSyncObject::OnEvent(const TelEventInfo &event)
{
	m_cond.OnEvent(event);
}

/* 0x81038CE4 */
void TelSyncObject::Cancel()
{
	m_cond.Cancel();
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
