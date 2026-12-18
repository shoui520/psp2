#include "RequestSettingInit.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestSettingInit.cpp")

RequestSettingInit::RequestSettingInit(int sequenceId, int initMode)
	: EventRequest(sequenceId, 1000, 1000)
	, m_initMode(initMode)
{
}

void RequestSettingInit::ClearParameter()
{
}

RequestSettingInit::~RequestSettingInit()
{
}

int RequestSettingInit::InitSetting(SqliteDatabase *db, int initMode)
{
	if (initMode == 0) {
		db->Lock();
		IbisAutoPtr<SqlitePreparedStatement> stmt;
		int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectSettingId());
		if (ret < 0) {
			db->Unlock();
			return ret;
		}
		stmt->BindInt(":SettingID", 1);
		ret = 0;
		IbisAutoPtr<SqliteResultSet> rs;
		ret = stmt->ExecuteQuery(rs.GetAddress());
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		if (rs.Get() == NULL) {
			stmt->Close();
			db->Unlock();
			return 0x80106A04;
		}
		if (rs->Next(&ret)) {
			if (ret < 0) {
				stmt->Close();
				db->Unlock();
				return ret;
			}
			stmt->Close();
			db->Unlock();
			return 0;
		}
		stmt->Close();
		db->Unlock();
	}

	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteSetting());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":SettingID", 1);
	ret = stmt->ExecuteUpdate();
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	stmt->Close();
	stmt.Reset(NULL);
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertSetting());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":SettingID", 1);
	stmt->BindInt(":AutoFetch", m_autoFetch);
	stmt->BindText(":Signature", "");
	stmt->BindInt(":BccMe", 0);
	stmt->BindInt(":DefaultAccountID", -1);
	stmt->BindText(":NewMessageTemplate", "\n\n\n%S");
	stmt->BindText(":ReplyMessageTemplate", "\n\n\n%M\n%S");
	stmt->BindText(":ForwardMessageTemplate",
		       "\n\n\n-------- Original Message --------\nSubject: %s\nDate: %d\nFrom: %a\nTo: %t\nCc: %c\n%m\n%S");
	ret = stmt->ExecuteUpdate();
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

bool RequestSettingInit::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 63);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 69);
		return false;
	}
	int ret = InitSetting(db.operator->(), m_initMode);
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
					  ret, 0, NULL, REQUEST_SOURCE, 83);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestSettingInit::CheckParameter(EventListener *listener)
{
	int invalid = 0;
	if (m_initMode != 0 && m_initMode != 1)
		invalid = 1;
	if (m_autoFetch < 0 && m_autoFetch > 3)
		invalid |= 1;
	if (invalid == 0)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, invalid, NULL, REQUEST_SOURCE, 115);
	return true;
}
