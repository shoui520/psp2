#pragma once

#include "EventRequest.h"
#include <scetypes.h>

class EmailAccount;
class EmailAttachment;
class SqliteDatabase;
class StringBase;
template <typename T> class IbisPointerVector;

class RequestNewMessageEdit : public EventRequest {
public:
	explicit RequestNewMessageEdit(int sequenceId);
	virtual ~RequestNewMessageEdit();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	EmailAttachment *m_attachment;
	int m_accountId;
	StringBase *m_mimeType;
	StringBase *m_fileName;
	StringBase *m_filePath;
	int m_partIndexParam;

private:
	int GetAccountList(SqliteDatabase *db, IbisPointerVector<EmailAccount> *accounts);
	int UpdateMessageSize(SqliteDatabase *db, SceInt64 size, int mode);
	int UpdateMessagePartCharset(SqliteDatabase *db);
	int GetSettingTemplate(SqliteDatabase *db);
	int InsertMessagePart(SqliteDatabase *db, int mode);
	int PrepareMessageDir();
	int InsertMessageList(SqliteDatabase *db, int mode);
	int GetAccountNameAddress(SqliteDatabase *db);

	int m_msgAccountId;
	int m_msgFolderId;
	int m_msgId;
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
	int m_statusFlag;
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
	StringBase *m_bodyFilePath;
	StringBase *m_bodyCharset;
	StringBase *m_signature;
	int m_bccMe;
	int m_defaultAccountId;
	StringBase *m_template;
	StringBase *m_accountName;
	StringBase *m_accountAddress;
	StringBase *m_messageDir;
	StringBase *m_tmplDate;
	StringBase *m_tmplName;
	StringBase *m_tmplAddress;
	StringBase *m_tmplAccountName;
	StringBase *m_tmplAccountAddress;
	StringBase *m_tmplQuotePrefix;
	StringBase *m_tmplSrcCharset;
	StringBase *m_formattedBody;
};
