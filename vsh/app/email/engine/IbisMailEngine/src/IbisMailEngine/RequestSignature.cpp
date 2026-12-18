#include "RequestSignature.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestSignature.cpp")

RequestSignature::RequestSignature(int sequenceId)
	: EventRequest(sequenceId, 1002, 1002)
{
	m_signature = NULL;
}

void RequestSignature::ClearParameter()
{
	if (m_signature) {
		delete m_signature;
		m_signature = NULL;
	}
}

RequestSignature::~RequestSignature()
{
	ClearParameter();
}

int RequestSignature::GetSignature(SqliteDatabase *db, StringBase **outSignature)
{
	if (outSignature == NULL)
		return 0x80106A04;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectSignature());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":SettingID", 1);
	IbisAutoPtr<SqliteResultSet> rs;
	if (stmt->ExecuteQuery(rs.GetAddress()) != 0) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	ret = 0;
	if (rs->Next(&ret))
		*outSignature = rs->GetString(0, &ret);
	else
		ret = 0x80106A94;
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestSignature::Execute(EventListener *listener)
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
	IbisAutoPtr<StringBase> signature;
	int ret = GetSignature(db.operator->(), signature.GetAddress());
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 71);
		return false;
	}
	if (signature.Get() == NULL)
		signature.Reset(new StringBase());
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), signature.Release());
	return true;
}

bool RequestSignature::CheckParameter(EventListener *listener)
{
	return false;
}
