#include "POPMailDownloadManager.h"
#include "MailReceiveManager.h"
#include "MimeHeaderParser.h"
#include "Pop3Protocol.h"
#include "../IbisMailEngine/PRXMain.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Base64Decoder.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/BufferedOutputStream.h"
#include "../Utility/ByteArrayInputStream.h"
#include "../Utility/CharsetConverter.h"
#include "../Utility/Date.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/FileInputStream.h"
#include "../Utility/FileOutputStream.h"
#include "../Utility/Integer.h"
#include "../Utility/MessageDigest.h"
#include "../Utility/Mutex.h"
#include "../Utility/QuotedPrintableDecoder.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
extern "C" {
#include <libkernel/libkernel.h>
}

static int s_pop3DotState = 0;
static int s_pop3LfState = 0;

POPMailDownloadManager::POPMailDownloadManager(MailReceiveManager *receiveManager)
	: ReceiveClientBase()
	, m_plainFilePath()
	, m_plainCharset()
{
	m_receiveManager = receiveManager;
	m_type = 102;
	m_hasAttachment = false;
	m_hasHtml = false;
	m_hasPlain = false;
	m_truncated = false;
	m_partCounter = 0;
	m_plainPartIndex = 0;
	m_htmlPartIndex = 0;
	m_attachmentCount = 0;
	m_sentDate = NULL;
	m_origSubject = NULL;
	m_origFrom = NULL;
	m_origTo = NULL;
	m_origCc = NULL;
	m_origBcc = NULL;
	m_origReplyTo = NULL;
	m_plainFilePath.Clear();
	m_plainCharset.Clear();
	m_plainPartId = -1;
}

POPMailDownloadManager::~POPMailDownloadManager()
{
	m_receiveManager = NULL;
	if (m_sentDate) {
		delete m_sentDate;
		m_sentDate = NULL;
	}
	if (m_origSubject) {
		delete m_origSubject;
		m_origSubject = NULL;
	}
	if (m_origFrom) {
		delete m_origFrom;
		m_origFrom = NULL;
	}
	if (m_origTo) {
		delete m_origTo;
		m_origTo = NULL;
	}
	if (m_origCc) {
		delete m_origCc;
		m_origCc = NULL;
	}
	if (m_origBcc) {
		delete m_origBcc;
		m_origBcc = NULL;
	}
	if (m_origReplyTo) {
		delete m_origReplyTo;
		m_origReplyTo = NULL;
	}
}

int POPMailDownloadManager::UpdateUnreadCounts(SqliteDatabase *db)
{
	IbisAutoPtr<SqlitePreparedStatement> folderStmt;
	int ret = db->PrepareStatement(folderStmt.GetAddress(), SqlQuery::UpdateFolderUnreadCount(2));
	if (ret < 0)
		return ret;
	folderStmt->BindInt(":AccountID", m_accountId);
	folderStmt->BindInt(":FolderID", m_folderId);
	ret = folderStmt->ExecuteUpdate();
	folderStmt->Close();
	if (ret < 0)
		return ret;

	IbisAutoPtr<SqlitePreparedStatement> acctStmt;
	ret = db->PrepareStatement(acctStmt.GetAddress(), SqlQuery::UpdateAccountUnreadCount(2));
	if (ret < 0)
		return ret;
	acctStmt->BindInt(":AccountID", m_accountId);
	ret = acctStmt->ExecuteUpdate();
	acctStmt->Close();
	return ret;
}

int POPMailDownloadManager::InsertReceivedUid(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlInsertReceivedUid);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindText(":MessageUID", m_messageUid->GetString());
	stmt->BindInt(":MessageID", m_statusCode);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	if (ret < 0) {
		if (ret == static_cast<int>(0x8001001Cu) || ret == static_cast<int>(0x80106A6Cu))
			m_cancelled = true;
		db->Unlock();
		return ret;
	}
	stmt.Reset(NULL);
	db->Unlock();
	return ret;
}

int POPMailDownloadManager::UpdateMessagePreview(SqliteDatabase *db, const StringBase *previewBody,
						 const StringBase *subject, const StringBase *from,
						 const StringBase *to, const StringBase *cc,
						 const StringBase *bcc, const StringBase *replyTo)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlUpdateMessageListPreview);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":PreviewBody", previewBody ? previewBody->GetString() : "");
	stmt->BindText(":Subject", subject ? subject->GetString() : "");
	stmt->BindText(":From", from ? from->GetString() : "");
	stmt->BindText(":To", to ? to->GetString() : "");
	stmt->BindText(":Cc", cc ? cc->GetString() : "");
	stmt->BindText(":Bcc", bcc ? bcc->GetString() : "");
	stmt->BindText(":ReplyTo", bcc ? replyTo->GetString() : "");
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_statusCode);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	if (ret < 0) {
		if (ret == static_cast<int>(0x8001001Cu) || ret == static_cast<int>(0x80106A6Cu))
			m_cancelled = true;
		db->Unlock();
		return ret;
	}
	stmt.Reset(NULL);
	db->Unlock();
	return ret;
}

