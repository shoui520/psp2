#pragma once

#include "EventRequest.h"
#include "../Protocol/Socket.h"
#include "../Utility/StringBase.h"
#include "PRXMain.h"
#include <stddef.h>

class SqliteDatabase;
class WorkerThread;

class RequestCleanRecycleBin : public EventRequest, public SocketEventListener {
public:
	explicit RequestCleanRecycleBin(int sequenceId);
	virtual ~RequestCleanRecycleBin();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();
	virtual void OnSocketEvent(int event);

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
	int *m_messageIds;
	int m_messageCount;
	StringBase *m_result;
	EventListener *m_listener;
	WorkerThread *m_worker;

private:
	int ResetMessageListDownloadedFlag(SqliteDatabase *db, int accountId, int messageId);
	int ResetMessagePartDownloadedFlag(SqliteDatabase *db, int accountId, int messageId);
	int DeleteMessages(SqliteDatabase *db, int accountId, bool isImap, bool leaveOnServer,
			   int *messageIds, int count, EventListener *listener, bool *outTaskInserted);
};
