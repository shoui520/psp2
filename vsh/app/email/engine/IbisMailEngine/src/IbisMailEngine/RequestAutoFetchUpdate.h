#pragma once

#include "EventRequest.h"

class SqliteDatabase;

class RequestAutoFetchUpdate : public EventRequest {
public:
	explicit RequestAutoFetchUpdate(int sequenceId);
	virtual ~RequestAutoFetchUpdate();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_autoFetch;

private:
	int UpdateAutoFetch(SqliteDatabase *db);
};
