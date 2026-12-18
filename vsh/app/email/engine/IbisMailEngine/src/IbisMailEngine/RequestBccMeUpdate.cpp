#include "RequestBccMeUpdate.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestBccMeUpdate.cpp")

RequestBccMeUpdate::RequestBccMeUpdate(int sequenceId)
	: EventRequest(sequenceId, 1006, 1006)
{
	m_bccMe = 0;
}

void RequestBccMeUpdate::ClearParameter()
{
}

RequestBccMeUpdate::~RequestBccMeUpdate()
{
}

int RequestBccMeUpdate::UpdateBccMe(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateBccMe());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":BccMe", m_bccMe);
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

bool RequestBccMeUpdate::Execute(EventListener *listener)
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 65);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 71);
		return false;
	}
	int ret = UpdateBccMe(db.operator->());
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 79);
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
					  REQUEST_SOURCE, 93);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestBccMeUpdate::CheckParameter(EventListener *listener)
{
	if (m_bccMe >= 0 && m_bccMe <= 1)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A03, 1, NULL,
				  REQUEST_SOURCE, 156);
	return true;
}
