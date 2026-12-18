#pragma once

#include "EventRequest.h"

class EmailAccount;
class SqliteDatabase;

class RequestAccountInfo : public EventRequest {
public:
	explicit RequestAccountInfo(int sequenceId);
	virtual ~RequestAccountInfo();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;

private:
	int GetAccountInfo(SqliteDatabase *db, EmailAccount *account);
};
