#include "RequestMoreMessageListSearch2.h"
#include "WorkerThread.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/SqliteDatabase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMoreMessageListSearch2.cpp")

#define SEARCH_FLAG_BODY 0x20
#define SEARCH_FLAG_HEADERS 0x1F

RequestMoreMessageListSearch2::RequestMoreMessageListSearch2(int sequenceId)
	: RequestMessageListSearch2(sequenceId, 1670, 1672)
{
	Init();
	m_maxCount = g_env.m_moreMessageCount;
	m_progressEventId = 1671;
}

RequestMoreMessageListSearch2::~RequestMoreMessageListSearch2()
{
	ClearParameter();
}

bool RequestMoreMessageListSearch2::Execute(EventListener *listener)
{
	m_listener = listener;
	if (listener)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	if (IsCanceled(false)) {
		NotifyCancel();
		return false;
	}
	if (CheckParameter(listener)) {
		NotifyError(0x80106A03);
		return false;
	}
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 62);
		return false;
	}
	m_db = db.operator->();
	if (m_searchFlags & SEARCH_FLAG_HEADERS) {
		int ret = SearchHeaders();
		if (ret != 0) {
			NotifyError(ret);
			return false;
		}
		ret = ProcessMatched();
		if (ret != 0) {
			if (ret == 0x80106A02)
				NotifyCancel();
			else
				NotifyError(ret);
			return false;
		}
	}
	if (m_complete != 1 && (m_searchFlags & SEARCH_FLAG_BODY)) {
		int ret = LoadBodyParts();
		if (ret != 0) {
			NotifyError(ret);
			return false;
		}
		ret = SearchBodies();
		if (ret != 0) {
			if (ret == 0x80106A02)
				NotifyCancel();
			else
				NotifyError(ret);
			return false;
		}
	}
	int hasMore = 1;
	if (m_complete == 0) {
		m_worker->ClearSearchConditions();
		hasMore = 0;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(),
				     new IbisInteger(hasMore));
	return true;
}
