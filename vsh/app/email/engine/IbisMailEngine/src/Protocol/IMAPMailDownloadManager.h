#pragma once

#include "ImapProtocol.h"
#include "ReceiveClientBase.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/StringBase.h"

class MailReceiveManager;

struct ImapBodyPartInfo {
	StringBase encoding;
	StringBase filePath;
	StringBase charset;
};

class IMAPMailDownloadManager : public ReceiveClientBase {
public:
	explicit IMAPMailDownloadManager(MailReceiveManager *receiveManager);
	virtual ~IMAPMailDownloadManager();

	virtual int ReceiveMessage(SqliteDatabase *db, int *outStats);
	virtual int ReceiveMessageBody(SqliteDatabase *db);

	void InitBodyState();
	void ClearBodyState();

	int InsertMessagePart(SqliteDatabase *db, int partIndex, int partType,
			      const StringBase *mimeType, const StringBase *charset,
			      const StringBase *encoding, const StringBase *fileName,
			      const StringBase *section, const StringBase *contentId,
			      const char *filePath, int downloadedFlag);
	int InsertMessage(SqliteDatabase *db, const StringBase *messageUid,
			  const StringBase *messageIdHeader, const StringBase *origFrom,
			  const StringBase *origTo, const StringBase *origCc,
			  const StringBase *origBcc, const StringBase *origReplyTo,
			  const StringBase *inReplyTo, const StringBase *references,
			  const StringBase *origSubject, const StringBase *sentDate,
			  const StringBase *receiveDate, int priority,
			  const StringBase *previewBody, int attachmentCount,
			  int flag, int downloadedFlag);
	int SaveMessageAndParts(SqliteDatabase *db, IbisHashtable<StringBase, StringBase> *headers,
				int flags);
	int UpdatePartCharsetAndDownloadedFlag(SqliteDatabase *db, const char *charset,
					       int partIndex, int downloadedFlag);
	StringBase *WriteFetchBody(ImapFetchInputStream *stream, const char *path,
				   const char *encoding, int *downloadedFlag,
				   int accountId, bool detectCharset, StringBase **preview);
	int GetPartEncoding(SqliteDatabase *db, int accountId, int messageId,
			    int partIndex, StringBase *outEncoding);
	int DownloadBodyPart(ImapFetchInputStream *stream, SqliteDatabase *db,
			     unsigned int bodyKind, int partIndex);
	ImapFetchInputStream *FetchPartBody(int partIndex, int *outError);
	IbisHashtable<StringBase, StringBase> *ParseHeaders(SqliteDatabase *db,
							    const StringBase *rawHeader,
							    int *outError);
	int ProcessFetchResponse(SqliteDatabase *db, ImapFetchResponse *response, int *outStats);
	int UpdateMessageFlag(SqliteDatabase *db, int flag);
	int MergeServerFlags(int serverFlags, int localFlags, unsigned int *outFlags);
	int FindMessageFlagsByUid(SqliteDatabase *db, const StringBase *uid, int *outStatus);
	int CheckAndUpdateFlags(SqliteDatabase *db, ImapFetchResponse *response);
	ImapFetchResponse *FetchSingleResponse(const char *items);
	ImapFetchInputStream *FetchRangeStream(const char *items, int startSeq, int endSeq);
	ImapFetchInputStream *FetchRange(SqliteDatabase *db, int startSeq, int endSeq, int *outError);
	ImapFetchResponse *ReadNextFetchResponse(ImapFetchInputStream *stream, int *outError);
	int DownloadPartSection(const char *section, const char *path, const char *encoding,
				int *downloadedFlag, int accountId, unsigned int partType,
				bool detectCharset, const char **outCharset);
	int DownloadPartSections(const char *section, const char *path, const char *encoding,
				 int *downloadedFlag, int accountId, unsigned int partType,
				 bool detectCharset, const char **outCharset,
				 IbisPointerVector<StringBase> *sections);

private:
	MailReceiveManager *m_receiveManager;
	int m_plainIndex;
	int m_htmlIndex;
	int m_attachmentCount;
	IbisPointerVector<ImapBodyStructurePart> *m_parts;
	ImapBodyPartInfo m_bodyParts[2];
	IbisPointerVector<IbisInteger> *m_extraTextIndices;
};
