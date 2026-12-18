#pragma once

#include "EventRequest.h"

class SqliteDatabase;
class WorkerThread;

class RequestAccountDelete : public EventRequest {
public:
	explicit RequestAccountDelete(int sequenceId);
	virtual ~RequestAccountDelete();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	WorkerThread *m_worker;

private:
	int DeleteAccountRecord(SqliteDatabase *db, int accountId);
	int DeleteAccountFolders(SqliteDatabase *db, int accountId);
	int DeleteAccountMessages(EventListener *listener, SqliteDatabase *db, int accountId);
	int ResetUndownloadedMessages(SqliteDatabase *db, int accountId);
	int DeleteAccountTasks(SqliteDatabase *db, int accountId);
	int UpdateDefaultAccount(SqliteDatabase *db, int accountId);
	int DisableAccount(SqliteDatabase *db, int accountId);
};