int POPMailDownloadManager::SelectFirstTextPart(SqliteDatabase *db, int *outPartIndex,
						StringBase **outFilePath, StringBase **outCharset)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectTextParts);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_statusCode);
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (!rs) {
		stmt->Close();
		db->Unlock();
		return static_cast<int>(0x80106A04u);
	}
	ret = 0;
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> idx(rs->GetInt(0, &ret));
		*outFilePath = rs->GetString(1, &ret);
		*outCharset = rs->GetString(2, &ret);
		if (idx)
			*outPartIndex = idx->value;
	}
	stmt->Close();
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	db->Unlock();
	return 0;
}

int POPMailDownloadManager::FinalizeMessagePreview(SqliteDatabase *db)
{
	int partIndex = -1;
	IbisAutoPtr<StringBase> filePath;
	IbisAutoPtr<StringBase> charset;
	if (!db->BeginTransaction())
		return db->GetLastError();

	int ret = SelectFirstTextPart(db, &partIndex, filePath.GetAddress(), charset.GetAddress());
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}

	IbisAutoPtr<StringBase> decSubject(DecodeHeaderString(m_origSubject));
	IbisAutoPtr<StringBase> decFrom(DecodeHeaderString(m_origFrom));
	IbisAutoPtr<StringBase> decTo(DecodeHeaderString(m_origTo));
	IbisAutoPtr<StringBase> decCc(DecodeHeaderString(m_origCc));
	IbisAutoPtr<StringBase> decBcc(DecodeHeaderString(m_origBcc));
	IbisAutoPtr<StringBase> decReplyTo(DecodeHeaderString(m_origReplyTo));

	if (m_statusText) {
		delete m_statusText;
		m_statusText = NULL;
	}
	switch (m_targetType) {
	case 0:
	case 1:
		m_statusText = new StringBase(m_sentDate);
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

	ret = UpdateMessagePreview(db, NULL, decSubject.Get(), decFrom.Get(), decTo.Get(),
				   decCc.Get(), decBcc.Get(), decReplyTo.Get());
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

int POPMailDownloadManager::PopFinishedMimeParts(IbisPointerVector<Pop3MimePartContext> *stack,
						 int popCount)
{
	int count = stack->GetCount();
	int removed = 0;
	for (int i = count - 1; i >= 0 && removed < popCount; --i) {
		stack->DeleteRange(i, i + 1);
		++removed;
	}
	return stack->GetCount();
}

int POPMailDownloadManager::InsertMessagePart(SqliteDatabase *db, int partIndex, int partType,
					      const StringBase *mimeType,
					      const StringBase *charset,
					      const StringBase *encoding,
					      const StringBase *fileName,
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
	stmt->BindText(":Section", "");
	stmt->BindText(":FilePath", filePath);
	stmt->BindInt(":DownloadedFlag", downloadedFlag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	if (ret < 0) {
		if (ret == static_cast<int>(0x8001001Cu) || ret == static_cast<int>(0x80106A6Cu))
			m_cancelled = true;
		db->Unlock();
		return ret;
	}
	stmt.Reset(NULL);
	db->Unlock();
	return 0;
}

int POPMailDownloadManager::DeleteMessagePart(SqliteDatabase *db, int partIndex)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteMessagePart(6));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindInt(":MessageID", m_statusCode);
	stmt->BindInt(":PartIndex", partIndex);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	db->Unlock();
	return 0;
}

