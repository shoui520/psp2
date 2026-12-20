#include "IMAPMailDownloadManager.h"
#include "MailReceiveManager.h"
#include "MimeHeaderParser.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../IbisMailEngine/RequestBase.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/ByteArrayInputStream.h"
#include "../Utility/CharsetConverter.h"
#include "../Utility/Date.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
extern "C" {
#include <libkernel/libkernel.h>
}

void IMAPMailDownloadManager::InitBodyState()
{
	m_plainIndex = -1;
	m_htmlIndex = -1;
	m_attachmentCount = 0;
	m_parts = NULL;
	m_bodyParts[0].encoding.Append("", -1);
	m_bodyParts[0].filePath.Append("", -1);
	m_bodyParts[0].charset.Append("", -1);
	m_bodyParts[1].encoding.Append("", -1);
	m_bodyParts[1].filePath.Append("", -1);
	m_bodyParts[1].charset.Append("", -1);
	m_extraTextIndices->Clear();
}

IMAPMailDownloadManager::IMAPMailDownloadManager(MailReceiveManager *receiveManager)
	: ReceiveClientBase()
	, m_receiveManager(receiveManager)
{
	m_type = 101;
	m_extraTextIndices = new IbisPointerVector<IbisInteger>(false, true);
	InitBodyState();
}

void IMAPMailDownloadManager::ClearBodyState()
{
	if (m_parts) {
		delete m_parts;
		m_parts = NULL;
	}
	m_bodyParts[0].encoding.Clear();
	m_bodyParts[0].filePath.Clear();
	m_bodyParts[0].charset.Clear();
	m_bodyParts[1].encoding.Clear();
	m_bodyParts[1].filePath.Clear();
	m_bodyParts[1].charset.Clear();
	m_extraTextIndices->Clear();
}

IMAPMailDownloadManager::~IMAPMailDownloadManager()
{
	m_receiveManager = NULL;
	ClearBodyState();
	if (m_extraTextIndices) {
		delete m_extraTextIndices;
		m_extraTextIndices = NULL;
	}
}

int IMAPMailDownloadManager::InsertMessagePart(SqliteDatabase *db, int partIndex, int partType,
					       const StringBase *mimeType,
					       const StringBase *charset,
					       const StringBase *encoding,
					       const StringBase *fileName,
					       const StringBase *section,
					       const StringBase *contentId,
					       const char *filePath, int downloadedFlag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlInsertMessagePart);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindInt(":MessageID", m_statusCode);
	stmt->BindInt(":PartIndex", partIndex);
	stmt->BindInt(":Type", partType);
	stmt->BindText(":OriginalHeader", "");
	stmt->BindText(":MimeType", mimeType ? mimeType->GetString() : "text/plain");
	const char *cs = charset ? charset->GetString() : (partType == 0 ? "us-ascii" : "");
	stmt->BindText(":Charset", cs);
	stmt->BindText(":Encoding", encoding ? encoding->GetString() : "");
	stmt->BindText(":FileName", fileName ? fileName->GetString() : "");
	stmt->BindText(":CID", contentId ? contentId->GetString() : "");
	stmt->BindText(":Section", section ? section->GetString() : "");
	stmt->BindText(":FilePath", filePath);
	stmt->BindInt(":DownloadedFlag", downloadedFlag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	if (ret >= 0) {
		stmt.Reset(NULL);
		db->Unlock();
		return 0;
	}
	if (ret == static_cast<int>(0x8001001Cu) || ret == static_cast<int>(0x80106A6Cu))
		m_cancelled = true;
	db->Unlock();
	return ret;
}

