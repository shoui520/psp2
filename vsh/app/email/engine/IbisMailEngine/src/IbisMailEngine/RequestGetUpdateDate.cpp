#include "RequestGetUpdateDate.h"
#include "EventResult.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <scetypes.h>
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestGetUpdateDate.cpp")

RequestGetUpdateDate::RequestGetUpdateDate(int sequenceId)
	: EventRequest(sequenceId, 1401, 1401)
{
	m_accountId = 0;
	m_folderId = -6;
}

void RequestGetUpdateDate::ClearParameter()
{
}

RequestGetUpdateDate::~RequestGetUpdateDate()
{
}

int RequestGetUpdateDate::GetSettingUpdateDate(SqliteDatabase *db, StringBase **outUpdateDate)
{
	if (outUpdateDate == NULL)
		return 0x80106A04;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectSettingUpdateDate());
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
	if (rs->Next(&ret))
		*outUpdateDate = rs->GetString(0, &ret);
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestGetUpdateDate::GetAccountUpdateDate(SqliteDatabase *db, StringBase **outUpdateDate)
{
	if (outUpdateDate == NULL)
		return 0x80106A04;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountDetail());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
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
	if (rs->Next(&ret))
		*outUpdateDate = rs->GetString(17, &ret);
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestGetUpdateDate::GetFolderUpdateDate(SqliteDatabase *db, StringBase **outUpdateDate)
{
	if (outUpdateDate == NULL)
		return 0x80106A04;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderUpdateDate());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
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
	if (rs->Next(&ret))
		*outUpdateDate = rs->GetString(0, &ret);
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestGetUpdateDate::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 64);
		return false;
	}
	int ret;
	if (m_accountId != 0) {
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
						  0x80106A91, 0, NULL, REQUEST_SOURCE, 77);
			return false;
		}
	}
	if (m_folderId != -6) {
		ret = CheckFolderExists(db.operator->(), m_accountId, m_folderId);
		if (ret != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 86);
			return false;
		}
	}
	ret = 0;
	IbisAutoPtr<StringBase> updateDate;
	if (m_folderId != -6)
		ret = GetFolderUpdateDate(db.operator->(), updateDate.GetAddress());
	else if (m_accountId != 0)
		ret = GetAccountUpdateDate(db.operator->(), updateDate.GetAddress());
	else
		ret = GetSettingUpdateDate(db.operator->(), updateDate.GetAddress());
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 106);
		return false;
	}
	if (updateDate.Get() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 110);
		return false;
	}
	if (updateDate->IsEmpty()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 114);
		return false;
	}
	IbisAutoPtr<IbisVector> dateTime(updateDate->Split(" "));
	IbisAutoPtr<IbisVector> date(static_cast<StringBase *>(dateTime->GetAt(0))->Split("-"));
	IbisAutoPtr<IbisVector> time(static_cast<StringBase *>(dateTime->GetAt(1))->Split(":"));
	if (date->GetCount() < 3) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106ABA, 0, NULL, REQUEST_SOURCE, 124);
		return false;
	}
	if (time->GetCount() < 4) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106ABA, 0, NULL, REQUEST_SOURCE, 128);
		return false;
	}
	SceDateTime *result = new SceDateTime();
	IbisAutoPtr<IbisInteger> year(new IbisInteger(0));
	result->year = year->ParseInt(static_cast<StringBase *>(date->GetAt(0))->GetString(), -1);
	IbisAutoPtr<IbisInteger> month(new IbisInteger(0));
	result->month = month->ParseInt(static_cast<StringBase *>(date->GetAt(1))->GetString(), -1);
	IbisAutoPtr<IbisInteger> day(new IbisInteger(0));
	result->day = day->ParseInt(static_cast<StringBase *>(date->GetAt(2))->GetString(), -1);
	IbisAutoPtr<IbisInteger> hour(new IbisInteger(0));
	result->hour = hour->ParseInt(static_cast<StringBase *>(time->GetAt(0))->GetString(), -1);
	IbisAutoPtr<IbisInteger> minute(new IbisInteger(0));
	result->minute = minute->ParseInt(static_cast<StringBase *>(time->GetAt(1))->GetString(), -1);
	IbisAutoPtr<IbisInteger> second(new IbisInteger(0));
	result->second = second->ParseInt(static_cast<StringBase *>(time->GetAt(2))->GetString(), -1);
	IbisAutoPtr<IbisInteger> microsecond(new IbisInteger(0));
	result->microsecond =
		microsecond->ParseInt(static_cast<StringBase *>(time->GetAt(3))->GetString(), -1);
	UpdateDateResult *updateDateResult = new UpdateDateResult(result);
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), updateDateResult);
	else
		delete updateDateResult;
	return true;
}

bool RequestGetUpdateDate::CheckParameter(EventListener *listener)
{
	return false;
}
