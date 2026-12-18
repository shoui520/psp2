#pragma once

#include "EventRequest.h"
#include "../Utility/Hashtable.h"

class EmailAccount;
class SqliteDatabase;

class RequestAccountList : public EventRequest {
public:
	explicit RequestAccountList(int sequenceId);
	virtual ~RequestAccountList();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_enabledOnly;

private:
	int GetAccountList(SqliteDatabase *db, IbisPointerVector<EmailAccount> *accounts);
};