int IMAPMailDownloadManager::InsertMessage(SqliteDatabase *db, const StringBase *messageUid,
					   const StringBase *messageIdHeader,
					   const StringBase *origFrom, const StringBase *origTo,
					   const StringBase *origCc, const StringBase *origBcc,
					   const StringBase *origReplyTo,
					   const StringBase *inReplyTo,
					   const StringBase *references,
					   const StringBase *origSubject,
					   const StringBase *sentDate,
					   const StringBase *receiveDate, int priority,
					   const StringBase *previewBody, int attachmentCount,
					   int flag, int downloadedFlag)
{
	IbisAutoPtr<StringBase> decSubject(DecodeHeaderString(origSubject));
	IbisAutoPtr<StringBase> decFrom(DecodeHeaderString(origFrom));
	IbisAutoPtr<StringBase> decTo(DecodeHeaderString(origTo));
	IbisAutoPtr<StringBase> decCc(DecodeHeaderString(origCc));
	IbisAutoPtr<StringBase> decBcc(DecodeHeaderString(origBcc));
	IbisAutoPtr<StringBase> decReplyTo(DecodeHeaderString(origReplyTo));

	if (m_statusText) {
		delete m_statusText;
		m_statusText = NULL;
	}
	switch (m_targetType) {
	case 0:
	case 1:
		m_statusText = new StringBase(sentDate);
		break;
	case 2:
	case 3:
		m_statusText = new StringBase(decFrom.Get());
		break;
	case 4:
	case 5:
		m_statusText = new StringBase(decSubject.Get());
		break;
	default:
		m_statusText = new StringBase("", -1);
		break;
	}

	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int lastRowId = -1;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlInsertMessageList);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindText(":MessageUID", messageUid ? messageUid->GetString() : "");
	stmt->BindText(":MessageIDHeader", messageIdHeader ? messageIdHeader->GetString() : "");
	stmt->BindText(":OriginalFrom", origFrom ? origFrom->GetString() : "");
	stmt->BindText(":OriginalTo", origTo ? origTo->GetString() : "");
	stmt->BindText(":OriginalCc", origCc ? origCc->GetString() : "");
	stmt->BindText(":OriginalBcc", origBcc ? origBcc->GetString() : "");
	stmt->BindText(":OriginalReplyTo", origReplyTo ? origReplyTo->GetString() : "");
	stmt->BindText(":InReplyTo", inReplyTo ? inReplyTo->GetString() : "");
	stmt->BindText(":References", references ? references->GetString() : "");
	stmt->BindText(":OriginalSubject", origSubject ? origSubject->GetString() : "");
	stmt->BindText(":ReceiveDate", receiveDate ? receiveDate->GetString() : "");
	stmt->BindInt(":Priority", priority);
	stmt->BindText(":PreviewBody", previewBody ? previewBody->GetString() : "");
	stmt->BindInt(":AttachmentCount", attachmentCount);
	stmt->BindInt(":Flag", flag);
	stmt->BindInt(":DownloadedFlag", downloadedFlag);
	stmt->BindText(":SentDate", sentDate ? sentDate->GetString() : "");
	stmt->BindText(":From", decFrom ? decFrom->GetString() : "");
	stmt->BindText(":To", decTo ? decTo->GetString() : "");
	stmt->BindText(":Cc", decCc ? decCc->GetString() : "");
	stmt->BindText(":Bcc", decBcc ? decBcc->GetString() : "");
	stmt->BindText(":ReplyTo", decReplyTo ? decReplyTo->GetString() : "");
	stmt->BindText(":Subject", decSubject ? decSubject->GetString() : "");

	ret = stmt->ExecuteUpdate();
	if (ret > 0)
		lastRowId = stmt->GetLastInsertRowId();
	stmt->Close();
	if (ret >= 0) {
		stmt.Reset(NULL);
		db->Unlock();
		if (lastRowId > 0)
			m_statusCode = lastRowId;
		return 0;
	}
	if (ret == static_cast<int>(0x8001001Cu) || ret == static_cast<int>(0x80106A6Cu))
		m_cancelled = true;
	db->Unlock();
	return ret;
}

