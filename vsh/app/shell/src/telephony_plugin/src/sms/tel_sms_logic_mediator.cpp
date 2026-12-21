/*
 * tel_sms_logic_mediator.cpp: full SMS mediator and action handler.
 * 3.650.011-CEX: 0x812517EC..0x81252F73, vtables 0x815363B8 / 0x8153652C.
 */
#include <stddef.h>
#include <scetypes.h>
#include <thread/thread.h>
#include "../tel_internal.h"
#include "../dbmanager/tel_sms_dbmanager.h"

extern "C" {
int sceKernelPowerLock(int type);
int sceKernelPowerUnlock(int type);
void *_ZnwjPN3paf6memory13HeapAllocatorE(size_t size, void *allocator);
}

namespace telephony {

/* Event carrying a list of TelSmsMessageId (vtable 0x815364F8). */
class TelSmsMessageIdListPayloadEvent : public TelEventInfo {
public:
	TelSmsMessageIdListPayloadEvent(int eventId, const paf::vector<TelSmsMessageId> &ids)
		: TelEventInfo(eventId, -1, -1)
	{
		m_messageIds.GetItems() = ids;
		SetCategory(4);
	}
	virtual ~TelSmsMessageIdListPayloadEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(new (telGetAllocator()) TelSmsMessageIdListPayloadEvent(*this));
	}
	virtual void SetEventData(const paf::vector<TelSmsMessageId> &ids)
	{
		m_messageIds.GetItems() = ids;
	}
	virtual void GetEventData(paf::vector<TelSmsMessageId> *outIds) const
	{
		*outIds = m_messageIds.GetItems();
	}
	virtual const paf::vector<TelSmsMessageId> &GetMessageIds() const { return m_messageIds.GetItems(); }

private:
	TelObjectList<TelSmsMessageId> m_messageIds;
};

/* 0x81252CA0..0x81252F73: SMS action executor invoked by state machine. */
__attribute__((noinline)) TelSmsLogicAction::TelSmsLogicAction(TelSmsLogicMediator *mediator,
							       TelSmsSender *sender,
							       TelSmsReceiver *receiver)
	: m_mediator(mediator),
	  m_sender(sender),
	  m_receiver(receiver)
{
}

TelSmsLogicAction::~TelSmsLogicAction()
{
}

void TelSmsLogicAction::SetCurrentMessageId(const TelSmsMessageId &messageId)
{
	m_currentMessageId = messageId;
}

void TelSmsLogicAction::ExecuteSend(const TelSmsMessageId &messageId)
{
	TelephonyResult res = m_sender->SendMessage(messageId);
	TelSmsMessageIdEvent ev(1285, res.GetCode(), messageId);
	m_mediator->PostNormalEvent(ev);
}

void TelSmsLogicAction::ExecuteResend(const TelSmsMessageId &messageId)
{
	TelephonyResult res = m_sender->SendMessage(messageId);
	TelSmsMessageIdEvent ev(1286, res.GetCode(), messageId);
	m_mediator->PostNormalEvent(ev);
}

void TelSmsLogicAction::ExecuteReceive()
{
	bool hasMore = false;
	bool receivedAny = false;
	bool class0Flag = false;

	sceKernelPowerLock(0);
	TelephonyResult res = m_receiver->ReceiveNextSms(&hasMore, &receivedAny, &class0Flag);
	sceKernelPowerUnlock(0);

	if (receivedAny) {
		TelEventInfo ev(1288, -1, -1);
		m_mediator->DispatchToListeners(ev);
	}
	if (hasMore || class0Flag) {
		TelEventInfo ev(1287, res.GetCode(), -1);
		m_mediator->PostUrgentEvent(ev);
	} else {
		TelSmsMessageId emptyId;
		TelSmsMessageIdEvent ev(261, emptyId);
		m_mediator->PostNormalEvent(ev);
	}
}

/* 0x812517EC */
TelSmsLogicMediator::TelSmsLogicMediator(TelSmsSender *sender,
					 TelSmsReceiver *receiver,
					 TelBbmcAdapterInterface *bbmcAdapter,
					 TelSmsDbManager *dbManager)
	: TelSmsLogicMediatorBase("SceTelSmsLogicMediatorObsv"),
	  TelMessageThread("SceTelSmsLogicMediator", 0x1000010E, 0x4000u),
	  m_eventCallback(NULL),
	  m_callbackUserData(NULL),
	  m_callbackMutex("SceTelSmsLogicMediatorCb", 0),
	  m_receiveCountMutex("SceTelSmsLogicMediatorRf", 0),
	  m_legacyCallback(NULL),
	  m_legacyUserData(NULL),
	  m_sender(sender),
	  m_receiver(receiver),
	  m_bbmcAdapter(bbmcAdapter),
	  m_dbManager(dbManager),
	  m_action(NULL),
	  m_stateMachine(NULL),
	  m_pendingReceiveCount(0)
{
}

