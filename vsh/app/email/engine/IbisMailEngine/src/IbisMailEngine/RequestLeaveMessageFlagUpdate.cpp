#include "RequestLeaveMessageFlagUpdate.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestLeaveMessageFlagUpdate.cpp")

RequestLeaveMessageFlagUpdate::RequestLeaveMessageFlagUpdate(int sequenceId)
	: EventRequest(sequenceId, 430, 430)
{
	m_accountId = 0;
	m_leaveMessageFlag = 0;
}

void RequestLeaveMessageFlagUpdate::ClearParameter()
{
}

RequestLeaveMessageFlagUpdate::~RequestLeaveMessageFlagUpdate()
{
}

int RequestLeaveMessageFlagUpdate::UpdateLeaveMessageFlag(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateLeaveMessageFlag());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":LeaveMessageFlag", m_leaveMessageFlag);
	stmt->BindInt(":AccountID", m_accountId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count == 0)
		return 0x80106A91;
	if (count < 0)
		return count;
	return 0;
}

bool RequestLeaveMessageFlagUpdate::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 65);
		return false;
	}
	int ret;
	bool active = IsActiveAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 73);
		return false;
	}
	if (!active) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, REQUEST_SOURCE, 78);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 84);
		return false;
	}
	ret = UpdateLeaveMessageFlag(db.operator->());
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 92);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 100);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestLeaveMessageFlagUpdate::CheckParameter(EventListener *listener)
{
	if (m_leaveMessageFlag >= 0 && m_leaveMessageFlag <= 1)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, 1, NULL, REQUEST_SOURCE, 162);
	return true;
}