int IMAPMailDownloadManager::SaveMessageAndParts(SqliteDatabase *db,
						 IbisHashtable<StringBase, StringBase> *headers,
						 int flags)
{
	if (!db)
		return 0;
	if (!db->BeginTransaction())
		return db->GetLastError();

	int ret = SelectNextMessageId(db);
	if (ret != 0)
		return ret;

	ret = CreateMessageDirectory();
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}

	m_attachmentCount = 0;
	for (int i = 0; i < m_parts->GetCount(); ++i) {
		ImapBodyStructurePart *part = m_parts->GetAt(i);
		StringBase *filePath = BuildPartFilePath(i + 1);
		int partType = 2;
		StringBase *fileName = NULL;

		if (i == m_plainIndex || i == m_htmlIndex) {
			partType = (i == m_plainIndex) ? 0 : 1;
			ImapBodyPartInfo &info = m_bodyParts[partType];
			if (part->encoding) {
				info.encoding.Clear();
				info.encoding.Append(part->encoding->GetString(), -1);
			}
			info.filePath.Clear();
			info.filePath.Append(filePath->GetString(), -1);
			IbisAutoPtr<StringBase> cs(new StringBase(part->parameters->Get("CHARSET")));
			if (cs) {
				info.charset.Clear();
				info.charset.Append(cs->GetString(), -1);
			}
		} else {
			if (part->flags & 1)
				partType = 4;
			if (partType == 2) {
				IbisAutoPtr<StringBase> decodedFileName;
				if (part->parameters && part->parameters->GetCount() > 0) {
					IbisAutoPtr<StringBase> fnKey(new StringBase("FILENAME", -1));
					IbisAutoPtr<StringBase> rawFn(GetParameterFileName(fnKey.Get(), part->parameters));
					if (rawFn && rawFn->GetLength() > 0 && rawFn->IndexOf("=?", 0) >= 0)
						decodedFileName.Reset(DecodeHeaderString(rawFn.Get()));
					else
						decodedFileName.Reset(new StringBase(rawFn.Get()));
				}
				if (decodedFileName && decodedFileName->GetLength() > 0) {
					fileName = decodedFileName.Release();
				} else {
					fileName = DecodeHeaderString(part->parameters->Get("NAME"));
				}
				if ((!fileName || !fileName->GetString()) &&
				    part->mediaType == ImapBodyStructurePart::Text &&
				    part->subtype == ImapBodyStructurePart::Plain) {
					IbisAutoPtr<StringBase> mergedCs(new StringBase());
					bool matched = false;
					MergeCharset(&m_bodyParts[0].charset,
						     part->parameters->Get("CHARSET"),
						     mergedCs.Get(), &matched);
					if (matched) {
						m_bodyParts[0].charset.Clear();
						m_bodyParts[0].charset.Append(mergedCs->GetString(), -1);
						partType = 3;
						m_extraTextIndices->Add(new IbisInteger(i));
					}
				}
			}
		}

		part->partType = partType;
		part->fileName = fileName;
		part->filePath = filePath;
		if (partType == 2)
			++m_attachmentCount;
	}

	int priority = ParsePriority(headers);
	ret = InsertMessage(db, m_messageUid,
			    headers->Get("MESSAGE-ID"),
			    headers->Get("ORIGINAL_FROM"),
			    headers->Get("ORIGINAL_TO"),
			    headers->Get("ORIGINAL_CC"),
			    headers->Get("ORIGINAL_BCC"),
			    headers->Get("ORIGINAL_REPLYTO"),
			    headers->Get("IN-REPLY-TO"),
			    headers->Get("REFERENCES"),
			    headers->Get("ORIGINAL_SUBJECT"),
			    headers->Get("SENT_DATE"),
			    headers->Get("RECEIVE_DATE"),
			    priority, NULL, m_attachmentCount, flags, 1);
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}

	for (int i = 0; i < m_parts->GetCount(); ++i) {
		ImapBodyStructurePart *part = m_parts->GetAt(i);
		StringBase *cs = part->parameters->Get("CHARSET");
		ret = InsertMessagePart(db, i + 1, part->partType, part->mimeType, cs,
					part->encoding, part->fileName, part->section,
					part->contentId, part->filePath->GetString(), 0);
		if (ret < 0) {
			db->RollbackTransaction();
			return ret;
		}
	}

	if (!db->CommitTransaction()) {
		ret = db->GetLastError();
		db->RollbackTransaction();
		return ret;
	}
	return 0;
}

int IMAPMailDownloadManager::UpdatePartCharsetAndDownloadedFlag(SqliteDatabase *db,
								const char *charset,
								int partIndex,
								int downloadedFlag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlUpdatePartCharsetAndDownloadedFlag);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":Charset", charset);
	stmt->BindInt(":DownloadedFlag", downloadedFlag);
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_statusCode);
	stmt->BindInt(":PartIndex", partIndex);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return ret < 0 ? ret : 0;
}

