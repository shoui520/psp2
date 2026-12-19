#pragma once

#include "ReceiveClientBase.h"
#include "../Utility/Hashtable.h"
#include "../Utility/StringBase.h"

class MailReceiveManager;
class ProtocolInputStream;
class SqliteDatabase;

struct Pop3MimePartContext {
	Pop3MimePartContext()
		: state(1)
		, partNumber(0)
		, headers(NULL)
		, dispParams(NULL)
		, boundary(NULL)
		, mimeType(NULL)
		, charset(NULL)
		, partType(3)
		, fileName(NULL)
		, filePath(NULL)
		, downloadedFlag(-2)
		, isAlternative(false)
	{
	}

	~Pop3MimePartContext()
	{
		if (headers) {
			delete headers;
			headers = NULL;
		}
		if (dispParams) {
			delete dispParams;
			dispParams = NULL;
		}
		if (boundary) {
			delete boundary;
			boundary = NULL;
		}
		if (mimeType) {
			delete mimeType;
			mimeType = NULL;
		}
		if (charset) {
			delete charset;
			charset = NULL;
		}
		if (fileName) {
			delete fileName;
			fileName = NULL;
		}
		if (filePath) {
			delete filePath;
			filePath = NULL;
		}
	}

	int state;
	int partNumber;
	IbisHashtable<StringBase, StringBase> *headers;
	IbisHashtable<StringBase, StringBase> *dispParams;
	StringBase *boundary;
	StringBase *mimeType;
	StringBase *charset;
	int partType;
	StringBase *fileName;
	StringBase *filePath;
	int downloadedFlag;
	bool isAlternative;
};

class POPMailDownloadManager : public ReceiveClientBase {
public:
	explicit POPMailDownloadManager(MailReceiveManager *receiveManager);
	virtual ~POPMailDownloadManager();

	virtual int ReceiveMessage(SqliteDatabase *db, int *outStats);
	virtual int ReceiveMessageBody(SqliteDatabase *db);

	int UpdateUnreadCounts(SqliteDatabase *db);
	int InsertReceivedUid(SqliteDatabase *db);
	int UpdateMessagePreview(SqliteDatabase *db, const StringBase *previewBody,
				 const StringBase *subject, const StringBase *from,
				 const StringBase *to, const StringBase *cc,
				 const StringBase *bcc, const StringBase *replyTo);
	int SelectFirstTextPart(SqliteDatabase *db, int *outPartIndex,
				StringBase **outFilePath, StringBase **outCharset);
	int FinalizeMessagePreview(SqliteDatabase *db);
	int PopFinishedMimeParts(IbisPointerVector<Pop3MimePartContext> *stack, int popCount);
	int InsertMessagePart(SqliteDatabase *db, int partIndex, int partType,
			      const StringBase *mimeType, const StringBase *charset,
			      const StringBase *encoding, const StringBase *fileName,
			      const StringBase *contentId, const char *filePath,
			      int downloadedFlag);
	int DeleteMessagePart(SqliteDatabase *db, int partIndex);
	int SaveMimePartBody(char **buf, int *bufLen, IbisPointerVector<Pop3MimePartContext> *stack,
			     Pop3MimePartContext *ctx, SqliteDatabase *db, bool isUpdate, bool isEof);
	int ReadToBoundary(char **buf, int *bufLen, IbisPointerVector<Pop3MimePartContext> *stack,
			   Pop3MimePartContext *ctx);
	int UpdateMessage(SqliteDatabase *db, const StringBase *messageUid,
			  const StringBase *messageIdHeader, const StringBase *origFrom,
			  const StringBase *origTo, const StringBase *origCc,
			  const StringBase *origBcc, const StringBase *origReplyTo,
			  const StringBase *inReplyTo, const StringBase *references,
			  const StringBase *origSubject, const StringBase *sentDate,
			  const StringBase *receiveDate, int priority,
			  const StringBase *previewBody, int attachmentCount,
			  int flag, int downloadedFlag);
	int InsertMessage(SqliteDatabase *db, const StringBase *messageUid,
			  const StringBase *messageIdHeader, const StringBase *origFrom,
			  const StringBase *origTo, const StringBase *origCc,
			  const StringBase *origBcc, const StringBase *origReplyTo,
			  const StringBase *inReplyTo, const StringBase *references,
			  const StringBase *origSubject, const StringBase *sentDate,
			  const StringBase *receiveDate, int priority,
			  const StringBase *previewBody, int attachmentCount,
			  int flag, int downloadedFlag);
	int IsUidReceived(SqliteDatabase *db, int accountId, const StringBase *uid);
	int CheckOrComputeFallbackUid(SqliteDatabase *db,
				      IbisHashtable<StringBase, StringBase> *headers);
	int ParsePartHeaders(char **buf, int *bufLen, IbisPointerVector<Pop3MimePartContext> *stack,
			     Pop3MimePartContext *ctx, SqliteDatabase *db, bool isUpdate);
	int ParseMimeEntity(char **buf, int *bufLen, IbisPointerVector<Pop3MimePartContext> *stack,
			    SqliteDatabase *db, bool isUpdate, bool isEof);
	int UnstuffDotLines(char *dst, const char *src, int srcLen);
	int ReadPop3Chunk(ProtocolInputStream *stream, char **buf, int *bufLen);
	int GetReceivedUidCount(SqliteDatabase *db);
	int FetchAndCheckUid(SqliteDatabase *db, int msgNum);

private:
	MailReceiveManager *m_receiveManager;
	int m_partCounter;
	int m_plainPartIndex;
	int m_htmlPartIndex;
	bool m_truncated;
	int m_attachmentCount;
	StringBase *m_sentDate;
	StringBase *m_origSubject;
	StringBase *m_origFrom;
	StringBase *m_origTo;
	StringBase *m_origCc;
	StringBase *m_origBcc;
	StringBase *m_origReplyTo;
	int m_receivedUidCount;
	bool m_hasPlain;
	bool m_hasHtml;
	bool m_hasAttachment;
	StringBase m_plainFilePath;
	StringBase m_plainCharset;
	int m_plainPartId;
};
