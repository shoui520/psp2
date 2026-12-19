#pragma once

#include "EventRequest.h"
#include "PRXMain.h"

class EmailMessage;
class StringBase;

class RequestMessageMove : public EventRequest {
public:
	explicit RequestMessageMove(int sequenceId);
	virtual ~RequestMessageMove();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}

	void SetMessageIds(const int *messageIds, int count)
	{
		if (m_messageIds)
			emailFree(m_messageIds);
		m_messageIds = static_cast<int *>(emailMalloc(count * sizeof(int)));
		email_memcpy(m_messageIds, messageIds, count * sizeof(int));
		m_messageCount = count;
	}

	int m_taskSequenceId;
	int m_accountId;
	int m_sourceFolderId;
	int m_destinationFolderId;
	int *m_messageIds;
	int m_messageCount;
	int m_reserved;

private:
	int UpdateFolderUnreadCount(SqliteDatabase *db, int accountId, int sourceId, int destinationId);
	int GetMoveMessage(SqliteDatabase *db, int messageId, EmailMessage *message);
	int CheckFolders(const StringBase *sourcePath, const StringBase *destinationPath);
	int MoveMessages(SqliteDatabase *db, int accountId, bool isImap, int sourceId,
			 int destinationId, const int *messageIds, int count,
			 EventListener *listener, bool *taskInserted);
};
