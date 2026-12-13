/*
 * tel_shell_service_client_wrapper.cpp: TelShellServiceClientWrapper
 * (SceTelReg 3.650.011-CEX: 0x81038CF0..0x81038D41, 0x810397C8..0x8103A453).
 */
#include <stddef.h>
#include "tel_shell_service_client_wrapper.h"

namespace telephony {
namespace gui {
namespace common {

namespace {

/* how a logic event of the shell service reaches the observers */
struct TelLogicEventMapping {
	int m_logicEventId;
	/* 2: an SMS event, which carries the message's id */
	int m_category;
	int m_eventId;
};

/* the logic events the wrapper passes on, and the events they become */
TelLogicEventMapping s_logicEventMappings[] = {
	{ 0x420, 0, 0x20009 }, { 0x421, 0, 0x2000A }, { 0x40F, 0, 0x20003 },
	{ 0x411, 0, 0x20004 }, { 0x409, 0, 0x20005 }, { 0x40E, 0, 0x20006 },
	{ 0x40A, 0, 0x20004 }, { 0x410, 0, 0x20006 }, { 0x41E, 0, 0x20001 },
	{ 0x41F, 0, 0x20002 }, { 0x422, 0, 0x20007 }, { 0x423, 0, 0x20008 },
	{ 0x501, 0, 0x20010 }, { 0x502, 0, 0x20011 }, { 0x425, 0, 0x20012 },
	{ 0x426, 0, 0x20013 }, { 0x427, 0, 0x20014 }, { 0x428, 0, 0x20015 },
	{ 0x42B, 0, 0x2001C }, { 0x42C, 0, 0x2001D }, { 0x42E, 0, 0x20019 },
	{ 0x42F, 0, 0x20016 }, { 0x430, 0, 0x20017 }, { 0x431, 0, 0x20018 },
	{ 0x405, 0, 0x2001E }, { 0x437, 0, 0x20020 }, { 0x438, 0, 0x20021 },
	{ 0x439, 0, 0x20022 }, { 0x43A, 0, 0x20023 }, { 0x43B, 0, 0x20025 },
	{ 0x432, 0, 0x2001F }, { 0x434, 0, 0x2002B }, { 0x43F, 0, 0x2002C },
	{ 0x440, 0, 0x2002D }, { 0x501, 0, 0x20010 }, { 0x502, 0, 0x20011 },
	{ 0x503, 0, 0x20026 }, { 0x504, 0, 0x20027 }, { 0x509, 2, 0x20028 },
	{ 0x50A, 0, 0x20029 }, { 0x50B, 2, 0x20030 }
};

/* the events that answer the product code call */
const TelSyncObjectAnswer s_productCodeAnswers[] = {
	{ 0x20019, TelSyncObjectAnswer::RESULT_EVENT_ARG },
	{ 0x20020, 0 },
	{ 0x20021, TelSyncObjectAnswer::RESULT_EVENT_ARG }
};

/* the product codes the GUI tells apart; the rest are shown as this one */
const int kProductCodeCount = 7;
const int kProductCodeOther = 3;

} /* namespace */

/* an SMS event: the id of the message it is about */
class TelSmsMessageIdEvent : public TelEventInfo {
public:
	TelSmsMessageIdEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(2);
	}
	TelSmsMessageIdEvent(const TelSmsMessageIdEvent &src)
		: TelEventInfo(src), m_messageId(src.m_messageId)
	{
		SetCategory(2);
	}
	virtual ~TelSmsMessageIdEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			new (telGetAllocator()) TelSmsMessageIdEvent(*this));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_messageId.IsValid(); }
	virtual void SetEventData(const TelSmsMessageId &messageId) { m_messageId = messageId; }
	virtual void GetEventData(TelSmsMessageId *outId) const { *outId = m_messageId; }
	virtual const TelSmsMessageId &GetEventData() const { return m_messageId; }

private:
	TelSmsMessageId m_messageId;
};

/* 0x81038CF0 */
TelShellServiceClientWrapper::TelShellServiceClientWrapper(TelSyncObjectInterface *syncObject)
	: TelObservableImpl<TelObservableInterface>("SceTelShellServiceClientWrapper"),
	  m_syncObject(syncObject)
{
}

/* 0x8103A3EE */
TelShellServiceClientWrapper::~TelShellServiceClientWrapper()
{
	if (m_syncObject != NULL)
		delete m_syncObject;
	m_syncObject = NULL;
}

/* 0x810397C8 */
TelephonyResult TelShellServiceClientWrapper::GetProductCode(int *productCode)
{
	TelephonyResult ret;

	int err = sceTelephonyInternalGetProductCode(productCode);
	if (err != SCE_OK)
		ret.SetCode(err);
	ret = m_syncObject->Wait(0, s_productCodeAnswers, 0);
	if (ret.GetCode() == TEL_OK) {
		int code = *productCode;
		if (code < 0)
			code = 0;
		*productCode = code % 100;
		if (*productCode >= kProductCodeCount)
			*productCode = kProductCodeOther;
	}
	return ret;
}

/* 0x8103A23C */
void TelShellServiceClientWrapper::NotifyLogicEvent(const TelEventInfo &logicEvent,
						    const SceUInt64 *messageId)
{
	for (SceUInt32 i = 0;
	     i < sizeof(s_logicEventMappings) / sizeof(s_logicEventMappings[0]); ++i) {
		if (s_logicEventMappings[i].m_logicEventId != logicEvent.GetEventId())
			continue;

		if (s_logicEventMappings[i].m_category == 2) {
			TelSmsMessageId id(*messageId);
			TelSmsMessageIdEvent event(s_logicEventMappings[i].m_eventId,
						   logicEvent.GetEventArg(), logicEvent.GetEventResult());
			event.SetEventData(id);
			NotifyObservers(event);
			m_syncObject->OnEvent(event);
		} else {
			TelEventInfo event(s_logicEventMappings[i].m_eventId, logicEvent.GetEventArg(),
					   logicEvent.GetEventResult());
			NotifyObservers(event);
			m_syncObject->OnEvent(event);
		}
		return;
	}
}

/* 0x8103A35E */
void TelShellServiceClientWrapper::OnGeneralLogicEvent(
	const SceTelephonyInternalGeneralLogicEvent *logicEvent, void *arg)
{
	TelShellServiceClientWrapper *wrapper = static_cast<TelShellServiceClientWrapper *>(arg);

	if (wrapper != NULL && logicEvent != NULL) {
		TelEventInfo event(logicEvent->eventId, logicEvent->eventArg, logicEvent->eventResult);
		wrapper->NotifyLogicEvent(event, NULL);
	}
}

/* 0x8103A3A4 */
void TelShellServiceClientWrapper::OnSmsLogicEvent(
	const SceTelephonyInternalSmsLogicEvent *logicEvent, void *arg)
{
	TelShellServiceClientWrapper *wrapper = static_cast<TelShellServiceClientWrapper *>(arg);

	if (wrapper != NULL && logicEvent != NULL) {
		TelEventInfo event(logicEvent->eventId, logicEvent->eventArg, logicEvent->eventResult);
		wrapper->NotifyLogicEvent(event, &logicEvent->messageId);
	}
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
