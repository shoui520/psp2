#include "RequestAccountList.h"
#include "../Data/Account.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestAccountList.cpp")

RequestAccountList::RequestAccountList(int sequenceId)
	: EventRequest(sequenceId, 310, 310)
{
	m_enabledOnly = 0;
}

void RequestAccountList::ClearParameter()
{
}

RequestAccountList::~RequestAccountList()
{
}

int RequestAccountList::GetAccountList(SqliteDatabase *db, IbisPointerVector<EmailAccount> *accounts)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountList(m_enabledOnly));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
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
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> enable(rs->GetInt(1, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> type(rs->GetInt(2, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> accountName(rs->GetString(3, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> viewOrder(rs->GetInt(4, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
		if (ret != 0)
			break;
		EmailAccount *account = new EmailAccount();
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
		account->viewOrder = viewOrder->value;
		account->unreadCount = unreadCount->value;
		accounts->Add(account);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestAccountList::Execute(EventListener *listener)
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
	IbisAutoPtr<IbisPointerVector<EmailAccount> > accounts(new IbisPointerVector<EmailAccount>(false, true));
	int ret = GetAccountList(db.operator->(), accounts.Get());
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 74);
		return false;
	}
	if (accounts->GetCount() == 0) {
		if (listener)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	} else {
		if (listener)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), new IbisList(reinterpret_cast<IbisVector *>(accounts.Release())));
	}
	return true;
}

bool RequestAccountList::CheckParameter(EventListener *listener)
{
	return false;
}
