#include "RequestAccountUpdate.h"
#include "TaskThread.h"
#include "WorkerThread.h"
#include "../Protocol/MailReceiveManager.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestAccountUpdate.cpp")

RequestAccountUpdate::RequestAccountUpdate(int sequenceId)
	: EventRequest(sequenceId, 220, 220)
{
	m_type = 0;
	m_accountName = NULL;
	m_name = NULL;
	m_address = NULL;
	m_hostName = NULL;
	m_port = 0;
	m_userId = NULL;
	m_password = NULL;
	m_accountId = 0;
	m_enable = 0;
	m_useSSL = 0;
	m_authType = 0;
}

void RequestAccountUpdate::ClearParameter()
{
	if (m_accountName) {
		delete m_accountName;
		m_accountName = NULL;
	}
	if (m_name) {
		delete m_name;
		m_name = NULL;
	}
	if (m_address) {
		delete m_address;
		m_address = NULL;
	}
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

RequestAccountUpdate::~RequestAccountUpdate()
{
	ClearParameter();
}

int RequestAccountUpdate::UpdateAccount(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateAccount());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	switch (m_enable) {
	case 1:
		stmt->BindInt(":Enable", 1);
		break;
	case -1:
		stmt->BindInt(":Enable", -1);
		break;
	default:
		stmt->BindInt(":Enable", 0);
		break;
	}
	switch (m_type) {
	case 0:
		stmt->BindInt(":Type", 0);
		break;
	case 1:
		stmt->BindInt(":Type", 1);
		break;
	}
	stmt->BindText(":AccountName", m_accountName->GetString());
	stmt->BindText(":Name", m_name->GetString());
	stmt->BindText(":Address", m_address->GetString());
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
	case 1:
		stmt->BindInt(":AuthType", 1);
		break;
	case 2:
		stmt->BindInt(":AuthType", 2);
		break;
	case 3:
		stmt->BindInt(":AuthType", 3);
		break;
	case 4:
		stmt->BindInt(":AuthType", 4);
		break;
	case 5:
		stmt->BindInt(":AuthType", 5);
		break;
	case 6:
		stmt->BindInt(":AuthType", 6);
		break;
	}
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

bool RequestAccountUpdate::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 83);
		return false;
	}
	int ret;
	bool active = IsActiveAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 91);
		return false;
	}
	if (!active) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, REQUEST_SOURCE, 96);
		return false;
	}
	g_env.m_worker->AbortAll(GetSequenceId());
	g_env.m_worker->GetTaskThread()->Stop();
	g_env.m_worker->GetTaskThread()->Join();
	if (g_env.m_receiveManager && g_env.m_receiveManager->GetAccountId() == m_accountId)
		g_env.m_receiveManager->Disconnect();
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 113);
		return false;
	}
	ret = UpdateAccount(db.operator->());
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 121);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 129);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestAccountUpdate::CheckParameter(EventListener *listener)
{
	int invalid = 0;
	if (m_enable != 0 && m_enable != 1)
		invalid |= 1;
	if (m_type < 0 || m_type > 1)
		invalid |= 2;
	if (m_accountName == NULL)
		invalid |= 4;
	else if (m_accountName->GetLength() <= 0)
		invalid |= 4;
	else if (!IsValidUtf8String(m_accountName))
		invalid |= 4;
	if (m_name != NULL && !IsValidUtf8String(m_name))
		invalid |= 8;
	if (m_address == NULL)
		invalid |= 0x10;
	else if (m_address->IndexOf("@", 0) <= 0 || m_address->GetLength() < 3)
		invalid |= 0x10;
	else if (!IsPrintableAsciiString(m_address))
		invalid |= 0x10;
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
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
		break;
	default:
		invalid |= 0x400;
		break;
	}
	if (m_type == 0 && m_authType == 4) {
		invalid |= 2;
		invalid |= 0x400;
	}
	if (m_type == 1 && m_authType == 1) {
		invalid |= 2;
		invalid |= 0x400;
	}
	if (invalid == 0)
		return false;
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, invalid, NULL, REQUEST_SOURCE, 251);
	return true;
}
