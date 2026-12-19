#pragma once

#include "RequestMessageReceiveBase.h"
#include "../Protocol/Socket.h"

class EmailFolder;
class EmailMessage;
class EmailMessageStatus;
class SqliteDatabase;
class WorkerThread;

class RequestMoreMessageList : public RequestMessageReceiveBase, public SocketEventListener {
public:
	explicit RequestMoreMessageList(int sequenceId);
	virtual ~RequestMoreMessageList();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();
	virtual void OnSocketEvent(int event);

	int m_accountId;
	int m_folderId;
	EventListener *m_listener;
	WorkerThread *m_worker;

private:
	int GetMessageByUid(SqliteDatabase *db, int sortType, const char *uid,
			    EmailMessageStatus *status, EmailMessage *message);
	int ReceiveImapMore(SqliteDatabase *db, EmailFolder *folder);
	int LoadLocalMore(SqliteDatabase *db, bool connectFailed);
	int NotifyUnreadCount(SqliteDatabase *db);
	int GetPop3CountAndCleanup(SqliteDatabase *db, int *outCount);
	int ReceivePop3More(SqliteDatabase *db);
};