StringBase *IMAPMailDownloadManager::WriteFetchBody(ImapFetchInputStream *stream, const char *path,
						    const char *encoding, int *downloadedFlag,
						    int accountId, bool detectCharset,
						    StringBase **preview)
{
	int error = 0;
	StringBase *result = stream->WriteFetchBody(path, encoding, downloadedFlag,
						    static_cast<RequestBase *>(m_callback),
						    accountId, g_env.m_maxCacheSize,
						    detectCharset, &error);
	*preview = stream->TakePreview();
	stream->Close();

	if (error == 0)
		return result;
	if (m_serverMessage) {
		m_serverMessage->Clear();
		m_serverMessage->Append(m_receiveManager->GetServerMessage());
	} else {
		m_serverMessage = new StringBase(m_receiveManager->GetServerMessage());
	}
	m_lastError = error;
	delete result;
	return NULL;
}

int IMAPMailDownloadManager::GetPartEncoding(SqliteDatabase *db, int accountId, int messageId,
					     int partIndex, StringBase *outEncoding)
{
	if (!outEncoding)
		return static_cast<int>(0x80106A04u);
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectPartEncoding());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":PartIndex", partIndex);
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (!rs) {
		stmt->Close();
		db->Unlock();
		return static_cast<int>(0x80106A04u);
	}
	if (rs->Next(&ret)) {
		IbisAutoPtr<StringBase> enc(rs->GetString(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		outEncoding->Clear();
		outEncoding->Append(enc.Get());
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int IMAPMailDownloadManager::DownloadBodyPart(ImapFetchInputStream *stream, SqliteDatabase *db,
					      unsigned int bodyKind, int partIndex)
{
	if (partIndex < 0 || bodyKind >= 2 || !stream)
		return 0;

	IbisAutoPtr<StringBase> encoding(new StringBase());
	int ret = GetPartEncoding(db, m_accountId, m_statusCode, partIndex + 1, encoding.Get());
	if (ret != 0)
		return ret;

	ImapBodyPartInfo &info = m_bodyParts[bodyKind];
	const char *path = info.filePath.GetString();
	const char *charset = info.charset.GetString();
	bool detectCharset = CharsetConverter::GetCharsetId(charset) == 0;
	int downloadedFlag = -2;
	IbisAutoPtr<StringBase> preview;
	m_lastError = 0;
	IbisAutoPtr<StringBase> result(WriteFetchBody(stream, path, encoding->GetString(),
						      &downloadedFlag, m_accountId,
						      detectCharset, preview.GetAddress()));
	if (m_lastError < 0) {
		if (m_lastError == static_cast<int>(0x8001001Cu) ||
		    m_lastError == static_cast<int>(0x80106A6Cu))
			m_cancelled = true;
		return m_lastError;
	}
	if (detectCharset) {
		const char *detected = DetectCharset(preview.Get());
		if (detected)
			charset = detected;
	}
	if (!db->BeginTransaction())
		return db->GetLastError();
	ret = UpdatePartCharsetAndDownloadedFlag(db, charset, partIndex + 1, downloadedFlag);
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}
	if (!db->CommitTransaction()) {
		ret = db->GetLastError();
		db->RollbackTransaction();
		return ret;
	}
	return 0;
}

ImapFetchInputStream *IMAPMailDownloadManager::FetchPartBody(int partIndex, int *outError)
{
	ImapBodyStructurePart *part = m_parts->GetAt(partIndex);
	if (!part)
		return NULL;
	char items[32];
	sceClibSnprintf(items, sizeof(items), "BODY.PEEK[%s]", part->section->GetString());
	if (!m_mailbox)
		m_mailbox = new StringBase();
	ImapFetchInputStream *stream = m_receiveManager->UidFetch(
		m_accountId, m_mailbox->GetString(), m_messageUid->GetString(), items, outError);
	if (*outError != 0) {
		m_serverMessage = new StringBase(m_receiveManager->GetServerMessage());
		delete stream;
		return NULL;
	}
	if (!stream) {
		*outError = static_cast<int>(0x80106A04u);
		return NULL;
	}
	return stream;
}

IbisHashtable<StringBase, StringBase> *IMAPMailDownloadManager::ParseHeaders(
	SqliteDatabase *, const StringBase *rawHeader, int *outError)
{
	IbisAutoPtr<ByteArrayInputStream> in(
		new ByteArrayInputStream(rawHeader->GetString(), 0, rawHeader->GetLength(), false));
	IbisAutoPtr<MimeHeaderParser> parser(new MimeHeaderParser(in.Get()));
	IbisHashtable<StringBase, StringBase> *headers = parser->ParseHeaders(outError);
	if (*outError < 0 || !headers)
		return headers;

	IbisAutoPtr<IbisDate> now(new IbisDate());
	char recvBuf[20];
	sceClibSnprintf(recvBuf, sizeof(recvBuf), "%04d-%02d-%02d %02d:%02d:%02d",
			now->m_year, now->m_month, now->m_day, now->m_hour, now->m_minute, now->m_second);
	StringBase *receiveDate = new StringBase(recvBuf, -1);
	StringBase *sentDate = ParseSentDate(headers);
	if (!sentDate)
		sentDate = new StringBase(receiveDate);
	StringBase *priority = StringBase::ValueOf(ParsePriority(headers));

	StringBase *subject = new StringBase(headers->Get("SUBJECT"));
	StringBase *from = new StringBase(headers->Get("FROM"));
	StringBase *replyTo = new StringBase(headers->Get("REPLY-TO"));
	IbisAutoPtr<StringBase> rawTo(new StringBase(headers->Get("TO")));
	IbisAutoPtr<StringBase> rawCc(new StringBase(headers->Get("CC")));
	IbisAutoPtr<StringBase> rawBcc(new StringBase(headers->Get("BCC")));

	StringBase *to = rawTo->SubstringByCount(',', 100);
	StringBase *cc = rawCc->SubstringByCount(',', 100);
	StringBase *bcc = rawBcc->SubstringByCount(',', 100);

	headers->Put("ORIGINAL_SUBJECT", subject);
	headers->Put("ORIGINAL_FROM", from);
	headers->Put("ORIGINAL_REPLYTO", replyTo);
	headers->Put("ORIGINAL_TO", to);
	headers->Put("ORIGINAL_CC", cc);
	headers->Put("ORIGINAL_BCC", bcc);
	headers->Put("RECEIVE_DATE", receiveDate);
	headers->Put("SENT_DATE", sentDate);
	headers->Put("PRIORITY", priority);
	return headers;
}

int IMAPMailDownloadManager::ProcessFetchResponse(SqliteDatabase *db, ImapFetchResponse *response,
						  int *outStats)
{
	if (!response->header)
		return static_cast<int>(0x80106A13u);

	int err = 0;
	IbisAutoPtr<IbisHashtable<StringBase, StringBase> > headers(
		ParseHeaders(db, response->header, &err));
	if (err < 0) {
		m_lastError = err;
		return err;
	}
	if (!response->body)
		return static_cast<int>(0x80106A13u);

	int flags = 0;
	if (response->flags) {
		if (response->flags->IndexOf("\\Seen", 0) >= 0)
			flags |= 1;
		if (response->flags->IndexOf("\\Answered", 0) >= 0)
			flags |= 2;
		if (response->flags->IndexOf("\\Flagged", 0) >= 0)
			flags |= 0x40;
	}

	InitBodyState();
	IbisAutoPtr<BufferedInputStream> bsStream(new BufferedInputStream(
		new ByteArrayInputStream(response->body->GetString(), 0,
					 response->body->GetLength(), false),
		0, true));
	IbisAutoPtr<ImapBodyStructureTokenizer> tokenizer(
		new ImapBodyStructureTokenizer(bsStream.Get()));
	m_plainIndex = -1;
	m_htmlIndex = -1;
	m_parts = tokenizer->ReadBodyStructure(&m_plainIndex, &m_htmlIndex);
	if (!m_parts)
		return static_cast<int>(0x80106A13u);

	int bodyPartIndex = (m_htmlIndex >= 0) ? m_htmlIndex : m_plainIndex;
	unsigned int bodyKind = (m_htmlIndex >= 0) ? 1u : 0u;
	if (bodyPartIndex >= 0) {
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		IbisAutoPtr<ImapFetchInputStream> stream(FetchPartBody(bodyPartIndex, &err));
		if (err < 0) {
			m_lastError = err;
			return err;
		}
		err = SaveMessageAndParts(db, headers.Get(), flags);
		if (err < 0) {
			m_lastError = err;
			return err;
		}
		err = DownloadBodyPart(stream.Get(), db, bodyKind, bodyPartIndex);
		if (err < 0) {
			m_lastError = err;
			return err;
		}
		if (bodyKind == 0) {
			for (int i = 0; i < m_extraTextIndices->GetCount(); ++i) {
				int extraIdx = m_extraTextIndices->GetAt(i)->value;
				IbisAutoPtr<ImapFetchInputStream> extraStream(
					FetchPartBody(extraIdx, &err));
				if (err < 0) {
					m_lastError = err;
					return err;
				}
				err = DownloadBodyPart(extraStream.Get(), db, bodyKind, extraIdx);
				if (err < 0) {
					m_lastError = err;
					return err;
				}
			}
		}
	} else {
		err = SaveMessageAndParts(db, headers.Get(), flags);
		if (err < 0) {
			m_lastError = err;
			return err;
		}
	}

	if (outStats) {
		if (m_htmlIndex < 0)
			outStats[0] = 1;
		else
			outStats[1] = 1;
		if (m_attachmentCount > 0)
			outStats[2] = 1;
	}
	ClearBodyState();
	return 0;
}

int IMAPMailDownloadManager::UpdateMessageFlag(SqliteDatabase *db, int flag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlUpdateMessageFlagByUid);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":Flag", flag);
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindText(":MessageUID", m_messageUid->GetString());
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0) {
		m_lastError = ret;
		return ret;
	}
	return 0;
}

