#pragma once

#include "EventRequest.h"

class SqliteDatabase;

class RequestDefaultAccountUpdate : public EventRequest {
public:
	explicit RequestDefaultAccountUpdate(int sequenceId);
	virtual ~RequestDefaultAccountUpdate();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;

private:
	int UpdateDefaultAccount(SqliteDatabase *db);
};