int POPMailDownloadManager::SaveMimePartBody(char **buf, int *bufLen,
					     IbisPointerVector<Pop3MimePartContext> *stack,
					     Pop3MimePartContext *ctx, SqliteDatabase *db,
					     bool isUpdate, bool isEof)
{
	const char *data = *buf;
	int len = *bufLen;
	int endPos = -1;
	bool foundBoundary = false;

	if (ctx->boundary && ctx->boundary->GetLength() > 0) {
		endPos = ProtocolBase::FindBytes(data, len, ctx->boundary->GetString(),
						 ctx->boundary->GetLength());
		if (endPos >= 0)
			foundBoundary = true;
	}
	if (endPos < 0) {
		endPos = ProtocolBase::FindBytes(data, len, "\r\n.\r\n", 5);
		if (endPos >= 0)
			foundBoundary = true;
	}
	if (endPos < 0) {
		if (!isEof)
			return 1;
		endPos = len;
		foundBoundary = true;
	}

	int writeLen = endPos;
	if (!ctx->filePath) {
		++m_partCounter;
		ctx->partNumber = m_partCounter;
		ctx->filePath = BuildPartFilePath(ctx->partNumber);
		IbisAutoPtr<IbisFile> existing(new IbisFile(ctx->filePath->GetString(), false));
		if (existing->Exists())
			existing->Delete();

		if (ctx->partType == 0 && m_plainPartId < 0) {
			m_plainPartId = ctx->partNumber;
			m_plainFilePath.Clear();
			m_plainFilePath.Append(ctx->filePath);
			if (ctx->charset) {
				m_plainCharset.Clear();
				m_plainCharset.Append(ctx->charset);
			}
			m_hasPlain = true;
		} else if (ctx->partType == 1) {
			m_hasHtml = true;
		} else if (ctx->partType == 2) {
			if (ctx->dispParams && ctx->dispParams->GetCount() > 0) {
				IbisAutoPtr<StringBase> fnKey(new StringBase("FILENAME", -1));
				IbisAutoPtr<StringBase> rawFn(GetParameterFileName(fnKey.Get(), ctx->dispParams));
				if (rawFn && rawFn->GetLength() > 0 && rawFn->IndexOf("=?", 0) >= 0)
					ctx->fileName = DecodeHeaderString(rawFn.Get());
				else if (rawFn && rawFn->GetLength() > 0)
					ctx->fileName = rawFn.Release();
			}
			if (!ctx->fileName && ctx->mimeType &&
			    email_strcasecmp(ctx->mimeType->GetString(), "TEXT/PLAIN") == 0) {
				IbisAutoPtr<StringBase> mergedCs(new StringBase());
				bool matched = false;
				MergeCharset(&m_plainCharset, ctx->charset, mergedCs.Get(), &matched);
				if (matched) {
					m_plainCharset.Clear();
					m_plainCharset.Append(mergedCs->GetString(), -1);
					ctx->partType = 3;
					delete ctx->filePath;
					ctx->filePath = new StringBase(&m_plainFilePath);
				}
			}
			if (ctx->partType == 2) {
				++m_attachmentCount;
				m_hasAttachment = true;
			}
		}

		if (!db->BeginTransaction())
			return db->GetLastError();
		if (isUpdate) {
			int dret = DeleteMessagePart(db, ctx->partNumber);
			if (dret < 0) {
				db->RollbackTransaction();
				return dret;
			}
		}
		StringBase *enc = ctx->headers->Get("CONTENT-TRANSFER-ENCODING");
		StringBase *cid = ctx->headers->Get("CONTENT-ID");
		int iret = InsertMessagePart(db, ctx->partNumber, ctx->partType, ctx->mimeType,
					     ctx->charset, enc, ctx->fileName, cid,
					     ctx->filePath->GetString(), 0);
		if (iret < 0) {
			db->RollbackTransaction();
			return iret;
		}
		if (!db->CommitTransaction()) {
			int err = db->GetLastError();
			db->RollbackTransaction();
			return err;
		}
	}

	if (writeLen > 0) {
		StringBase *enc = ctx->headers->Get("CONTENT-TRANSFER-ENCODING");
		IbisAutoPtr<StringBase> upperEnc(enc ? enc->ToUpperCase() : new StringBase());
		bool isBase64 = upperEnc->Equals("BASE64", -1);
		bool isQp = !isBase64 && upperEnc->Equals("QUOTED-PRINTABLE", -1);

		IbisAutoPtr<IbisPushbackInputStream> rawIn(
			new ByteArrayLineInputStream(data, writeLen));
		IbisAutoPtr<IbisInputStream> decIn;
		if (isBase64) {
			IbisAutoPtr<Base64Decoder> dec(new Base64Decoder(rawIn.Get()));
			decIn.Reset(dec->GetInputStream());
		} else if (isQp) {
			IbisAutoPtr<QuotedPrintableDecoder> dec(new QuotedPrintableDecoder(rawIn.Get()));
			decIn.Reset(dec->GetInputStream(false));
		} else {
			decIn.Reset(rawIn.Release());
		}

		IbisFile *outFile = new IbisFile(ctx->filePath->GetString(), false);
		SceUInt32 existingSize = static_cast<SceUInt32>(outFile->GetTotalSize());
		IbisAutoPtr<BufferedOutputStream> out(
			new BufferedOutputStream(new FileOutputStream(outFile, true), true));

		char *chunk = new char[0x8000];
		int totalWritten = 0;
		int writeErr = 0;
		bool truncated = false;
		for (;;) {
			int n = decIn->Read(chunk, 0, 0x8000);
			if (n <= 0)
				break;
			if (truncated)
				continue;
			int avail = static_cast<int>(g_env.m_maxCacheSize - existingSize -
						     static_cast<SceUInt32>(totalWritten));
			if (n > avail) {
				truncated = true;
				n = avail;
			}
			if (n <= 0)
				continue;
			int w = out->Write(chunk, 0, n);
			if (w < 0) {
				writeErr = w;
				break;
			}
			totalWritten += w;
		}
		delete[] chunk;
		out->Close();
		if (writeErr < 0) {
			if (writeErr == static_cast<int>(0x8001001Cu) ||
			    writeErr == static_cast<int>(0x80106A6Cu))
				m_cancelled = true;
			return writeErr;
		}
		ctx->downloadedFlag = truncated ? -1 : 1;

		if (foundBoundary && (ctx->partType == 0 || ctx->partType == 1) &&
		    CharsetConverter::GetCharsetId(ctx->charset) == 0) {
			IbisAutoPtr<IbisFile> readFile(new IbisFile(ctx->filePath->GetString(), false));
			IbisAutoPtr<BufferedInputStream> in(
				new BufferedInputStream(new FileInputStream(readFile.Get(), false), 0, true));
			char *previewBuf = new char[0x2000];
			email_memset(previewBuf, 0, 0x2000);
			int pn = in->Read(previewBuf, 0, 0x2000);
			if (pn > 0) {
				IbisAutoPtr<StringBase> previewStr(new StringBase(previewBuf, pn));
				const char *detected = DetectCharset(previewStr.Get());
				if (detected) {
					if (!db->BeginTransaction()) {
						delete[] previewBuf;
						return db->GetLastError();
					}
					int cret = UpdatePartCharset(db, m_accountId, m_statusCode,
								     ctx->partNumber, detected);
					if (cret < 0) {
						db->RollbackTransaction();
						delete[] previewBuf;
						return cret;
					}
					if (!db->CommitTransaction()) {
						int err = db->GetLastError();
						db->RollbackTransaction();
						delete[] previewBuf;
						return err;
					}
				}
			}
			delete[] previewBuf;
		}
	}

	int remaining = len - endPos;
	if (remaining > 0) {
		char *nextBuf = static_cast<char *>(emailMalloc(remaining));
		email_memcpy(nextBuf, data + endPos, remaining);
		emailFree(*buf);
		*buf = nextBuf;
		*bufLen = remaining;
	} else {
		emailFree(*buf);
		*buf = NULL;
		*bufLen = 0;
	}

	if (foundBoundary) {
		if (!db->BeginTransaction())
			return db->GetLastError();
		int uret = UpdatePartDownloadedFlag(db, ctx->partNumber, ctx->downloadedFlag);
		if (uret < 0) {
			db->RollbackTransaction();
			return uret;
		}
		if (!db->CommitTransaction()) {
			int err = db->GetLastError();
			db->RollbackTransaction();
			return err;
		}
		PopFinishedMimeParts(stack, 1);
		return 0;
	}
	return 1;
}

