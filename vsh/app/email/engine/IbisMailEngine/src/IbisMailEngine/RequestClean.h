#pragma once

#include "EventRequest.h"

class SqliteDatabase;

class RequestClean : public EventRequest {
public:
	explicit RequestClean(int sequenceId);
	virtual ~RequestClean();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

private:
	int DeleteAccountRecord(SqliteDatabase *db, int accountId);
	int DeleteAccountFolders(SqliteDatabase *db, int accountId);
	int CleanAccountMessages(EventListener *listener, SqliteDatabase *db, int accountId, int *progress,
				 bool deletedOnly);
	int DeleteAccountTasks(SqliteDatabase *db, int accountId);
	int UpdateDefaultAccount(SqliteDatabase *db, int accountId);
	int CleanAccounts(EventListener *listener, SqliteDatabase *db);
};
