#pragma once

#include "EventRequest.h"

class MessageBody;
class SqliteDatabase;

class RequestMessageBodyDivide : public EventRequest {
public:
	explicit RequestMessageBodyDivide(int sequenceId);
	virtual ~RequestMessageBodyDivide();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	int m_folderId;
	int m_messageId;
	int m_offset;
	int m_length;
	int m_mode;

private:
	int ReadMessageBody(MessageBody **outBody, const char *filePath, const char *charset);
	int GetPartInfo(SqliteDatabase *db, StringBase **outFilePath, StringBase **outCharset, int type);
};
