#pragma once

#include "RequestMessageReceiveBase.h"
#include <scetypes.h>

class EmailAccount;
class EmailDraftMessage;
class EmailFolder;
class EmailMessage;
class EmailMessagePart;
class EmailMessagePartInfo;
class SqliteDatabase;
class StringBase;
template <typename T> class IbisPointerVector;

class RequestMessageSave : public RequestMessageReceiveBase {
public:
	explicit RequestMessageSave(int sequenceId);
	virtual ~RequestMessageSave();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	EmailDraftMessage *m_draft;
	int m_charsetType;

private:
	int GetMessageSizeById(SqliteDatabase *db, int messageId, int *outSize);
	int GetMessageUid(SqliteDatabase *db, int accountId, int folderId, int messageId,
			  StringBase **outUid);
	int GetFolderById(SqliteDatabase *db, int accountId, int folderId, EmailFolder *folder);
	int QueueDraftSyncTasks(SqliteDatabase *db, int sequenceId, EmailAccount *oldAccount,
				int origMessageId, EmailAccount *newAccount, int newMessageId);
	int UpdateMessageStatusList(SqliteDatabase *db, bool hasOrigMessage,
				    IbisPointerVector<EmailMessagePartInfo> *notifications);
	int ProcessBodyPart(SqliteDatabase *db, EmailMessagePart *part, SceInt64 *outNewSize,
			    SceInt64 *outOldSize, bool writeFile);
	int UpdateMessageSize(SqliteDatabase *db, SceInt64 size, int mode);
	int UpdateDraftParts(SqliteDatabase *db, EmailAccount *newAccount, EmailMessage *message,
			     EmailMessagePart *part, int oldAccountId);
	int FormatRecipients(EmailMessage *message, int fieldType);
	int UpdateDraftMessage(SqliteDatabase *db, EmailAccount *newAccount, EmailMessage *message,
			       int oldAccountId);
	int GetBodyPartPath(SqliteDatabase *db, EmailMessagePart *part);
	int GetMessageAccountId(SqliteDatabase *db, int messageId, int *outAccountId);
	int GetAccountInfo(SqliteDatabase *db, int accountId, EmailAccount *account);
	int GetDraftMessageInfo(SqliteDatabase *db, EmailMessage *message, int *outOldAccountId);

	StringBase *m_draftTo;
	StringBase *m_draftCc;
	StringBase *m_draftBcc;
	StringBase *m_draftSubject;
	StringBase *m_draftBody;
	int m_draftFlags;
	int m_draftAccountId;
	int m_draftMessageId;
	int m_draftOrigMessageId;
	int m_draftCharset;
	int m_draftEncoding;
	int m_draftPriority;
	int m_msgAccountId;
	int m_msgFolderId;
	int m_msgId;
	int m_msgReserved;
	StringBase *m_msgUid;
	StringBase *m_msgIdHeader;
	StringBase *m_from;
	StringBase *m_origFrom;
	StringBase *m_to;
	StringBase *m_origTo;
	StringBase *m_cc;
	StringBase *m_origCc;
	StringBase *m_bcc;
	StringBase *m_origBcc;
	StringBase *m_replyTo;
	StringBase *m_origReplyTo;
	StringBase *m_inReplyTo;
	StringBase *m_references;
	StringBase *m_subject;
	StringBase *m_origSubject;
	StringBase *m_sentDate;
	StringBase *m_receiveDate;
	int m_priority;
	StringBase *m_previewBody;
	int m_attachmentCount;
	int m_flag;
	int m_downloadedFlag;
	SceInt64 m_messageSize;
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
	StringBase *m_messageDir;
};