/* 0x812518CC / 0x8125196E */
TelSmsLogicMediator::~TelSmsLogicMediator()
{
}

/* 0x8125197E */
TelephonyResult TelSmsLogicMediator::Initialize()
{
	void *actionMem = _ZnwjPN3paf6memory13HeapAllocatorE(sizeof(TelSmsLogicAction), telGetAllocator());
	m_action = actionMem
		? new (actionMem) TelSmsLogicAction(this, m_sender, m_receiver)
		: NULL;

	void *smMem = _ZnwjPN3paf6memory13HeapAllocatorE(sizeof(TelSmsLogicMediatorContext), telGetAllocator());
	m_stateMachine = smMem
		? new (smMem) TelSmsLogicMediatorContext(*m_action)
		: NULL;

	m_sender->AddObserver(this);
	m_receiver->AddObserver(this);
	m_bbmcAdapter->AddObserver(this);
	m_dbManager->AddObserver(this);

	return StartThread(NULL);
}

/* 0x81251A92 */
TelephonyResult TelSmsLogicMediator::Terminate()
{
	StopThread();

	m_dbManager->RemoveObserver(this);
	m_receiver->RemoveObserver(this);
	m_sender->RemoveObserver(this);
	m_bbmcAdapter->RemoveObserver(this);

	if (m_stateMachine != NULL) {
		delete m_stateMachine;
		m_stateMachine = NULL;
	}
	if (m_action != NULL) {
		delete m_action;
		m_action = NULL;
	}
	return TelephonyResult();
}

/* 0x81251B26 */
TelephonyResult TelSmsLogicMediator::PostNormalEvent(const TelEventInfo &event)
{
	return PostMessage(event);
}

/* 0x81251B74 */
TelephonyResult TelSmsLogicMediator::PostUrgentEvent(const TelEventInfo &event)
{
	return PostUrgentMessage(event);
}

/* 0x81251BC2 */
TelephonyResult TelSmsLogicMediator::GetServiceState(int *outState)
{
	*outState = 0;
	return TelephonyResult();
}

/* 0x81251BD0 */
int TelSmsLogicMediator::SetEventCallback(TelSmsEventCallback callback, void *userData)
{
	m_callbackMutex.Lock();
	m_eventCallback = callback;
	m_callbackUserData = userData;
	m_callbackMutex.Unlock();
	return 0;
}

/* 0x81251BF4 */
int TelSmsLogicMediator::SetLegacyCallback(TelSmsLegacyCallback callback, void *userData)
{
	m_callbackMutex.Lock();
	m_legacyCallback = callback;
	m_legacyUserData = userData;
	m_callbackMutex.Unlock();
	return 0;
}

/* 0x81251C1C */
TelephonyResult TelSmsLogicMediator::GetDbPath(paf::string *outPath)
{
	return m_dbManager->GetDbPath(outPath);
}

/* 0x81251C62 */
int TelSmsLogicMediator::SendSms(const TelSmsMessageId &messageId)
{
	TelSmsMessageIdEvent ev(259, messageId);
	PostNormalEvent(ev);
	return 0;
}

/* 0x81251CF4 */
int TelSmsLogicMediator::ResendSms(const TelSmsMessageId &messageId)
{
	TelSmsMessageIdEvent ev(260, messageId);
	PostNormalEvent(ev);
	return 0;
}

/* 0x81251D86 */
int TelSmsLogicMediator::UpdateSmsStatus(const TelSmsMessageId &messageId, int status)
{
	TelSmsMessageIdEvent ev(262, status, messageId);
	PostUrgentMessage(ev);
	return 0;
}

/* 0x81251E24 */
int TelSmsLogicMediator::DeleteSmsList(const paf::vector<TelSmsMessageId> &messageIds)
{
	TelSmsMessageIdListPayloadEvent ev(264, messageIds);
	PostUrgentMessage(ev);
	return 0;
}