int POPMailDownloadManager::ReadToBoundary(char **buf, int *bufLen,
					   IbisPointerVector<Pop3MimePartContext> *stack,
					   Pop3MimePartContext *ctx)
{
	const char *data = *buf;
	int len = *bufLen;
	if (!ctx->boundary)
		return 1;

	IbisAutoPtr<StringBase> closeBound(new StringBase(ctx->boundary->GetString(), -1));
	closeBound->Append("--\r\n", -1);
	int closePos = ProtocolBase::FindBytes(data, len, closeBound->GetString(),
					       closeBound->GetLength());
	int openPos = ProtocolBase::FindBytes(data, len, ctx->boundary->GetString(),
					      ctx->boundary->GetLength());

	int pos = -1;
	int skip = 0;
	bool isClose = false;
	if (closePos >= 0 && (openPos < 0 || closePos <= openPos)) {
		pos = closePos;
		skip = closeBound->GetLength();
		isClose = true;
	} else if (openPos >= 0) {
		pos = openPos;
		skip = ctx->boundary->GetLength();
		if (pos + skip + 2 <= len && data[pos + skip] == '\r' && data[pos + skip + 1] == '\n')
			skip += 2;
	} else {
		int eofPos = ProtocolBase::FindBytes(data, len, "\r\n.\r\n", 5);
		if (eofPos >= 0) {
			PopFinishedMimeParts(stack, stack->GetCount());
			return 0;
		}
		return 1;
	}

	int newStart = pos + skip;
	int remaining = len - newStart;
	if (remaining > 0) {
		char *nextBuf = static_cast<char *>(emailMalloc(remaining));
		email_memcpy(nextBuf, data + newStart, remaining);
		emailFree(*buf);
		*buf = nextBuf;
		*bufLen = remaining;
	} else {
		emailFree(*buf);
		*buf = NULL;
		*bufLen = 0;
	}

	if (isClose) {
		PopFinishedMimeParts(stack, 1);
	} else {
		Pop3MimePartContext *child = new Pop3MimePartContext();
		child->boundary = new StringBase(ctx->boundary->GetString(), -1);
		child->isAlternative = ctx->isAlternative;
		stack->Add(child);
	}
	return 0;
}

