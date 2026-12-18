#pragma once

#include "EventRequest.h"

class EmailAttachment;
class SqliteDatabase;
class StringBase;

class RequestAttachmentAdd : public EventRequest {
public:
	explicit RequestAttachmentAdd(int sequenceId);
	virtual ~RequestAttachmentAdd();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	int m_messageId;
	EmailAttachment *m_attachment;

private:
	int UpdateMessageSize(SqliteDatabase *db, SceInt64 messageSize, int mode);
	int UpdateDraftPartsDownloadedFlag(SqliteDatabase *db, int mode);
	int UpdateMessageDownloadedFlag(SqliteDatabase *db, int mode);
	int UpdateDraftPartDownloadedFlag(SqliteDatabase *db, int mode);
	int DeleteAttachmentPart(SqliteDatabase *db);
	int CopyAttachmentFile();
	int InsertMessagePart(SqliteDatabase *db, int mode);
	void MakePartFilePath();
	int MakeMessageDirectory();
	int GetMessageInfo(SqliteDatabase *db, int messageId);

	int m_attachmentCount;
	int m_messageSize;

	int m_messageAccountId;
	int m_messageFolderId;
	int m_messageMessageId;
	StringBase *m_messageUid;
	StringBase *m_messageIdHeader;
	StringBase *m_messageFrom;
	StringBase *m_messageOriginalFrom;
	StringBase *m_messageTo;
	StringBase *m_messageOriginalTo;
	StringBase *m_messageCc;
	StringBase *m_messageOriginalCc;
	StringBase *m_messageBcc;
	StringBase *m_messageOriginalBcc;
	StringBase *m_messageReplyTo;
	StringBase *m_messageOriginalReplyTo;
	StringBase *m_messageInReplyTo;
	StringBase *m_messageReferences;
	StringBase *m_messageSubject;
	StringBase *m_messageOriginalSubject;
	StringBase *m_messageSentDate;
	StringBase *m_messageReceiveDate;
	int m_messagePriority;
	StringBase *m_messagePreviewBody;
	int m_messageAttachmentCount;
	int m_messageFlag;
	int m_messageDownloadedFlag;
	int m_messageMessageSize;
	int m_messageStatusFlag;
	int m_messageReplyMessageId;

	int m_partAccountId;
	int m_partFolderId;
	int m_partMessageId;
	int m_partIndex;
	int m_partType;
	StringBase *m_partOriginalHeader;
	StringBase *m_partMimeType;
	StringBase *m_partCharset;
	StringBase *m_partEncoding;
	StringBase *m_partFileName;
	StringBase *m_partCid;
	StringBase *m_partSection;
	StringBase *m_partFilePath;
	int m_partDownloadedFlag;
	int m_partStatusFlag;

	StringBase *m_sourcePath;
	StringBase *m_messageDirectory;
	StringBase *m_partFile;
};
