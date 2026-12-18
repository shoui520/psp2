#include "RequestAutoFetchUpdate.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestAutoFetchUpdate.cpp")

RequestAutoFetchUpdate::RequestAutoFetchUpdate(int sequenceId)
	: EventRequest(sequenceId, 1004, 1004)
{
	m_autoFetch = 0;
}

void RequestAutoFetchUpdate::ClearParameter()
{
}

RequestAutoFetchUpdate::~RequestAutoFetchUpdate()
{
}

int RequestAutoFetchUpdate::UpdateAutoFetch(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateAutoFetch());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AutoFetch", m_autoFetch);
	stmt->BindInt(":SettingID", 1);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count == 0)
		return 0x80106A94;
	if (count < 0)
		return count;
	return 0;
}

bool RequestAutoFetchUpdate::Execute(EventListener *listener)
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 64);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 70);
		return false;
	}
	int ret = UpdateAutoFetch(db.operator->());
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 78);
		return false;
	}
	if (IsCanceled(false)) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		int error = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), error, 0, NULL,
					  REQUEST_SOURCE, 92);
		return false;
	}
	SetConsoleAutoFetch(m_autoFetch);
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestAutoFetchUpdate::CheckParameter(EventListener *listener)
{
	if (m_autoFetch >= 0 && m_autoFetch <= 3)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A03, 1, NULL,
				  REQUEST_SOURCE, 157);
	return true;
}
