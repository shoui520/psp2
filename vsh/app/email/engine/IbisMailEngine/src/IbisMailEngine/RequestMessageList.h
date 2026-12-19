#pragma once

#include "EventRequest.h"

class WorkerThread;

class RequestMessageList : public EventRequest {
public:
	explicit RequestMessageList(int sequenceId);
	virtual ~RequestMessageList();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

private:
	// The original list fields begin at 0x3c. This request leaves the intervening words untouched.
	unsigned int : 32;
	unsigned int : 32;
	unsigned int : 32;

public:
	int m_listId;
	int m_index;
	WorkerThread *m_worker;

	static int GetMessage(SqliteDatabase *db, int accountId, int folderId, int messageId,
			      EmailMessage *message);
	static int LoadMessageExtra(SqliteDatabase *db, int messageId, EmailMessage *message);
};
