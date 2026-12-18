#pragma once

#include "EventRequest.h"

class EmailMessage;
class EmailMessagePart;
class IbisOutputStream;
class SqliteDatabase;
class StringBase;

class RequestCreateMhtmlFile : public EventRequest {
public:
	explicit RequestCreateMhtmlFile(int sequenceId);
	virtual ~RequestCreateMhtmlFile();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}

	int m_accountId;
	int m_folderId;
	int m_messageId;

private:
	int RemoveMhtmlFile();
	StringBase *GetPartFilePath(int partIndex);
	int WritePartData(IbisOutputStream *out, int *written, int partIndex);
	int WriteMessageHeader(IbisOutputStream *out, int *written, bool multipart, const char *from,
			       const char *subject);
	int WriteBoundary(IbisOutputStream *out, int *written, bool last);
	int WritePartDataBase64(IbisOutputStream *out, int *written, int partIndex);
	int WritePartHeader(IbisOutputStream *out, int *written, EmailMessagePart *part, bool inlinePart);
	int GetMessagePartList(SqliteDatabase *db, int accountId, int folderId, int messageId,
			       IbisPointerVector<EmailMessagePart> *parts);
	int CreateMhtmlFile(SqliteDatabase *db, const char *from, const char *subject, const char *sentDate);
	int GetMessage(SqliteDatabase *db, int messageId, EmailMessage *message);
	int CreateBoundary();

	char m_boundary[70];
};
