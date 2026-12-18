#pragma once

#include "EventRequest.h"

class EmailMessage;
class SqliteDatabase;

class RequestMessageEditCancel : public EventRequest {
public:
	explicit RequestMessageEditCancel(int sequenceId);
	virtual ~RequestMessageEditCancel();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_messageId;

private:
	int DeleteDraftMessage(SqliteDatabase *db, int accountId, int folderId, int messageId);
	int GetMessage(SqliteDatabase *db, int messageId, EmailMessage *message);
};
