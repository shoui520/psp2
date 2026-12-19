#pragma once

#include "EventRequest.h"
#include "PRXMain.h"
#include "../Utility/Hashtable.h"
#include <stddef.h>

class EmailFolder;
class EmailMessage;
class SqliteDatabase;
class WorkerThread;

class RequestSwitchSeen : public EventRequest {
public:
	explicit RequestSwitchSeen(int sequenceId);
	virtual ~RequestSwitchSeen();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	void SetMessageIds(const int *messageIds, int count)
	{
		if (m_messageIds != NULL)
			emailFree(m_messageIds);
		m_messageIds = static_cast<int *>(emailMalloc(count * sizeof(int)));
		email_memcpy(m_messageIds, messageIds, count * sizeof(int));
		m_messageCount = count;
	}

	int m_taskSequenceId;
	int m_accountId;
	int m_folderId;
	int *m_messageIds;
	int m_messageCount;
	bool m_seen;
	WorkerThread *m_worker;

private:
	int UpdatePop3ReadFlag(SqliteDatabase *db, int accountId, int folderId, int messageId,
			       bool seen);
	int UpdateImapReadFlag(SqliteDatabase *db, int accountId, int folderId, int messageId,
			       bool seen);
	int GetMessage(SqliteDatabase *db, int messageId, EmailMessage *message);
	int GetFolder(SqliteDatabase *db, int accountId, int folderId, EmailFolder *folder);
	int SwitchSeenMessages(SqliteDatabase *db, int accountId, bool isImap, int folderId,
			       int *messageIds, int count, bool seen, EventListener *listener,
			       bool *outTaskInserted);
	int GetFolderMessageIds(SqliteDatabase *db, int accountId, int folderId, int *outIds,
				int maxCount);
	int GetFolderMessageCount(SqliteDatabase *db, int accountId, int folderId, int *outCount);
	int GetFolders(SqliteDatabase *db, IbisPointerVector<EmailFolder> *folders, int accountId,
		       int mode);
};
