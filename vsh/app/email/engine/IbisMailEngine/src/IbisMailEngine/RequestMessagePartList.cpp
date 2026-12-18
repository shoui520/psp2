#include "RequestMessagePartList.h"
#include "../Data/MessagePart.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Hashtable.h"
#include "../Utility/List.h"
#include "../Utility/SqliteDatabase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessagePartList.cpp")

RequestMessagePartList::RequestMessagePartList(int sequenceId)
	: EventRequest(sequenceId, 1240, 1240)
{
	m_accountId = 0;
	m_folderId = -6;
	m_messageId = 0;
}

void RequestMessagePartList::ClearParameter()
{
}

RequestMessagePartList::~RequestMessagePartList()
{
}

bool RequestMessagePartList::Execute(EventListener *listener)
{
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 72);
		return false;
	}
	int ret;
	bool enabled = IsEnabledAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 81);
		return false;
	}
	if (!enabled) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, REQUEST_SOURCE, 85);
		return false;
	}
	if (m_folderId != -6) {
		ret = CheckFolderExists(db.operator->(), m_accountId, m_folderId);
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 93);
			return false;
		}
	}
	ret = CheckMessageExists(db.operator->(), m_accountId, m_folderId, m_messageId);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 101);
		return false;
	}
	IbisAutoPtr<IbisPointerVector<EmailMessagePart> > parts(new IbisPointerVector<EmailMessagePart>(false, true));
	ret = GetMessageParts(db.operator->(), m_accountId, m_folderId, m_messageId,
			      reinterpret_cast<IbisVector *>(parts.Get()));
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 109);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (parts->GetCount() == 0) {
		if (listener)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	} else {
		if (listener)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), new IbisList(reinterpret_cast<IbisVector *>(parts.Release())));
	}
	return true;
}

bool RequestMessagePartList::CheckParameter(EventListener *listener)
{
	return false;
}
