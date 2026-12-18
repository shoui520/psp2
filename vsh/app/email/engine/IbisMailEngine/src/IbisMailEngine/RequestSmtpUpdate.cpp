#include "RequestSmtpUpdate.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestSmtpUpdate.cpp")

RequestSmtpUpdate::RequestSmtpUpdate(int sequenceId)
	: EventRequest(sequenceId, 250, 250)
{
	m_hostName = NULL;
	m_port = 0;
	m_userId = NULL;
	m_password = NULL;
	m_useSSL = 0;
	m_authType = 0;
}

void RequestSmtpUpdate::ClearParameter()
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

RequestSmtpUpdate::~RequestSmtpUpdate()
{
	ClearParameter();
}

int RequestSmtpUpdate::UpdateSmtp(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateSmtp());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":HostName", m_hostName->GetString());
	stmt->BindText(":UserID", m_userId->GetString());
	stmt->BindText(":Password", m_password->GetString());
	stmt->BindInt(":Port", m_port);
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
	stmt->BindInt(":SmtpID", m_smtpId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count == 0)
		return 0x80106AB5;
	if (count < 0)
		return count;
	return 0;
}

bool RequestSmtpUpdate::Execute(EventListener *listener)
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
	bool exists = IsSmtpExists(db.operator->(), m_smtpId, &ret);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 80);
		return false;
	}
	if (!exists) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AB5, 0, NULL, REQUEST_SOURCE, 85);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 91);
		return false;
	}
	ret = UpdateSmtp(db.operator->());
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 99);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 107);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestSmtpUpdate::CheckParameter(EventListener *listener)
{
	int invalid = 0;
	if (m_hostName == NULL)
		invalid |= 0x20;
	else if (!IsPrintableAsciiString(m_hostName))
		invalid |= 0x20;
	if (m_port < 0 || m_port > 0xFFFF)
		invalid |= 0x40;
	if (m_userId == NULL)
		invalid |= 0x80;
	else if (!IsPrintableAsciiString(m_userId))
		invalid |= 0x80;
	if (m_password == NULL)
		invalid |= 0x100;
	else if (!IsPrintableAsciiString(m_password))
		invalid |= 0x100;
	switch (m_useSSL) {
	case 0:
	case 1:
	case 2:
		break;
	default:
		invalid |= 0x200;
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
		invalid |= 0x400;
		break;
	}
	if (invalid == 0)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, invalid, NULL, REQUEST_SOURCE, 178);
	return true;
}