int IMAPMailDownloadManager::MergeServerFlags(int serverFlags, int localFlags,
					      unsigned int *outFlags)
{
	if (localFlags == serverFlags)
		return 0;
	int changed = 0;
	int diff = serverFlags ^ localFlags;
	if (diff & 1) {
		*outFlags = (serverFlags & 1) ? (*outFlags | 1u) : (*outFlags & ~1u);
		changed = 1;
	}
	if (diff & 2) {
		*outFlags = (serverFlags & 2) ? (*outFlags | 2u) : (*outFlags & ~2u);
		changed = 1;
	}
	if (diff & 0x40) {
		*outFlags = (serverFlags & 0x40) ? (*outFlags | 0x40u) : (*outFlags & ~0x40u);
		changed = 1;
	}
	return changed;
}

int IMAPMailDownloadManager::FindMessageFlagsByUid(SqliteDatabase *db, const StringBase *uid,
						   int *outStatus)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectMessageFlagByUid);
	if (ret < 0) {
		*outStatus = ret;
		db->Unlock();
		return -1;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindText(":MessageUID", uid->GetString());
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		*outStatus = ret;
		return -1;
	}
	if (!rs) {
		stmt->Close();
		db->Unlock();
		*outStatus = static_cast<int>(0x80106A04u);
		return -1;
	}
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> flag(rs->GetInt(0, &ret));
		IbisAutoPtr<IbisInteger> msgId(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			*outStatus = ret;
			return -1;
		}
		m_statusCode = msgId->value;
		stmt->Close();
		db->Unlock();
		*outStatus = 1;
		return flag->value;
	}
	stmt->Close();

	IbisAutoPtr<SqlitePreparedStatement> taskStmt;
	ret = db->PrepareStatement(taskStmt.GetAddress(), SqlQuery::SelectTaskParamsByUid());
	if (ret < 0) {
		*outStatus = ret;
		db->Unlock();
		return -1;
	}
	taskStmt->BindInt(":AccountID", m_accountId);
	taskStmt->BindInt(":FolderID", m_folderId);
	taskStmt->BindText(":MessageUID", uid->GetString());
	IbisAutoPtr<SqliteResultSet> taskRs;
	ret = taskStmt->ExecuteQuery(taskRs.GetAddress());
	if (ret != 0) {
		taskStmt->Close();
		db->Unlock();
		*outStatus = ret;
		return -1;
	}
	if (!taskRs) {
		taskStmt->Close();
		db->Unlock();
		*outStatus = static_cast<int>(0x80106A04u);
		return -1;
	}
	if (taskRs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> taskFlags(taskRs->GetInt(0, &ret));
		IbisAutoPtr<IbisInteger> taskMessageId(taskRs->GetInt(1, &ret));
		if (ret != 0) {
			taskStmt->Close();
			db->Unlock();
			*outStatus = ret;
			return -1;
		}
		m_statusCode = taskMessageId->value;
		taskStmt->Close();
		db->Unlock();
		*outStatus = 2;
		return taskFlags->value;
	}
	taskStmt->Close();
	db->Unlock();
	*outStatus = ret < 0 ? ret : 0;
	return ret < 0 ? -1 : 0;
}

