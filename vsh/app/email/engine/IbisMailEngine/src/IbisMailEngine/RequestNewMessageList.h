#pragma once

#include "RequestMessageReceiveBase.h"
#include "../Protocol/Socket.h"

class EmailFolder;
class IbisInteger;
class SqliteDatabase;
class StringBase;
class WorkerThread;
template <typename T> class IbisPointerVector;

class RequestNewMessageList : public RequestMessageReceiveBase, public SocketEventListener {
public:
	explicit RequestNewMessageList(int sequenceId);
	virtual ~RequestNewMessageList();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();
	virtual void OnSocketEvent(int event);

	void SetActive(bool active) { m_active = active; }

	int m_accountId;
	int m_folderId;
	EventListener *m_listener;
	WorkerThread *m_worker;

private:
	int ReceiveImapRange(EventListener *listener, EmailFolder *folder, int startSeq,
			     int endSeq, int maxListCount);
	int GetUndownloadedMessageIds(SqliteDatabase *db, int accountId, int folderId,
				      IbisPointerVector<IbisInteger> *outIds);
	int DeleteUndownloadedMessages(SqliteDatabase *db, EventListener *listener, int eventId,
				       EventResultBase *result);
	int MarkMessageListUndownloaded(SqliteDatabase *db, int accountId, int folderId,
					StringBase *excludeIds);
	int MarkMessagePartsUndownloaded(SqliteDatabase *db, int accountId, int folderId,
					 StringBase *excludeIds);
	int MarkMessagesUndownloaded(SqliteDatabase *db, int accountId, int folderId,
				     StringBase *excludeIds);
	int CheckMessageUidExists(SqliteDatabase *db, int accountId, int folderId,
				  const char *uid);
	int CheckMessageUidExists(SqliteDatabase *db, int accountId, int folderId, int uid);
	int UpdateAccountUnreadCount(SqliteDatabase *db, int accountId);
	int UpdateFolderUnreadCount(SqliteDatabase *db, int accountId, int folderId,
				    int unreadCount);
	int ReceiveImapNew(EventListener *listener);
	int ReceivePop3New(EventListener *listener);
};
