#include "RequestSmtpInfo.h"
#include "../Data/SmtpInfo.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestSmtpInfo.cpp")

RequestSmtpInfo::RequestSmtpInfo(int sequenceId)
	: EventRequest(sequenceId, 240, 240)
{
}

void RequestSmtpInfo::ClearParameter()
{
}

RequestSmtpInfo::~RequestSmtpInfo()
{
}

int RequestSmtpInfo::GetSmtpInfo(SqliteDatabase *db, EmailSmtpInfo *smtpInfo)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectSmtpDetail());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":SmtpID", m_smtpId);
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
		IbisAutoPtr<IbisInteger> smtpId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> hostName(rs->GetString(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> port(rs->GetInt(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> userId(rs->GetString(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> password(rs->GetString(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> useSSL(rs->GetInt(5, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> authType(rs->GetInt(6, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		smtpInfo->smtpId = smtpId->value;
		smtpInfo->SetHostName(hostName->GetString());
		smtpInfo->port = port->value;
		smtpInfo->SetUserId(userId->GetString());
		smtpInfo->SetPassword(password->GetString());
		switch (useSSL->value) {
		case 0:
		case 1:
		case 2:
			smtpInfo->useSSL = useSSL->value;
			break;
		default:
			smtpInfo->useSSL = -1;
			break;
		}
		switch (authType->value) {
		case 0:
		case 1:
		case 2:
		case 3:
		case 5:
			smtpInfo->authType = authType->value;
			break;
		default:
			smtpInfo->authType = -1;
			break;
		}
	} else {
		ret = 0x80106AB5;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestSmtpInfo::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 61);
		return false;
	}
	EmailSmtpInfo *smtpInfo = new EmailSmtpInfo();
	int ret = GetSmtpInfo(db.operator->(), smtpInfo);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 71);
		delete smtpInfo;
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), smtpInfo);
	else
		delete smtpInfo;
	return true;
}

bool RequestSmtpInfo::CheckParameter(EventListener *listener)
{
	return false;
}