int IMAPMailDownloadManager::CheckAndUpdateFlags(SqliteDatabase *db, ImapFetchResponse *response)
{
	if (m_messageUid) {
		delete m_messageUid;
		m_messageUid = NULL;
	}
	m_messageUid = new StringBase(response->uid);

	int status = 0;
	int localFlags = FindMessageFlagsByUid(db, m_messageUid, &status);
	if (status < 0) {
		m_lastError = status;
		return status;
	}
	if (status == 0)
		return 0;

	int serverFlags = 0;
	if (response->flags) {
		if (response->flags->IndexOf("\\Seen", 0) >= 0)
			serverFlags |= 1;
		if (response->flags->IndexOf("\\Answered", 0) >= 0)
			serverFlags |= 2;
		if (response->flags->IndexOf("\\Flagged", 0) >= 0)
			serverFlags |= 0x40;
	}

	unsigned int updatedFlags = static_cast<unsigned int>(localFlags);
	if (status != 2 && MergeServerFlags(serverFlags, localFlags, &updatedFlags)) {
		if (!db->BeginTransaction())
			return db->GetLastError();
		int ret = UpdateMessageFlag(db, static_cast<int>(updatedFlags));
		if (ret < 0) {
			db->RollbackTransaction();
			m_lastError = ret;
			return ret;
		}
		if (!db->CommitTransaction()) {
			m_lastError = db->GetLastError();
			db->RollbackTransaction();
			return m_lastError;
		}
		return 1;
	}
	return 2;
}

