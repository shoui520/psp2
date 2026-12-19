#pragma once

#include "../Data/Message.h"
#include "../Data/MessageStatus.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Object.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

class RequestBase;
class SqliteDatabase;

class ReceiveClientBase : public IbisObject {
public:
	ReceiveClientBase();
	virtual ~ReceiveClientBase() = 0;

	virtual int ReceiveMessage(SqliteDatabase *db, int *outStats) = 0;
	virtual int ReceiveMessageBody(SqliteDatabase *db) = 0;

	EmailMessageStatus *CreateMessageStatus(const EmailMessage *message);
	EmailMessage *LoadMessage(SqliteDatabase *db, int *outError);
	static int UpdatePartCharset(SqliteDatabase *db, int accountId, int messageId,
				     int partIndex, const char *charset);
	static int ConvertCharsetToUtf8(unsigned int charsetId, const StringBase *src, StringBase *out);
	static const char *DetectCharset(const StringBase *text);
	static StringBase *DecodeHeaderString(const StringBase *encoded);
	int SelectNextMessageId(SqliteDatabase *db);
	static int MergeCharset(const StringBase *a, const StringBase *b, StringBase *out, bool *matched);
	int CreateMessageDirectory();
	StringBase *BuildPartFilePath(int partIndex) const;
	StringBase *ParseSentDate(IbisHashtable<StringBase, StringBase> *headers);
	int ParsePriority(IbisHashtable<StringBase, StringBase> *headers);
	int UpdatePartDownloadedFlag(SqliteDatabase *db, int partIndex, int flag);
	StringBase *ConvertToUtf8(const StringBase *src, const StringBase *charset, int *outError);
	int DecodeRfc2231Value(StringBase **charset, StringBase **lang, bool hasCharset,
			       const StringBase *value, StringBase **outBytes);
	StringBase *GetParameterFileName(const StringBase *paramName,
					 IbisHashtable<StringBase, StringBase> *params);

	void SetRequest(RequestBase *request) { m_callback = request; }
	void SetCallbackContext(int ctx) { m_callbackContext = ctx; }
	void SetAccountId(int accountId) { m_accountId = accountId; }
	void SetFolderId(int folderId) { m_folderId = folderId; }
	void SetMessageId(int messageId) { m_messageId = messageId; }
	void SetStatusCode(int statusCode) { m_statusCode = statusCode; }
	void SetTargetType(int targetType) { m_targetType = targetType; }
	void SetCheckUidLimit(bool check) { m_checkUidLimit = check; }
	void SetMessageUid(const char *uid)
	{
		if (m_messageUid) {
			delete m_messageUid;
			m_messageUid = NULL;
		}
		if (uid)
			m_messageUid = new StringBase(uid, -1);
	}
	void SetMailbox(const char *mailbox)
	{
		if (m_mailbox) {
			delete m_mailbox;
			m_mailbox = NULL;
		}
		if (mailbox)
			m_mailbox = new StringBase(mailbox, -1);
	}
	int GetLastError() const { return m_lastError; }
	int GetStatusCode() const { return m_statusCode; }
	StringBase *GetMessageUid() const { return m_messageUid; }
	StringBase *GetServerMessage() const { return m_serverMessage; }
	bool IsDiskFull() const { return m_cancelled; }

protected:
	void *m_callback;
	int m_callbackContext;
	bool m_cancelled;
	int m_accountId;
	int m_folderId;
	int m_messageId;
	int m_statusCode;
	StringBase *m_messageUid;
	StringBase *m_messageDirectory;
	int m_lastError;
	StringBase *m_serverMessage;
	int m_targetType;
	StringBase *m_statusText;
	StringBase *m_mailbox;
	bool m_checkUidLimit;
};