/* 0x81251F44 */
int TelSmsLogicMediator::DeleteAllSms()
{
	TelSmsMessageId emptyId;
	TelSmsMessageIdEvent ev(263, emptyId);
	PostUrgentMessage(ev);
	return 0;
}

/* 0x813E61DE */
static __attribute__((noinline)) void telCheckSmsBodyEncoding()
{
	paf::string empty("");
	paf::string copy(empty);
	(void)copy;
}

/* 0x81251FCA */
int TelSmsLogicMediator::IsValidMessageBody(const paf::wstring &body)
{
	(void)body;
	telCheckSmsBodyEncoding();
	return 0;
}

/* 0x81251FDC */
void TelSmsLogicMediator::DispatchToListeners(const TelEventInfo &event)
{
	m_callbackMutex.Lock();

	TelSmsLegacyEventRecord record;
	record.category = event.GetCategory();
	record.eventId = event.GetEventId();
	record.eventArg = event.GetEventArg();
	record.eventResult = event.GetEventResult();
	record.messageId = 0;

	if (record.category == 2) {
		const TelSmsMessageIdEvent &idEv = static_cast<const TelSmsMessageIdEvent &>(event);
		TelSmsMessageId id;
		idEv.GetEventData(&id);
		record.messageId = id.GetValue();
	}

	if (m_eventCallback != NULL)
		m_eventCallback(event, m_callbackUserData);
	if (m_legacyCallback != NULL)
		m_legacyCallback(&record, m_callbackUserData);

	NotifyObservers(event);
	m_callbackMutex.Unlock();
}

/* 0x81252084 */
void TelSmsLogicMediator::HandleDbStatusUpdated(const TelEventInfo &event)
{
	TelSmsMessageId messageId;
	static_cast<const TelSmsMessageIdEvent &>(event).GetEventData(&messageId);

	TelSmsMessageIdEvent statusEv(1281, messageId);
	DispatchToListeners(statusEv);

	TelSmsMessage message;
	TelephonyResult res = m_dbManager->GetMessageById(messageId, &message);
	if (res.GetCode() == 0) {
		if (message.GetFirstPeer().GetStatus() == 7) {
			TelSmsMessageHelper helper;
			bool isActivation = false;
			(void)helper.FormatCarrierMessage(message.GetBody(), &isActivation);
			if (isActivation) {
				TelSmsMessageIdEvent unreadEv(1291, messageId);
				DispatchToListeners(unreadEv);
			}
		}
	}
}

/* 0x81252204 */
void TelSmsLogicMediator::OnNotify(const TelEventInfo &event)
{
	int eventId = event.GetEventId();
	if (eventId <= 1285) {
		if (eventId > 264) {
			if (eventId > 517) {
				if (eventId > 1284)
					PostNormalEvent(event);
			} else if (eventId > 516) {
				PostNormalEvent(event);
			}
		} else if (eventId > 256) {
			switch (eventId) {
			case 257:
			case 258:
			case 259:
			case 260:
			case 262:
			case 263:
			case 264:
				PostNormalEvent(event);
				break;
			case 261:
				if (m_pendingReceiveCount < 2u) {
					m_receiveCountMutex.Lock();
					++m_pendingReceiveCount;
					PostNormalEvent(event);
					m_receiveCountMutex.Unlock();
				}
				break;
			default:
				break;
			}
		}
		return;
	}

	if (eventId <= 1288) {
		PostNormalEvent(event);
		return;
	}

	if (eventId <= 1537 || eventId > 1542)
		return;

	switch (eventId) {
	case 1538:
		HandleDbStatusUpdated(event);
		break;
	case 1539: {
		TelSmsMessageId messageId;
		static_cast<const TelSmsMessageIdEvent &>(event).GetEventData(&messageId);
		TelSmsMessageIdEvent delEv(1289, messageId);
		DispatchToListeners(delEv);
		break;
	}
	case 1540: {
		TelSmsMessageId emptyId;
		TelSmsMessageIdEvent delAllEv(1283, emptyId);
		DispatchToListeners(delAllEv);
		break;
	}
	case 1542:
		DispatchToListeners(event);
		break;
	default:
		break;
	}
}

