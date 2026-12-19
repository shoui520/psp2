#pragma once

#include "EventRequest.h"
#include "PRXMain.h"

class EmailFolder;
class WorkerThread;

class RequestMessageMoveTrash : public EventRequest {
public:
	explicit RequestMessageMoveTrash(int sequenceId);
	virtual ~RequestMessageMoveTrash();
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
	WorkerThread *m_worker;

private:
	int MoveMessages(SqliteDatabase *db, int accountId, bool isImap, int sourceId,
			 int trashId, const int *messageIds, int count, EventListener *listener,
			 bool *taskInserted);
	int GetFolders(SqliteDatabase *db, IbisPointerVector<EmailFolder> *folders, int accountId,
		       int mode);
};
