#include "RequestRecordUpdateDate.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestRecordUpdateDate.cpp")

RequestRecordUpdateDate::RequestRecordUpdateDate(int sequenceId)
	: EventRequest(sequenceId, 1402, 1402)
{
	m_updateDate = NULL;
	m_accountId = 0;
	m_folderId = -6;
}

void RequestRecordUpdateDate::ClearParameter()
{
	if (m_updateDate) {
		delete m_updateDate;
		m_updateDate = NULL;
	}
}

RequestRecordUpdateDate::~RequestRecordUpdateDate()
{
	ClearParameter();
}

int RequestRecordUpdateDate::UpdateSettingUpdateDate(SqliteDatabase *db, StringBase *updateDate)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateSettingUpdateDate());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":UpdateDate", updateDate->GetString());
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

int RequestRecordUpdateDate::UpdateAccountUpdateDate(SqliteDatabase *db, StringBase *updateDate)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateAccountUpdateDate());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":UpdateDate", updateDate->GetString());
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

int RequestRecordUpdateDate::UpdateFolderUpdateDate(SqliteDatabase *db, StringBase *updateDate)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateFolderUpdateDate());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":UpdateDate", updateDate->GetString());
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count == 0)
		return 0x80106A92;
	if (count < 0)
		return count;
	return 0;
}

bool RequestRecordUpdateDate::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 66);
		return false;
	}
	int ret;
	if (m_accountId != 0) {
		bool active = IsActiveAccount(db.operator->(), m_accountId, &ret);
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 75);
			return false;
		}
		if (!active) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106A91, 0, NULL, REQUEST_SOURCE, 79);
			return false;
		}
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 86);
		return false;
	}
	if (m_folderId != -6) {
		ret = CheckFolderExists(db.operator->(), m_accountId, m_folderId);
		if (ret != 0) {
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 95);
			return false;
		}
	}
	ret = 0;
	IbisAutoPtr<StringBase> updateDate(new StringBase());
	IbisAutoPtr<StringBase> year(StringBase::ValueOf(m_updateDate->year));
	updateDate->Append(year.Get());
	updateDate->Append("-", -1);
	IbisAutoPtr<StringBase> month(StringBase::ValueOf(m_updateDate->month));
	updateDate->Append(month.Get());
	updateDate->Append("-", -1);
	IbisAutoPtr<StringBase> day(StringBase::ValueOf(m_updateDate->day));
	updateDate->Append(day.Get());
	updateDate->Append(" ", -1);
	IbisAutoPtr<StringBase> hour(StringBase::ValueOf(m_updateDate->hour));
	updateDate->Append(hour.Get());
	updateDate->Append(":", -1);
	IbisAutoPtr<StringBase> minute(StringBase::ValueOf(m_updateDate->minute));
	updateDate->Append(minute.Get());
	updateDate->Append(":", -1);
	IbisAutoPtr<StringBase> second(StringBase::ValueOf(m_updateDate->second));
	updateDate->Append(second.Get());
	updateDate->Append(":", -1);
	IbisAutoPtr<StringBase> microsecond(StringBase::ValueOf(m_updateDate->microsecond));
	updateDate->Append(microsecond.Get());
	if (m_folderId != -6)
		ret = UpdateFolderUpdateDate(db.operator->(), updateDate.Get());
	else if (m_accountId != 0)
		ret = UpdateAccountUpdateDate(db.operator->(), updateDate.Get());
	else
		ret = UpdateSettingUpdateDate(db.operator->(), updateDate.Get());
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 149);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 157);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestRecordUpdateDate::CheckParameter(EventListener *listener)
{
	return false;
}