/* 0x81252584 */
void TelSmsLogicMediator::HandleDeleteAll()
{
	if (m_dbManager != NULL) {
		TelephonyResult res = m_dbManager->DeleteAllMessages();
		if (res.GetCode() != 0) {
			TelEventInfo ev(1284, res.GetCode(), -1);
			DispatchToListeners(ev);
		}
	} else {
		TelEventInfo ev(1284, -2146424827, -1); /* 0x80102805 */
		DispatchToListeners(ev);
	}
}

/* 0x81252628 */
void TelSmsLogicMediator::HandleDeleteList(const TelEventInfo &event)
{
	paf::vector<TelSmsMessageId> ids;
	static_cast<const TelSmsMessageIdListPayloadEvent &>(event).GetEventData(&ids);

	if (m_dbManager != NULL) {
		TelephonyResult res = m_dbManager->DeleteMessages(ids);
		if (res.GetCode() != 0) {
			TelEventInfo ev(1290, res.GetCode(), -1);
			DispatchToListeners(ev);
		}
	} else {
		TelEventInfo ev(1290, -2146424827, -1); /* 0x80102805 */
		DispatchToListeners(ev);
	}
}

/* 0x8125272E */
__attribute__((noinline)) void TelSmsLogicMediator::HandleResendResult(const TelEventInfo &event)
{
	TelSmsMessageId emptyId;
	if (event.GetEventArg() != 0)
		m_stateMachine->ResendSmsFailed(emptyId);
	else
		m_stateMachine->ResendSmsSucceeded(emptyId);
}

/* 0x812527A4 */
void TelSmsLogicMediator::HandleUpdateStatus(const TelEventInfo &event)
{
	TelSmsMessageId messageId;
	static_cast<const TelSmsMessageIdEvent &>(event).GetEventData(&messageId);

	if (m_dbManager != NULL) {
		int status = event.GetEventArg();
		TelephonyResult res = m_dbManager->UpdateMessageStatus(messageId, &status);
		if (res.GetCode() != 0) {
			TelEventInfo ev(1282, res.GetCode(), -1);
			DispatchToListeners(ev);
		}
	} else {
		TelEventInfo ev(1282, -2146424827, -1); /* 0x80102805 */
		DispatchToListeners(ev);
	}
}

/* 0x81252874 */
__attribute__((noinline)) void TelSmsLogicMediator::HandleSendResult(const TelEventInfo &event)
{
	TelSmsMessageId emptyId;
	if (event.GetEventArg() != 0)
		m_stateMachine->SendSmsFailed(emptyId);
	else
		m_stateMachine->SendSmsSucceeded(emptyId);
}

/* 0x812528EA */
void TelSmsLogicMediator::OnHandleEvent(const TelEventInfo &event)
{
	int eventId = event.GetEventId();
	if (eventId > 1284) {
		if (eventId > 1286) {
			if (eventId <= 1287) {
				if (event.GetEventArg() != 0)
					m_stateMachine->ReceiveSmsFailed();
				else
					m_stateMachine->ReceiveSmsSucceeded();
			} else if (eventId <= 1288) {
				DispatchToListeners(event);
			}
		} else if (eventId <= 1285) {
			HandleSendResult(event);
		} else {
			HandleResendResult(event);
		}
		return;
	}

	if (eventId > 264) {
		if (eventId == 517) {
			TelSmsMessageId emptyId;
			TelSmsMessageIdEvent ev(261, emptyId);
			PostNormalEvent(ev);
		}
		return;
	}

	if (eventId <= 256)
		return;

	switch (eventId) {
	case 257:
		m_stateMachine->InitializeFinished();
		break;
	case 258:
		break;
	case 259: {
		TelSmsMessageId messageId;
		static_cast<const TelSmsMessageIdEvent &>(event).GetEventData(&messageId);
		m_stateMachine->SendSmsRequest(messageId);
		break;
	}
	case 260: {
		TelSmsMessageId messageId;
		static_cast<const TelSmsMessageIdEvent &>(event).GetEventData(&messageId);
		m_stateMachine->ResendSmsRequest(messageId);
		break;
	}
	case 261:
		m_receiveCountMutex.Lock();
		if (m_pendingReceiveCount != 0)
			--m_pendingReceiveCount;
		m_receiveCountMutex.Unlock();
		m_stateMachine->ReceiveSmsRequest();
		break;
	case 262:
		HandleUpdateStatus(event);
		break;
	case 263:
		HandleDeleteAll();
		break;
	case 264:
		HandleDeleteList(event);
		break;
	default:
		break;
	}
}

} /* namespace telephony */
