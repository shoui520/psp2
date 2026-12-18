#include "RequestSignatureUpdate.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestSignatureUpdate.cpp")

RequestSignatureUpdate::RequestSignatureUpdate(int sequenceId)
	: EventRequest(sequenceId, 1005, 1005)
{
	m_signature = NULL;
}

void RequestSignatureUpdate::ClearParameter()
{
	if (m_signature) {
		delete m_signature;
		m_signature = NULL;
	}
}

RequestSignatureUpdate::~RequestSignatureUpdate()
{
	ClearParameter();
}

int RequestSignatureUpdate::UpdateSignature(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateSignature());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":Signature", m_signature->GetString());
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

bool RequestSignatureUpdate::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 62);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 68);
		return false;
	}
	int ret = UpdateSignature(db.operator->());
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 76);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 84);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestSignatureUpdate::CheckParameter(EventListener *listener)
{
	return false;
}