int POPMailDownloadManager::UpdateMessage(SqliteDatabase *db, const StringBase *messageUid,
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
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlUpdateMessageList);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindInt(":MessageID", m_statusCode);
	stmt->BindText(":MessageUID", messageUid ? messageUid->GetString() : "");
	stmt->BindText(":MessageIDHeader", messageIdHeader ? messageIdHeader->GetString() : "");
	stmt->BindText(":From", "");
	stmt->BindText(":OriginalFrom", origFrom ? origFrom->GetString() : "");
	stmt->BindText(":To", "");
	stmt->BindText(":OriginalTo", origTo ? origTo->GetString() : "");
	stmt->BindText(":Cc", "");
	stmt->BindText(":OriginalCc", origCc ? origCc->GetString() : "");
	stmt->BindText(":Bcc", "");
	stmt->BindText(":OriginalBcc", origBcc ? origBcc->GetString() : "");
	stmt->BindText(":ReplyTo", "");
	stmt->BindText(":OriginalReplyTo", origReplyTo ? origReplyTo->GetString() : "");
	stmt->BindText(":InReplyTo", inReplyTo ? inReplyTo->GetString() : "");
	stmt->BindText(":References", references ? references->GetString() : "");
	stmt->BindText(":Subject", "");
	stmt->BindText(":OriginalSubject", origSubject ? origSubject->GetString() : "");
	stmt->BindText(":SentDate", sentDate ? sentDate->GetString() : "");
	stmt->BindText(":ReceiveDate", receiveDate ? receiveDate->GetString() : "");
	stmt->BindInt(":Priority", priority);
	stmt->BindText(":PreviewBody", previewBody ? previewBody->GetString() : "");
	stmt->BindInt(":AttachmentCount", attachmentCount);
	stmt->BindInt(":KeepFlagMask", flag);
	stmt->BindInt(":DownloadedFlag", downloadedFlag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	if (ret < 0) {
		if (ret == static_cast<int>(0x8001001Cu) || ret == static_cast<int>(0x80106A6Cu))
			m_cancelled = true;
		db->Unlock();
		return ret;
	}
	stmt.Reset(NULL);
	db->Unlock();
	return 0;
}

int POPMailDownloadManager::InsertMessage(SqliteDatabase *db, const StringBase *messageUid,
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
	stmt->BindText(":From", "");
	stmt->BindText(":OriginalFrom", origFrom ? origFrom->GetString() : "");
	stmt->BindText(":To", "");
	stmt->BindText(":OriginalTo", origTo ? origTo->GetString() : "");
	stmt->BindText(":Cc", "");
	stmt->BindText(":OriginalCc", origCc ? origCc->GetString() : "");
	stmt->BindText(":Bcc", "");
	stmt->BindText(":OriginalBcc", origBcc ? origBcc->GetString() : "");
	stmt->BindText(":ReplyTo", "");
	stmt->BindText(":OriginalReplyTo", origReplyTo ? origReplyTo->GetString() : "");
	stmt->BindText(":InReplyTo", inReplyTo ? inReplyTo->GetString() : "");
	stmt->BindText(":References", references ? references->GetString() : "");
	stmt->BindText(":Subject", "");
	stmt->BindText(":OriginalSubject", origSubject ? origSubject->GetString() : "");
	stmt->BindText(":SentDate", sentDate ? sentDate->GetString() : "");
	stmt->BindText(":ReceiveDate", receiveDate ? receiveDate->GetString() : "");
	stmt->BindInt(":Priority", priority);
	stmt->BindText(":PreviewBody", previewBody ? previewBody->GetString() : "");
	stmt->BindInt(":AttachmentCount", attachmentCount);
	stmt->BindInt(":Flag", flag);
	stmt->BindInt(":DownloadedFlag", downloadedFlag);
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

int POPMailDownloadManager::IsUidReceived(SqliteDatabase *db, int accountId, const StringBase *uid)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectReceivedUid);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindText(":MessageUID", uid->GetString());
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
	int found = 0;
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		found = 1;
	}
	stmt->Close();
	db->Unlock();
	return found;
}