ImapFetchResponse *IMAPMailDownloadManager::FetchSingleResponse(const char *items)
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (!m_mailbox)
		m_mailbox = new StringBase();
	int err = 0;
	IbisAutoPtr<ImapFetchInputStream> stream;
	if (m_messageUid && m_messageUid->GetLength() > 0) {
		stream.Reset(m_receiveManager->UidFetch(m_accountId, m_mailbox->GetString(),
							m_messageUid->GetString(), items, &err));
	} else {
		char seqBuf[16];
		sceClibSnprintf(seqBuf, sizeof(seqBuf), "%d", m_messageId);
		stream.Reset(m_receiveManager->Fetch(m_accountId, m_mailbox->GetString(),
						     seqBuf, items, &err));
	}
	if (err != 0) {
		m_lastError = err;
		m_serverMessage = new StringBase(m_receiveManager->GetServerMessage());
		return NULL;
	}
	if (!stream) {
		m_lastError = static_cast<int>(0x80106A04u);
		return NULL;
	}
	ImapFetchResponse *response = stream->ReadFetchResponse(&err);
	stream->Close();
	if (err != 0) {
		m_lastError = err;
		m_serverMessage = new StringBase(m_receiveManager->GetServerMessage());
		delete response;
		return NULL;
	}
	return response;
}

int IMAPMailDownloadManager::ReceiveMessage(SqliteDatabase *db, int *outStats)
{
	if (!m_receiveManager || m_messageId <= 0 || !db)
		return static_cast<int>(0x80106A04u);
	IbisAutoPtr<ImapFetchResponse> response(
		FetchSingleResponse("UID FLAGS RFC822.HEADER BODYSTRUCTURE"));
	if (!response)
		return m_lastError;
	int ret = CheckAndUpdateFlags(db, response.Get());
	if (ret == 0) {
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		ret = ProcessFetchResponse(db, response.Get(), outStats);
	}
	return ret;
}

