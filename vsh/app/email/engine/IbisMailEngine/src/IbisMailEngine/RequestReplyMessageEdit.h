#pragma once

#include "EventRequest.h"
#include <scetypes.h>

class EmailAccount;
class SqliteDatabase;
class StringBase;
template <typename T> class IbisPointerVector;

class RequestReplyMessageEdit : public EventRequest {
public:
	explicit RequestReplyMessageEdit(int sequenceId);
	virtual ~RequestReplyMessageEdit();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_unusedParam;
	int m_accountId;
	int m_folderId;
	int m_messageId;
	int m_partIndexParam;
	int m_editType;

private:
	int GetAccountList(SqliteDatabase *db, IbisPointerVector<EmailAccount> *accounts);
	int UpdateMessageSize(SqliteDatabase *db, SceInt64 size, int mode);
	int UpdateMessagePartCharset(SqliteDatabase *db);
	int FormatBody(bool *outCharsetChanged);
	int GetOrigMessageInfo(SqliteDatabase *db);
	int InsertMessagePart(SqliteDatabase *db, int mode);
	void BuildPartFilePath();
	int PrepareMessageDir();
	int CopyAttachmentFile();
	int GetMessagePart(SqliteDatabase *db);
	int InsertMessageList(SqliteDatabase *db, int mode);
	int PrepareReplyHeaders();
	int GetMessageDetail(SqliteDatabase *db);
	int GetSettingTemplate(SqliteDatabase *db);
	int GetAccountNameAddress(SqliteDatabase *db);
	int GetMessageAccountAndFolder(SqliteDatabase *db, int messageId);

	StringBase *m_mimeTypeParam;
	StringBase *m_fileNameParam;
	StringBase *m_filePathParam;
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
	int m_replyMessageId;
	int m_forwardMessageId;
	StringBase *m_origMsgFrom;
	StringBase *m_origMsgTo;
	StringBase *m_origMsgCc;
	StringBase *m_origMsgSubject;
	StringBase *m_origMsgDate;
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
	StringBase *m_signature;
	int m_bccMe;
	int m_defaultAccountId;
	StringBase *m_template;
	StringBase *m_accountName;
	StringBase *m_accountAddress;
	StringBase *m_accountFormatted;
	StringBase *m_srcCharset;
	StringBase *m_dstCharset;
	StringBase *m_srcBodyPath;
	StringBase *m_dstBodyPath;
	StringBase *m_srcAttachmentPath;
	StringBase *m_messageDir;
	StringBase *m_partOutPath;
	StringBase *m_tmplName;
	StringBase *m_tmplAddress;
	StringBase *m_tmplReserved;
	StringBase *m_formattedBody;
	StringBase *m_bodySrcCharset;

public:
	int m_maxAttachments;
};
