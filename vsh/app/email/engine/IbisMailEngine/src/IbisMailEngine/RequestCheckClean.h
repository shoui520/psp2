#pragma once

#include "EventRequest.h"

class SqliteDatabase;

class RequestCheckClean : public EventRequest {
public:
	explicit RequestCheckClean(int sequenceId);
	virtual ~RequestCheckClean();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}

private:
	int DeleteTemporaryAppendMessageFile();
	int CleanAccountMessages(SqliteDatabase *db, int accountId, bool *outFound);
	int CleanAllAccounts(SqliteDatabase *db, bool *outFound);
};
