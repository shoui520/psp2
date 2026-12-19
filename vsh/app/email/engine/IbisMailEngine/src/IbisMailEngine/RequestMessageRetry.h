#pragma once

#include "RequestMessageReceiveBase.h"
#include "../Protocol/Socket.h"

class EmailFolder;
class SqliteDatabase;
class StringBase;
class WorkerThread;
struct Pop3UidlEntry;
template <typename T> class IbisPointerVector;

class RequestMessageRetry : public RequestMessageReceiveBase, public SocketEventListener {
public:
	explicit RequestMessageRetry(int sequenceId);
	virtual ~RequestMessageRetry();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();
	virtual void OnSocketEvent(int event);

	int m_accountId;
	int m_folderId;
	int m_messageId;
	EventListener *m_listener;
	WorkerThread *m_worker;

private:
	int ReceivePop3Message(SqliteDatabase *db, IbisPointerVector<Pop3UidlEntry> *uidlList,
			       StringBase *uid);
	int GetMessageUid(SqliteDatabase *db, StringBase *outUid);
	int RetryPop3(EventListener *listener, SqliteDatabase *db);
	int GetFolderInfo(SqliteDatabase *db, EmailFolder *folder);
};
