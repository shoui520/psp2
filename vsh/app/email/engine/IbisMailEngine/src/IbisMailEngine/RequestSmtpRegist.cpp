#include "RequestSmtpRegist.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestSmtpRegist.cpp")

RequestSmtpRegist::RequestSmtpRegist(int sequenceId)
	: EventRequest(sequenceId, 230, 230)
{
	m_hostName = NULL;
	m_port = 0;
	m_userId = NULL;
	m_password = NULL;
	m_useSSL = -1;
	m_authType = -1;
}

void RequestSmtpRegist::ClearParameter()
{
	if (m_hostName) {
		delete m_hostName;
		m_hostName = NULL;
	}
	if (m_userId) {
		delete m_userId;
		m_userId = NULL;
	}
	if (m_password) {
		delete m_password;
		m_password = NULL;
	}
}

RequestSmtpRegist::~RequestSmtpRegist()
{
	ClearParameter();
}

int RequestSmtpRegist::UpdatePrimarySmtp(SqliteDatabase *db, int smtpId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateAccountPrimarySmtp());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":PrimarySmtpID", smtpId);
	stmt->BindInt(":AccountID", m_accountId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count == 1)
		return 0;
	return count;
}

int RequestSmtpRegist::InsertSmtp(SqliteDatabase *db, int *outSmtpId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertSmtp());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":HostName", m_hostName->GetString());
	stmt->BindInt(":Port", m_port);
	stmt->BindText(":UserID", m_userId->GetString());
	stmt->BindText(":Password", m_password->GetString());
	switch (m_useSSL) {
	case 0:
		stmt->BindInt(":UseSSL", 0);
		break;
	case 1:
		stmt->BindInt(":UseSSL", 1);
		break;
	case 2:
		stmt->BindInt(":UseSSL", 2);
		break;
	}
	switch (m_authType) {
	case 0:
		stmt->BindInt(":AuthType", 0);
		break;
	case 1:
		stmt->BindInt(":AuthType", 1);
		break;
	case 2:
		stmt->BindInt(":AuthType", 2);
		break;
	case 3:
		stmt->BindInt(":AuthType", 3);
		break;
	case 5:
		stmt->BindInt(":AuthType", 5);
		break;
	}
	int count = stmt->ExecuteUpdate();
	*outSmtpId = stmt->GetLastInsertRowId();
	stmt->Close();
	db->Unlock();
	if (count == 1)
		return 0;
	return count;
}

bool RequestSmtpRegist::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 72);
		return false;
	}
	int ret;
	bool active = IsActiveAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 80);
		return false;
	}
	if (!active) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, REQUEST_SOURCE, 84);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 90);
		return false;
	}
	int smtpId;
	ret = InsertSmtp(db.operator->(), &smtpId);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 99);
		return false;
	}
	ret = UpdatePrimarySmtp(db.operator->(), smtpId);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 107);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 115);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), new IbisInteger(smtpId));
	return true;
}

bool RequestSmtpRegist::CheckParameter(EventListener *listener)
{
	int invalid = 0;
	if (m_hostName == NULL)
		invalid |= 2;
	else if (m_hostName->GetLength() == 0)
		invalid |= 2;
	else if (!IsPrintableAsciiString(m_hostName))
		invalid |= 2;
	if (m_port < 0 || m_port > 0xFFFF)
		invalid |= 4;
	if (m_userId == NULL) {
		invalid |= 8;
	} else if (m_userId->GetLength() == 0) {
		if (m_authType != 0)
			invalid |= 8;
	} else if (!IsPrintableAsciiString(m_userId)) {
		invalid |= 8;
	}
	if (m_password == NULL) {
		invalid |= 0x10;
	} else if (m_password->GetLength() == 0) {
		if (m_authType != 0)
			invalid |= 0x10;
	} else if (!IsPrintableAsciiString(m_password)) {
		invalid |= 0x10;
	}
	switch (m_useSSL) {
	case 0:
	case 1:
	case 2:
		break;
	default:
		invalid |= 0x20;
		break;
	}
	switch (m_authType) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 5:
		break;
	default:
		invalid |= 0x40;
		break;
	}
	if (invalid == 0)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, invalid, NULL, REQUEST_SOURCE, 193);
	return true;
}
