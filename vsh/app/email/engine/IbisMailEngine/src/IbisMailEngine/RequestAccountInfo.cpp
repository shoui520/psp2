#include "RequestAccountInfo.h"
#include "../Data/Account.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestAccountInfo.cpp")

RequestAccountInfo::RequestAccountInfo(int sequenceId)
	: EventRequest(sequenceId, 210, 210)
{
	m_accountId = 0;
}

void RequestAccountInfo::ClearParameter()
{
}

RequestAccountInfo::~RequestAccountInfo()
{
}

int RequestAccountInfo::GetAccountInfo(SqliteDatabase *db, EmailAccount *account)
{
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
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> enable(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> type(rs->GetInt(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> accountName(rs->GetString(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> name(rs->GetString(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> address(rs->GetString(5, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> hostName(rs->GetString(6, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> port(rs->GetInt(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> userId(rs->GetString(8, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> password(rs->GetString(9, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> useSSL(rs->GetInt(10, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> authType(rs->GetInt(11, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> viewOrder(rs->GetInt(12, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(13, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> primarySmtpId(rs->GetInt(14, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> leaveMessageFlag(rs->GetInt(15, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> imapPathPrefix(rs->GetString(16, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		account->accountId = id->value;
		switch (enable->value) {
		case 0:
			account->enable = 0;
			break;
		case -1:
			account->enable = -1;
			break;
		default:
			account->enable = 1;
			break;
		}
		switch (type->value) {
		case 0:
		case 1:
			account->type = type->value;
			break;
		default:
			account->type = -1;
			break;
		}
		account->SetAccountName(accountName->GetString());
		account->SetName(name->GetString());
		account->SetAddress(address->GetString());
		account->SetHostName(hostName->GetString());
		account->port = port->value;
		account->SetUserId(userId->GetString());
		account->SetPassword(password->GetString());
		switch (useSSL->value) {
		case 0:
		case 1:
		case 2:
			account->useSSL = useSSL->value;
			break;
		default:
			account->useSSL = -1;
			break;
		}
		switch (authType->value) {
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
			account->authType = authType->value;
			break;
		default:
			account->authType = -1;
			break;
		}
		account->viewOrder = viewOrder->value;
		account->unreadCount = unreadCount->value;
		account->primarySmtpId = primarySmtpId->value;
		account->leaveMessageFlag = leaveMessageFlag->value;
		account->SetImapPathPrefix(imapPathPrefix->GetString());
	} else {
		ret = 0x80106A91;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestAccountInfo::Execute(EventListener *listener)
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
	EmailAccount *account = new EmailAccount();
	int ret = GetAccountInfo(db.operator->(), account);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 71);
		delete account;
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), account);
	else
		delete account;
	return true;
}

bool RequestAccountInfo::CheckParameter(EventListener *listener)
{
	return false;
}