ImapFetchInputStream *IMAPMailDownloadManager::FetchRangeStream(const char *items,
								int startSeq, int endSeq)
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (!m_mailbox)
		m_mailbox = new StringBase();
	char rangeBuf[32];
	sceClibSnprintf(rangeBuf, sizeof(rangeBuf), "%d:%d", startSeq, endSeq);
	int err = 0;
	ImapFetchInputStream *stream = NULL;
	if (m_messageUid && m_messageUid->GetLength() > 0)
		stream = m_receiveManager->UidFetch(m_accountId, m_mailbox->GetString(),
						    rangeBuf, items, &err);
	else
		stream = m_receiveManager->Fetch(m_accountId, m_mailbox->GetString(),
						 rangeBuf, items, &err);
	if (err != 0) {
		m_lastError = err;
		m_serverMessage = new StringBase(m_receiveManager->GetServerMessage());
		delete stream;
		return NULL;
	}
	if (!stream) {
		m_lastError = static_cast<int>(0x80106A04u);
		return NULL;
	}
	return stream;
}

ImapFetchInputStream *IMAPMailDownloadManager::FetchRange(SqliteDatabase *db,
							  int startSeq, int endSeq, int *outError)
{
	if (!m_receiveManager || m_messageId != -1 || !db) {
		*outError = static_cast<int>(0x80106A04u);
		return NULL;
	}
	m_lastError = 0;
	ImapFetchInputStream *stream = FetchRangeStream("UID FLAGS RFC822.HEADER BODYSTRUCTURE",
							startSeq, endSeq);
	int err = m_lastError;
	if (!stream) {
		*outError = err;
		return NULL;
	}
	*outError = 0;
	return stream;
}

int IMAPMailDownloadManager::ReceiveMessageBody(SqliteDatabase *)
{
	return -1;
}

ImapFetchResponse *IMAPMailDownloadManager::ReadNextFetchResponse(ImapFetchInputStream *stream,
								  int *outError)
{
	ImapFetchResponse *response = stream->ReadFetchResponse(outError);
	if (*outError != 0) {
		m_serverMessage = new StringBase(m_receiveManager->GetServerMessage());
		m_lastError = *outError;
		stream->Close();
		delete response;
		return NULL;
	}
	return response;
}

int IMAPMailDownloadManager::DownloadPartSection(const char *section, const char *path,
						 const char *encoding, int *downloadedFlag,
						 int accountId, unsigned int partType,
						 bool detectCharset, const char **outCharset)
{
	IbisAutoPtr<StringBase> preview;
	{
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		int error = 0;
		char items[32];
		sceClibSnprintf(items, sizeof(items), "BODY.PEEK[%s]", section);
		MailReceiveManager *manager = g_env.m_receiveManager;
		const char *mailbox = m_mailbox->GetString();
		const char *uid = m_messageUid->GetString();
		IbisAutoPtr<ImapFetchInputStream> stream(
			manager->UidFetch(accountId, mailbox, uid, items, &error));
		if (error != 0)
			return error;
		if (!stream)
			return static_cast<int>(0x80106A04u);
		IbisAutoPtr<StringBase> result(WriteFetchBody(stream.Get(), path, encoding,
							      downloadedFlag, accountId,
							      detectCharset, preview.GetAddress()));
		if (!result)
			return m_lastError;
	}
	if (detectCharset && outCharset && partType <= 1) {
		const char *charset = DetectCharset(preview.Get());
		if (charset)
			*outCharset = charset;
	}
	return 0;
}

int IMAPMailDownloadManager::DownloadPartSections(const char *section, const char *path,
						  const char *encoding, int *downloadedFlag,
						  int accountId, unsigned int partType,
						  bool detectCharset, const char **outCharset,
						  IbisPointerVector<StringBase> *sections)
{
	int error = DownloadPartSection(section, path, encoding, downloadedFlag, accountId,
					partType, detectCharset, outCharset);
	if (error == 0 && partType == 0 && sections) {
		for (int i = 0; i < sections->GetCount(); ++i) {
			error = DownloadPartSection(sections->GetAt(i)->GetString(), path, encoding,
						    downloadedFlag, accountId, 0, false, NULL);
			if (error != 0)
				break;
		}
	}
	return error;
}