int POPMailDownloadManager::CheckOrComputeFallbackUid(SqliteDatabase *db,
						      IbisHashtable<StringBase, StringBase> *headers)
{
	if (m_messageUid && m_messageUid->GetLength() > 0)
		return 0;

	IbisAutoPtr<StringBase> seed(new StringBase());
	StringBase *val;
	const IbisHashtable<StringBase, StringBase> *ch = headers;
	{ IbisAutoPtr<StringBase> k(new StringBase("MESSAGE-ID", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("FROM", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("TO", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("CC", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("BCC", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("REPLY-TO", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("IN-REPLY-TO", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("REFERENCES", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("SUBJECT", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("DATE", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("RECEIVED", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("X-PRIORITY", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }
	{ IbisAutoPtr<StringBase> k(new StringBase("X-MSMAIL-PRIORITY", -1)); if ((val = ch->Get(static_cast<const StringBase *>(k.Get()))) != NULL) seed->Append(val); }

	IbisMessageDigest *md5 = IbisMessageDigest::GetInstance("MD5");
	if (!md5)
		return static_cast<int>(0x80106A04u);

	md5->Update(seed->GetString(), 0, seed->GetLength());
	int digestLen = md5->GetDigestLength();
	char digestBuf[32];
	int ret = md5->Digest(digestBuf, 0, digestLen);
	if (ret != 0) {
		delete md5;
		return ret;
	}

	m_messageUid = new StringBase(digestBuf, digestLen);
	int found = IsUidReceived(db, m_accountId, m_messageUid);
	delete md5;
	return found;
}

int POPMailDownloadManager::ParsePartHeaders(char **buf, int *bufLen,
					     IbisPointerVector<Pop3MimePartContext> *stack,
					     Pop3MimePartContext *ctx, SqliteDatabase *db,
					     bool isUpdate)
{
	const char *data = *buf;
	int len = *bufLen;
	int headerEnd = ProtocolBase::FindBytes(data, len, "\r\n\r\n", 4);
	if (headerEnd < 0) {
		int eofPos = ProtocolBase::FindBytes(data, len, "\r\n.\r\n", 5);
		if (eofPos < 0)
			return 1;
		headerEnd = eofPos;
	}

	IbisAutoPtr<ByteArrayInputStream> in(new ByteArrayInputStream(data, 0, headerEnd + 2, false));
	IbisAutoPtr<MimeHeaderParser> parser(new MimeHeaderParser(in.Get()));
	int err = 0;
	ctx->headers = parser->ParseHeaders(&err);
	if (err < 0 || !ctx->headers)
		return err < 0 ? err : static_cast<int>(0x80106A13u);

	StringBase *ctVal = ctx->headers->Get("CONTENT-TYPE");
	bool isMultipart = false;
	if (ctVal) {
		IbisAutoPtr<MimeContentType> ct(MimeHeaderParser::ParseContentType(ctVal));
		if (ct->type) {
			IbisAutoPtr<StringBase> upperType(ct->type->ToUpperCase());
			ctx->mimeType = new StringBase(upperType->GetString(), -1);
			if (upperType->StartsWith("MULTIPART/", 0)) {
				isMultipart = true;
				if (email_strcasecmp(upperType->GetString(), "MULTIPART/ALTERNATIVE") == 0)
					ctx->isAlternative = true;
				if (ct->boundary) {
					delete ctx->boundary;
					ctx->boundary = new StringBase("--", -1);
					ctx->boundary->Append(ct->boundary);
				}
			} else if (email_strcasecmp(upperType->GetString(), "TEXT/PLAIN") == 0) {
				ctx->partType = (m_plainPartId < 0) ? 0 : 2;
			} else if (email_strcasecmp(upperType->GetString(), "TEXT/HTML") == 0) {
				ctx->partType = (!m_hasHtml) ? 1 : 2;
			} else {
				ctx->partType = 2;
			}
		}
		if (ct->charset) {
			ctx->charset = ct->charset;
			ct->charset = NULL;
		}
		if (ct->name) {
			ctx->fileName = ct->name;
			ct->name = NULL;
		}
	} else {
		ctx->mimeType = new StringBase("TEXT/PLAIN", -1);
		ctx->partType = (m_plainPartId < 0) ? 0 : 2;
	}

	StringBase *cdVal = ctx->headers->Get("CONTENT-DISPOSITION");
	if (cdVal) {
		IbisAutoPtr<MimeHeaderParams> cd(MimeHeaderParser::ParseHeaderParams(cdVal));
		ctx->dispParams = cd->params;
		cd->params = NULL;
	}

	if (stack->GetCount() == 1) {
		int uidCheck = CheckOrComputeFallbackUid(db, ctx->headers);
		if (uidCheck != 0)
			return uidCheck;

		IbisAutoPtr<IbisDate> now(new IbisDate());
		char recvBuf[20];
		sceClibSnprintf(recvBuf, sizeof(recvBuf), "%04d-%02d-%02d %02d:%02d:%02d",
				now->m_year, now->m_month, now->m_day, now->m_hour, now->m_minute, now->m_second);
		IbisAutoPtr<StringBase> receiveDate(new StringBase(recvBuf, -1));
		IbisAutoPtr<StringBase> sentDate(ParseSentDate(ctx->headers));
		if (!sentDate)
			sentDate.Reset(new StringBase(receiveDate.Get()));
		int priority = ParsePriority(ctx->headers);

		delete m_sentDate;
		m_sentDate = new StringBase(sentDate.Get());
		delete m_origSubject;
		m_origSubject = new StringBase(ctx->headers->Get("SUBJECT"));
		delete m_origFrom;
		m_origFrom = new StringBase(ctx->headers->Get("FROM"));
		delete m_origReplyTo;
		m_origReplyTo = new StringBase(ctx->headers->Get("REPLY-TO"));
		IbisAutoPtr<StringBase> rawTo(new StringBase(ctx->headers->Get("TO")));
		IbisAutoPtr<StringBase> rawCc(new StringBase(ctx->headers->Get("CC")));
		IbisAutoPtr<StringBase> rawBcc(new StringBase(ctx->headers->Get("BCC")));
		delete m_origTo;
		m_origTo = rawTo->SubstringByCount(',', 100);
		delete m_origCc;
		m_origCc = rawCc->SubstringByCount(',', 100);
		delete m_origBcc;
		m_origBcc = rawBcc->SubstringByCount(',', 100);

		if (!db->BeginTransaction())
			return db->GetLastError();

		int dbRet;
		if (isUpdate) {
			dbRet = UpdateMessage(db, m_messageUid,
					      ctx->headers->Get("MESSAGE-ID"),
					      m_origFrom, m_origTo, m_origCc, m_origBcc, m_origReplyTo,
					      ctx->headers->Get("IN-REPLY-TO"),
					      ctx->headers->Get("REFERENCES"),
					      m_origSubject, sentDate.Get(), receiveDate.Get(),
					      priority, NULL, 0, -1, 1);
		} else {
			dbRet = InsertMessage(db, m_messageUid,
					      ctx->headers->Get("MESSAGE-ID"),
					      m_origFrom, m_origTo, m_origCc, m_origBcc, m_origReplyTo,
					      ctx->headers->Get("IN-REPLY-TO"),
					      ctx->headers->Get("REFERENCES"),
					      m_origSubject, sentDate.Get(), receiveDate.Get(),
					      priority, NULL, 0, 0, 1);
		}
		if (dbRet < 0) {
			db->RollbackTransaction();
			return dbRet;
		}
		if (!db->CommitTransaction()) {
			dbRet = db->GetLastError();
			db->RollbackTransaction();
			return dbRet;
		}
		int dirRet = CreateMessageDirectory();
		if (dirRet < 0)
			return dirRet;
	}

	int newStart = headerEnd + 4;
	if (newStart > len)
		newStart = len;
	int remaining = len - newStart;
	if (remaining > 0) {
		char *nextBuf = static_cast<char *>(emailMalloc(remaining));
		email_memcpy(nextBuf, data + newStart, remaining);
		emailFree(*buf);
		*buf = nextBuf;
		*bufLen = remaining;
	} else {
		emailFree(*buf);
		*buf = NULL;
		*bufLen = 0;
	}

	ctx->state = isMultipart ? 2 : 3;
	return 0;
}

int POPMailDownloadManager::ParseMimeEntity(char **buf, int *bufLen,
					    IbisPointerVector<Pop3MimePartContext> *stack,
					    SqliteDatabase *db, bool isUpdate, bool isEof)
{
	int idx = stack->GetCount() - 1;
	while (idx >= 0) {
		Pop3MimePartContext *ctx = stack->GetAt(idx);
		int ret = 0;
		if (ctx->state == 1) {
			ret = ParsePartHeaders(buf, bufLen, stack, ctx, db, isUpdate);
			if (ret < 0 || ret == 1 || m_cancelled)
				return ret;
		}
		if (ctx->state == 2) {
			ret = ReadToBoundary(buf, bufLen, stack, ctx);
			if (ret < 0 || ret == 1)
				return ret;
			idx = stack->GetCount() - 1;
			continue;
		}
		if (ctx->state == 3) {
			ret = SaveMimePartBody(buf, bufLen, stack, ctx, db, isUpdate, isEof);
			if (ret < 0 || ret == 1 || m_cancelled)
				return ret;
			idx = stack->GetCount() - 1;
			continue;
		}
		--idx;
	}
	return 0;
}

int POPMailDownloadManager::UnstuffDotLines(char *dst, const char *src, int srcLen)
{
	if (!dst || !src || srcLen == 0)
		return 0;
	int outLen = 0;
	for (int i = 0; i < srcLen; ++i) {
		char ch = src[i];
		int dotState;
		if (s_pop3DotState == 0 && ch == '\n')
			dotState = 1;
		else if (s_pop3DotState == 1 && ch == '.')
			dotState = 2;
		else if (s_pop3DotState == 2 && ch == '.')
			dotState = 3;
		else
			dotState = 0;
		s_pop3DotState = dotState;

		int lfState;
		if (ch == '\r')
			lfState = 1;
		else if (s_pop3LfState == 1 && ch == '\n')
			lfState = 2;
		else if (s_pop3LfState != 1 && ch == '\n')
			lfState = 3;
		else
			lfState = 0;
		s_pop3LfState = lfState;

		if (dotState == 3) {
			s_pop3DotState = 0;
		} else if (lfState == 3) {
			s_pop3LfState = 0;
			dst[outLen++] = '\r';
			dst[outLen++] = '\n';
		} else {
			dst[outLen++] = ch;
		}
	}
	return outLen;
}

int POPMailDownloadManager::ReadPop3Chunk(ProtocolInputStream *stream, char **buf, int *bufLen)
{
	char raw[10240] = {0};
	int n = stream->Read(raw, 0, sizeof(raw));
	if (n == 0)
		return 0;
	char *grown = static_cast<char *>(emailRealloc(*buf, *bufLen + 2 * n));
	if (!grown) {
		if (*buf) {
			emailFree(*buf);
			*buf = NULL;
		}
		*bufLen = 0;
		return static_cast<int>(0x80106A04u);
	}
	*buf = grown;
	int more = (email_memcmp(raw + n - 5, "\r\n.\r\n", 5) == 0) ? 0 : 1;
	*bufLen += UnstuffDotLines(*buf + *bufLen, raw, n);
	return more;
}

int POPMailDownloadManager::GetReceivedUidCount(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectReceivedUidCount());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	ret = 0;
	stmt->BindInt(":AccountID", m_accountId);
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
		IbisAutoPtr<IbisInteger> cnt(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		m_receivedUidCount = cnt->value;
	} else {
		stmt->Close();
		db->Unlock();
		return static_cast<int>(0x80106A91u);
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

int POPMailDownloadManager::FetchAndCheckUid(SqliteDatabase *db, int msgNum)
{
	if (m_messageUid) {
		delete m_messageUid;
		m_messageUid = NULL;
	}
	int ret = 0;
	{
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		IbisAutoPtr<Pop3UidlInputStream> stream;
		ret = m_receiveManager->Pop3Uidl(m_accountId, msgNum, stream.GetAddress());
		if (ret == 0) {
			int num = 0;
			IbisAutoPtr<StringBase> uid;
			ret = stream->ReadUidl(&num, uid.GetAddress());
			stream->Close();
			if (ret == 0)
				m_messageUid = uid.Release();
		}
	}
	if (ret != 0)
		return 0;
	return IsUidReceived(db, m_accountId, m_messageUid);
}

int POPMailDownloadManager::ReceiveMessage(SqliteDatabase *db, int *outStats)
{
	if (!m_receiveManager || m_messageId <= 0)
		return static_cast<int>(0x80106A03u);
	if (!db) {
		m_lastError = static_cast<int>(0x80106A04u);
		return m_lastError;
	}

	m_hasAttachment = false;
	m_hasHtml = false;
	m_hasPlain = false;
	m_attachmentCount = 0;
	m_plainFilePath.Clear();
	m_plainCharset.Clear();
	m_plainPartId = -1;

	int ret = FetchAndCheckUid(db, m_messageId);
	if (ret < 0)
		return ret;
	if (ret == 1)
		return 1;

	if (m_checkUidLimit) {
		ret = GetReceivedUidCount(db);
		if (ret < 0)
			return ret;
		if (static_cast<int>(g_env.m_maxMessageCount) <= m_receivedUidCount)
			return 2;
	}

	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	IbisAutoPtr<ProtocolInputStream> stream;
	ret = m_receiveManager->Pop3Retr(m_accountId, m_messageId, stream.GetAddress());
	if (ret != 0) {
		m_lastError = ret;
		m_serverMessage = new StringBase(m_receiveManager->GetServerMessage());
		return ret;
	}

	char *buf = NULL;
	int bufLen = 0;
	IbisAutoPtr<IbisPointerVector<Pop3MimePartContext> > stack(
		new IbisPointerVector<Pop3MimePartContext>(false, true));
	stack->Add(new Pop3MimePartContext());

	bool eof = false;
	for (;;) {
		if (!eof) {
			int more = ReadPop3Chunk(stream.Get(), &buf, &bufLen);
			if (more < 0) {
				m_lastError = more;
				return more;
			}
			eof = (more == 0);
		}
		if (!buf) {
			m_lastError = static_cast<int>(0x80106A14u);
			return m_lastError;
		}
		ret = ParseMimeEntity(&buf, &bufLen, stack.Get(), db, false, eof);
		if (ret < 0) {
			if (buf)
				emailFree(buf);
			m_lastError = ret;
			return ret;
		}
		if (eof || stack->GetCount() == 0)
			break;
	}
	if (buf)
		emailFree(buf);
	stream->Close();

	ret = FinalizeMessagePreview(db);
	if (ret < 0)
		return ret;

	if (!db->BeginTransaction())
		return db->GetLastError();
	ret = InsertReceivedUid(db);
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}
	ret = UpdateUnreadCounts(db);
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}
	if (!db->CommitTransaction()) {
		ret = db->GetLastError();
		db->RollbackTransaction();
		return ret;
	}

	if (outStats) {
		if (m_hasHtml)
			outStats[1] = 1;
		else
			outStats[0] = 1;
		if (m_hasAttachment)
			outStats[2] = 1;
	}
	return 0;
}

int POPMailDownloadManager::ReceiveMessageBody(SqliteDatabase *db)
{
	if (!m_receiveManager || m_messageId <= 0 || !m_messageUid ||
	    m_messageUid->GetLength() == 0 || m_statusCode <= 0)
		return static_cast<int>(0x80106A03u);

	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	IbisAutoPtr<ProtocolInputStream> stream;
	int ret = m_receiveManager->Pop3Retr(m_accountId, m_messageId, stream.GetAddress());
	if (ret != 0) {
		m_lastError = ret;
		m_serverMessage = new StringBase(m_receiveManager->GetServerMessage());
		return ret;
	}
	if (!db) {
		m_lastError = static_cast<int>(0x80106A04u);
		return m_lastError;
	}

	char *buf = NULL;
	int bufLen = 0;
	IbisAutoPtr<IbisPointerVector<Pop3MimePartContext> > stack(
		new IbisPointerVector<Pop3MimePartContext>(false, true));
	stack->Add(new Pop3MimePartContext());

	bool eof = false;
	for (;;) {
		if (!eof) {
			int more = ReadPop3Chunk(stream.Get(), &buf, &bufLen);
			if (more < 0) {
				m_lastError = more;
				return more;
			}
			eof = (more == 0);
		}
		if (!buf) {
			m_lastError = static_cast<int>(0x80106A14u);
			return m_lastError;
		}
		ret = ParseMimeEntity(&buf, &bufLen, stack.Get(), db, true, eof);
		if (ret < 0) {
			if (buf)
				emailFree(buf);
			m_lastError = ret;
			return ret;
		}
		if (eof || stack->GetCount() == 0)
			break;
	}
	if (buf)
		emailFree(buf);
	stream->Close();
	return FinalizeMessagePreview(db);
}
