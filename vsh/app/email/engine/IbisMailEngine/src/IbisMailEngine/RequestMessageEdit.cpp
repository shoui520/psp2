#include "RequestMessageEdit.h"
#include "../Data/Account.h"
#include "../Data/Attachment.h"
#include "../Data/DraftMessage.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Base64Encoder.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/BufferedOutputStream.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/FileInputStream.h"
#include "../Utility/FileOutputStream.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/MessageDigest.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include "../Utility/System.h"
#include <libkernel/libkernel.h>

RequestMessageEdit::RequestMessageEdit(int sequenceId)
	: EventRequest(sequenceId, 1140, 1140)
{
	m_accountId = 0;
	m_messageId = 0;
	m_partIndexParam = 0;
	m_editType = 0;
	m_mimeTypeParam = NULL;
	m_fileNameParam = NULL;
	m_filePathParam = NULL;
	m_msgAccountId = 0;
	m_msgFolderId = 0;
	m_msgId = 0;
	m_msgUid = NULL;
	m_msgIdHeader = NULL;
	m_from = new StringBase("", -1);
	m_origFrom = new StringBase("", -1);
	m_to = new StringBase("", -1);
	m_origTo = new StringBase("", -1);
	m_cc = new StringBase("", -1);
	m_origCc = new StringBase("", -1);
	m_bcc = new StringBase("", -1);
	m_origBcc = new StringBase("", -1);
	m_replyTo = new StringBase("", -1);
	m_origReplyTo = new StringBase("", -1);
	m_inReplyTo = new StringBase("", -1);
	m_references = new StringBase("", -1);
	m_subject = new StringBase("", -1);
	m_origSubject = new StringBase("", -1);
	m_sentDate = new StringBase("", -1);
	m_receiveDate = new StringBase("", -1);
	m_priority = 0;
	m_previewBody = NULL;
	m_attachmentCount = 0;
	m_flag = 0;
	m_downloadedFlag = 0;
	m_messageSize = 0;
	m_statusFlag = 0;
	m_replyMessageId = 0;
	m_forwardMessageId = 0;
	m_partAccountId = 0;
	m_partFolderId = 0;
	m_partMessageId = 0;
	m_partIndex = 0;
	m_partType = 0;
	m_partOriginalHeader = NULL;
	m_partMimeType = NULL;
	m_partCharset = NULL;
	m_partEncoding = NULL;
	m_partFileName = NULL;
	m_partCid = NULL;
	m_partSection = NULL;
	m_partFilePath = NULL;
	m_partDownloadedFlag = 0;
	m_partStatusFlag = 0;
	m_signature = NULL;
	m_bccMe = 0;
	m_defaultAccountId = 0;
	m_template = NULL;
	m_accountName = new StringBase("", -1);
	m_accountAddress = new StringBase("", -1);
	m_accountFormatted = new StringBase("", -1);
	m_srcCharset = new StringBase();
	m_dstCharset = new StringBase();
	m_srcBodyPath = new StringBase();
	m_dstBodyPath = new StringBase();
	m_srcAttachmentPath = new StringBase();
	m_messageDir = NULL;
	m_partOutPath = NULL;
	m_tmplName = NULL;
	m_tmplAddress = NULL;
	m_tmplReserved = NULL;
	m_bodySrcCharset = new StringBase("", -1);
}

void RequestMessageEdit::ClearParameter()
{
	if (m_mimeTypeParam != NULL) { delete m_mimeTypeParam; m_mimeTypeParam = NULL; }
	if (m_fileNameParam != NULL) { delete m_fileNameParam; m_fileNameParam = NULL; }
	if (m_filePathParam != NULL) { delete m_filePathParam; m_filePathParam = NULL; }
	if (m_msgUid != NULL) { delete m_msgUid; m_msgUid = NULL; }
	if (m_msgIdHeader != NULL) { delete m_msgIdHeader; m_msgIdHeader = NULL; }
	if (m_from != NULL) { delete m_from; m_from = NULL; }
	if (m_origFrom != NULL) { delete m_origFrom; m_origFrom = NULL; }
	if (m_to != NULL) { delete m_to; m_to = NULL; }
	if (m_origTo != NULL) { delete m_origTo; m_origTo = NULL; }
	if (m_cc != NULL) { delete m_cc; m_cc = NULL; }
	if (m_origCc != NULL) { delete m_origCc; m_origCc = NULL; }
	if (m_bcc != NULL) { delete m_bcc; m_bcc = NULL; }
	if (m_origBcc != NULL) { delete m_origBcc; m_origBcc = NULL; }
	if (m_replyTo != NULL) { delete m_replyTo; m_replyTo = NULL; }
	if (m_origReplyTo != NULL) { delete m_origReplyTo; m_origReplyTo = NULL; }
	if (m_inReplyTo != NULL) { delete m_inReplyTo; m_inReplyTo = NULL; }
	if (m_references != NULL) { delete m_references; m_references = NULL; }
	if (m_subject != NULL) { delete m_subject; m_subject = NULL; }
	if (m_origSubject != NULL) { delete m_origSubject; m_origSubject = NULL; }
	if (m_sentDate != NULL) { delete m_sentDate; m_sentDate = NULL; }
	if (m_receiveDate != NULL) { delete m_receiveDate; m_receiveDate = NULL; }
	if (m_previewBody != NULL) { delete m_previewBody; m_previewBody = NULL; }
	if (m_partOriginalHeader != NULL) { delete m_partOriginalHeader; m_partOriginalHeader = NULL; }
	if (m_partMimeType != NULL) { delete m_partMimeType; m_partMimeType = NULL; }
	if (m_partCharset != NULL) { delete m_partCharset; m_partCharset = NULL; }
	if (m_partEncoding != NULL) { delete m_partEncoding; m_partEncoding = NULL; }
	if (m_partFileName != NULL) { delete m_partFileName; m_partFileName = NULL; }
	if (m_partCid != NULL) { delete m_partCid; m_partCid = NULL; }
	if (m_partSection != NULL) { delete m_partSection; m_partSection = NULL; }
	if (m_partFilePath != NULL) { delete m_partFilePath; m_partFilePath = NULL; }
	if (m_signature != NULL) { delete m_signature; m_signature = NULL; }
	if (m_template != NULL) { delete m_template; m_template = NULL; }
	if (m_accountName != NULL) { delete m_accountName; m_accountName = NULL; }
	if (m_accountAddress != NULL) { delete m_accountAddress; m_accountAddress = NULL; }
	if (m_accountFormatted != NULL) { delete m_accountFormatted; m_accountFormatted = NULL; }
	if (m_srcCharset != NULL) { delete m_srcCharset; m_srcCharset = NULL; }
	if (m_dstCharset != NULL) { delete m_dstCharset; m_dstCharset = NULL; }
	if (m_srcBodyPath != NULL) { delete m_srcBodyPath; m_srcBodyPath = NULL; }
	if (m_dstBodyPath != NULL) { delete m_dstBodyPath; m_dstBodyPath = NULL; }
	if (m_srcAttachmentPath != NULL) { delete m_srcAttachmentPath; m_srcAttachmentPath = NULL; }
	if (m_messageDir != NULL) { delete m_messageDir; m_messageDir = NULL; }
	if (m_partOutPath != NULL) { delete m_partOutPath; m_partOutPath = NULL; }
	if (m_tmplName != NULL) { delete m_tmplName; m_tmplName = NULL; }
	if (m_tmplAddress != NULL) { delete m_tmplAddress; m_tmplAddress = NULL; }
	if (m_tmplReserved != NULL) { delete m_tmplReserved; m_tmplReserved = NULL; }
	if (m_bodySrcCharset != NULL) { delete m_bodySrcCharset; m_bodySrcCharset = NULL; }
}

RequestMessageEdit::~RequestMessageEdit()
{
	ClearParameter();
}

int RequestMessageEdit::GetAccountList(SqliteDatabase *db,
				       IbisPointerVector<EmailAccount> *accounts)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(),
				       SqlQuery::SelectEnabledAccountAddresses());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	err = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	while (rs->Next(&err)) {
		IbisAutoPtr<IbisInteger> accId(rs->GetInt(2, &err));
		if (err != 0)
			break;
		if (accId->value != m_accountId)
			continue;
		IbisAutoPtr<StringBase> name(rs->GetString(0, &err));
		if (err != 0)
			break;
		IbisAutoPtr<StringBase> addr(rs->GetString(1, &err));
		if (err != 0)
			break;
		EmailAccount *acc = new EmailAccount();
		acc->SetName(new StringBase(name.Get()));
		acc->SetAddress(new StringBase(addr.Get()));
		accounts->Add(acc);
	}
	stmt->Close();
	db->Unlock();
	return err;
}

int RequestMessageEdit::UpdateMessagePartsDownloadedFlag(SqliteDatabase *db, int mode)
{
	(void)mode;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(),
				       SqlQuery::UpdateMessagePartsDownloadedFlag());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_partMessageId);
	stmt->BindInt(":DownloadedFlag", m_partDownloadedFlag);
	int upd = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return upd < 0 ? upd : 0;
}

int RequestMessageEdit::UpdateMessageDownloadedFlag(SqliteDatabase *db, int mode)
{
	(void)mode;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(),
				       SqlQuery::UpdateMessageDownloadedFlag());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_msgId);
	stmt->BindInt(":DownloadedFlag", m_downloadedFlag);
	int upd = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return upd < 0 ? upd : 0;
}

int RequestMessageEdit::UpdateMessageSize(SqliteDatabase *db, SceInt64 size, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessageSize(mode));
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_msgId);
	stmt->BindInt(":MessageSize", (int)size);
	int upd = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return upd < 0 ? upd : 0;
}

int RequestMessageEdit::FormatBody()
{
	if (m_tmplName != NULL) { delete m_tmplName; m_tmplName = NULL; }
	m_tmplName = new StringBase("", -1);
	if (m_tmplAddress != NULL) { delete m_tmplAddress; m_tmplAddress = NULL; }
	m_tmplAddress = new StringBase("", -1);
	bool charsetChanged = false;
	return FormatTemplateBody(m_template->GetString(), m_from->GetString(),
				  m_to->GetString(), m_cc->GetString(),
				  m_sentDate->GetString(), m_subject->GetString(),
				  m_tmplName->GetString(), m_tmplAddress->GetString(),
				  m_signature->GetString(), m_accountName->GetString(),
				  m_accountAddress->GetString(), "",
				  m_srcBodyPath->GetString(), m_srcCharset->GetString(),
				  m_dstBodyPath->GetString(), m_bodySrcCharset->GetString(),
				  &m_formattedBody, &charsetChanged);
}

int RequestMessageEdit::InsertMessagePart(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertMessagePart(mode));
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", m_partAccountId);
	stmt->BindInt(":FolderID", m_partFolderId);
	stmt->BindInt(":MessageID", m_partMessageId);
	stmt->BindInt(":PartIndex", m_partIndex);
	stmt->BindInt(":Type", m_partType);
	stmt->BindText(":OriginalHeader", m_partOriginalHeader->GetString());
	stmt->BindText(":MimeType", m_partMimeType->GetString());
	stmt->BindText(":Charset", m_partCharset->GetString());
	stmt->BindText(":Encoding", m_partEncoding->GetString());
	stmt->BindText(":FileName", m_partFileName->GetString());
	stmt->BindText(":CID", m_partCid->GetString());
	stmt->BindText(":Section", m_partSection->GetString());
	stmt->BindText(":FilePath", m_partFilePath->GetString());
	stmt->BindInt(":DownloadedFlag", m_partDownloadedFlag);
	stmt->BindInt(":StatusFlag", m_partStatusFlag);
	int upd = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return upd < 0 ? upd : 0;
}

void RequestMessageEdit::BuildPartFilePath()
{
	StringBase *path = new StringBase(m_messageDir);
	char buf[32];
	sceClibSnprintf(buf, sizeof(buf), "/%02d.Part.%d.dat", m_msgId % 100, m_partIndex);
	path->Append(buf, -1);
	delete m_partOutPath;
	m_partOutPath = path;
}

int RequestMessageEdit::PrepareMessageDir()
{
	char rel[256];
	sceClibSnprintf(rel, sizeof(rel), "message/%02d/%02d",
			(m_msgId / 10000) % 100, (m_msgId / 100) % 100);
	StringBase *dir = new StringBase(g_env.m_workDir);
	dir->Append(rel, -1);
	IbisFile *file = new IbisFile(dir->GetString(), false);
	int err = 0;
	if (!file->Exists() && !file->Mkdirs())
		err = file->GetLastError();
	delete m_messageDir;
	m_messageDir = dir;
	delete file;
	return err;
}

int RequestMessageEdit::CopyAttachmentFile()
{
	IbisFile *srcFile = new IbisFile(m_srcAttachmentPath->GetString(), true);
	BufferedInputStream *inStream =
		new BufferedInputStream(new FileInputStream(srcFile, false), 0, true);
	IbisFile *dstFile = new IbisFile(m_partFilePath->GetString(), false);
	dstFile->Delete();
	BufferedOutputStream *outStream =
		new BufferedOutputStream(new FileOutputStream(dstFile), true);

	char buf[4096];
	int ret = 0;
	while (true) {
		int n = inStream->Read(buf, 0, sizeof(buf));
		if (n <= 0)
			break;
		int off = 0;
		while (off < n) {
			int w = outStream->Write(buf, off, n - off);
			if (w == 0)
				break;
			if (w < 0) {
				outStream->Close();
				inStream->Close();
				delete outStream;
				delete inStream;
				delete srcFile;
				return w;
			}
			off += w;
		}
	}
	outStream->Close();
	inStream->Close();
	delete outStream;
	delete inStream;
	delete srcFile;
	return ret;
}

int RequestMessageEdit::GetMessagePart(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessagePartByIndex());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":PartIndex", m_partIndexParam);
	err = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (!rs->Next(&err)) {
		stmt->Close();
		db->Unlock();
		return -1;
	}
	do {
		IbisAutoPtr<IbisInteger> colAccountId(rs->GetInt(0, &err));
		if (err != 0) break;
		IbisAutoPtr<IbisInteger> colFolderId(rs->GetInt(1, &err));
		if (err != 0) break;
		IbisAutoPtr<IbisInteger> colMessageId(rs->GetInt(2, &err));
		if (err != 0) break;
		IbisAutoPtr<IbisInteger> colPartIndex(rs->GetInt(3, &err));
		if (err != 0) break;
		IbisAutoPtr<IbisInteger> colPartType(rs->GetInt(4, &err));
		if (err != 0) break;
		IbisAutoPtr<StringBase> colOrigHeader(rs->GetString(5, &err));
		if (err != 0) break;
		IbisAutoPtr<StringBase> colMimeType(rs->GetString(6, &err));
		if (err != 0) break;
		IbisAutoPtr<StringBase> colCharset(rs->GetString(7, &err));
		if (err != 0) break;
		IbisAutoPtr<StringBase> colEncoding(rs->GetString(8, &err));
		if (err != 0) break;
		IbisAutoPtr<StringBase> colFileName(rs->GetString(9, &err));
		if (err != 0) break;
		IbisAutoPtr<StringBase> colCid(rs->GetString(10, &err));
		if (err != 0) break;
		IbisAutoPtr<StringBase> colSection(rs->GetString(11, &err));
		if (err != 0) break;
		IbisAutoPtr<StringBase> colFilePath(rs->GetString(12, &err));
		if (err != 0) break;
		IbisAutoPtr<IbisInteger> colDlFlag(rs->GetInt(13, &err));
		if (err != 0) break;

		m_partAccountId = colAccountId->value;
		m_partFolderId = colFolderId->value;
		m_partMessageId = colMessageId->value;
		m_partIndex = colPartIndex->value;
		m_partType = colPartType->value;
		if (m_partOriginalHeader != NULL) {
			delete m_partOriginalHeader;
			m_partOriginalHeader = NULL;
		}
		m_partOriginalHeader = new StringBase(colOrigHeader->GetString(), -1);
		if (m_partMimeType != NULL) {
			delete m_partMimeType;
			m_partMimeType = NULL;
		}
		m_partMimeType = new StringBase(colMimeType->GetString(), -1);
		if (m_partCharset != NULL) {
			delete m_partCharset;
			m_partCharset = NULL;
		}
		m_partCharset = new StringBase(colCharset->GetString(), -1);
		if (m_partEncoding != NULL) {
			delete m_partEncoding;
			m_partEncoding = NULL;
		}
		m_partEncoding = new StringBase(colEncoding->GetString(), -1);
		if (m_partFileName != NULL) {
			delete m_partFileName;
			m_partFileName = NULL;
		}
		m_partFileName = new StringBase(colFileName->GetString(), -1);
		if (m_partCid != NULL) {
			delete m_partCid;
			m_partCid = NULL;
		}
		m_partCid = new StringBase(colCid->GetString(), -1);
		if (m_partSection != NULL) {
			delete m_partSection;
			m_partSection = NULL;
		}
		m_partSection = new StringBase(colSection->GetString(), -1);
		if (m_partFilePath != NULL) {
			delete m_partFilePath;
			m_partFilePath = NULL;
		}
		m_partFilePath = new StringBase(colFilePath->GetString(), -1);
		m_partDownloadedFlag = colDlFlag->value;
	} while (false);

	stmt->Close();
	db->Unlock();
	return err;
}

int RequestMessageEdit::InsertMessageList(SqliteDatabase *db, int mode)
{
	(void)mode;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertDraftMessageList());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	m_sentDate->Clear();
	StringBase *nowDate = GetCurrentDateString();
	m_sentDate->Append(nowDate);
	m_receiveDate->Clear();
	m_receiveDate->Append(m_sentDate);

	stmt->BindInt(":AccountID", m_msgAccountId);
	stmt->BindInt(":FolderID", m_msgFolderId);
	stmt->BindText(":MessageUID", m_msgUid->GetString());
	stmt->BindText(":MessageIDHeader", m_msgIdHeader->GetString());
	stmt->BindText(":From", m_from->GetString());
	stmt->BindText(":OriginalFrom", m_origFrom->GetString());
	stmt->BindText(":To", m_to->GetString());
	stmt->BindText(":OriginalTo", m_origTo->GetString());
	stmt->BindText(":Cc", m_cc->GetString());
	stmt->BindText(":OriginalCc", m_origCc->GetString());
	stmt->BindText(":Bcc", m_bcc->GetString());
	stmt->BindText(":OriginalBcc", m_origBcc->GetString());
	stmt->BindText(":ReplyTo", m_replyTo->GetString());
	stmt->BindText(":OriginalReplyTo", m_origReplyTo->GetString());
	stmt->BindText(":InReplyTo", m_inReplyTo->GetString());
	stmt->BindText(":References", m_references->GetString());
	stmt->BindText(":Subject", m_subject->GetString());
	stmt->BindText(":OriginalSubject", m_origSubject->GetString());
	stmt->BindText(":SentDate", m_sentDate->GetString());
	stmt->BindText(":ReceiveDate", m_receiveDate->GetString());
	stmt->BindInt(":Priority", m_priority);
	stmt->BindText(":PreviewBody", m_previewBody->GetString());
	stmt->BindInt(":AttachmentCount", m_attachmentCount);
	stmt->BindInt(":Flag", m_flag);
	stmt->BindInt(":DownloadedFlag", m_downloadedFlag);
	stmt->BindInt(":MessageSize", (int)m_messageSize);
	stmt->BindInt(":StatusFlag", m_statusFlag);
	stmt->BindInt(":ReplyMessageID", m_replyMessageId);
	stmt->BindInt(":ForwardMessageID", m_forwardMessageId);
	int upd = stmt->ExecuteUpdate();
	m_msgId = stmt->GetLastInsertRowId();
	stmt->Close();
	db->Unlock();
	delete nowDate;
	return upd < 0 ? upd : 0;
}

int RequestMessageEdit::GenerateMessageIdHeader()
{
	IbisMessageDigest *md5 = IbisMessageDigest::GetInstance("MD5");
	if (md5 == NULL)
		return 0x80106A04;
	StringBase *dateStr = GetCurrentDateString();
	md5->Update(dateStr);
	int len = md5->GetDigestLength();
	char digest[len];
	int err = md5->Digest(digest, 0, len);
	if (err != 0) {
		delete dateStr;
		delete md5;
		return err;
	}
	if (m_msgIdHeader != NULL) {
		delete m_msgIdHeader;
		m_msgIdHeader = NULL;
	}
	m_msgIdHeader = new StringBase("", -1);
	StringBase *encodedDigest = Base64Encoder::EncodeToString(digest, len);
	m_msgIdHeader->Clear();
	m_msgIdHeader->Append("<", -1);
	m_msgIdHeader->Append(encodedDigest);
	m_msgIdHeader->Append(".", -1);
	m_msgIdHeader->Append(m_accountAddress->GetString(), -1);
	m_msgIdHeader->Append(">", -1);
	StringBase *nowDate = GetCurrentDateString();
	m_sentDate->Clear();
	m_sentDate->Append(nowDate);
	m_receiveDate->Clear();
	m_receiveDate->Append(m_sentDate->GetString(), -1);
	delete nowDate;
	delete encodedDigest;
	delete dateStr;
	delete md5;
	return 0;
}

int RequestMessageEdit::GetMessageDetail(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(),
				       SqlQuery::SelectMessageDetailWithReplyForward());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_messageId);
	err = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs->Next(&err)) {
		do {
			IbisAutoPtr<IbisInteger> colAccId(rs->GetInt(0, &err));
			if (err != 0) break;
			IbisAutoPtr<IbisInteger> colFolderId(rs->GetInt(1, &err));
			if (err != 0) break;
			IbisAutoPtr<IbisInteger> colMsgId(rs->GetInt(2, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colUid(rs->GetString(3, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colMsgIdHdr(rs->GetString(4, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colFrom(rs->GetString(5, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colOrigFrom(rs->GetString(6, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colTo(rs->GetString(7, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colOrigTo(rs->GetString(8, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colCc(rs->GetString(9, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colOrigCc(rs->GetString(10, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colBcc(rs->GetString(11, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colOrigBcc(rs->GetString(12, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colReplyTo(rs->GetString(13, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colOrigReplyTo(rs->GetString(14, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colInReplyTo(rs->GetString(15, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colRefs(rs->GetString(16, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colSubj(rs->GetString(17, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colOrigSubj(rs->GetString(18, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colSentDate(rs->GetString(19, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colRecvDate(rs->GetString(20, &err));
			if (err != 0) break;
			IbisAutoPtr<IbisInteger> colPriority(rs->GetInt(21, &err));
			if (err != 0) break;
			IbisAutoPtr<StringBase> colPreview(rs->GetString(22, &err));
			if (err != 0) break;
			IbisAutoPtr<IbisInteger> colAttach(rs->GetInt(23, &err));
			if (err != 0) break;
			IbisAutoPtr<IbisInteger> colFlag(rs->GetInt(24, &err));
			if (err != 0) break;
			IbisAutoPtr<IbisInteger> colDlFlag(rs->GetInt(25, &err));
			if (err != 0) break;
			IbisAutoPtr<IbisInteger> colSize(rs->GetInt(26, &err));
			if (err != 0) break;
			IbisAutoPtr<IbisInteger> colReplyId(rs->GetInt(27, &err));
			if (err != 0) break;
			IbisAutoPtr<IbisInteger> colFwdId(rs->GetInt(28, &err));
			if (err != 0) break;

			m_msgAccountId = colAccId->value;
			m_msgFolderId = colFolderId->value;
			m_msgId = colMsgId->value;
			if (m_msgUid != NULL) { delete m_msgUid; m_msgUid = NULL; }
			m_msgUid = new StringBase();
			if (m_msgIdHeader != NULL) { delete m_msgIdHeader; m_msgIdHeader = NULL; }
			m_msgIdHeader = new StringBase();
			if (m_from != NULL) { delete m_from; m_from = NULL; }
			m_from = new StringBase(colFrom->GetString(), -1);
			if (m_origFrom != NULL) { delete m_origFrom; m_origFrom = NULL; }
			m_origFrom = new StringBase(colOrigFrom->GetString(), -1);
			if (m_to != NULL) { delete m_to; m_to = NULL; }
			m_to = new StringBase(colTo->GetString(), -1);
			if (m_origTo != NULL) { delete m_origTo; m_origTo = NULL; }
			m_origTo = new StringBase(colOrigTo->GetString(), -1);
			if (m_cc != NULL) { delete m_cc; m_cc = NULL; }
			m_cc = new StringBase(colCc->GetString(), -1);
			if (m_origCc != NULL) { delete m_origCc; m_origCc = NULL; }
			m_origCc = new StringBase(colOrigCc->GetString(), -1);
			if (m_bcc != NULL) { delete m_bcc; m_bcc = NULL; }
			m_bcc = new StringBase(colBcc->GetString(), -1);
			if (m_origBcc != NULL) { delete m_origBcc; m_origBcc = NULL; }
			m_origBcc = new StringBase(colOrigBcc->GetString(), -1);
			if (m_replyTo != NULL) { delete m_replyTo; m_replyTo = NULL; }
			m_replyTo = new StringBase(colReplyTo->GetString(), -1);
			if (m_origReplyTo != NULL) { delete m_origReplyTo; m_origReplyTo = NULL; }
			m_origReplyTo = new StringBase(colOrigReplyTo->GetString(), -1);
			if (m_inReplyTo != NULL) { delete m_inReplyTo; m_inReplyTo = NULL; }
			m_inReplyTo = new StringBase(colInReplyTo->GetString(), -1);
			if (m_references != NULL) { delete m_references; m_references = NULL; }
			m_references = new StringBase(colRefs->GetString(), -1);
			if (m_subject != NULL) { delete m_subject; m_subject = NULL; }
			m_subject = new StringBase(colSubj->GetString(), -1);
			if (m_origSubject != NULL) { delete m_origSubject; m_origSubject = NULL; }
			m_origSubject = new StringBase(colOrigSubj->GetString(), -1);
			if (m_sentDate != NULL) { delete m_sentDate; m_sentDate = NULL; }
			m_sentDate = new StringBase(colSentDate->GetString(), -1);
			if (m_receiveDate != NULL) { delete m_receiveDate; m_receiveDate = NULL; }
			m_receiveDate = new StringBase(colRecvDate->GetString(), -1);
			m_priority = colPriority->value;
			if (m_previewBody != NULL) { delete m_previewBody; m_previewBody = NULL; }
			m_previewBody = new StringBase(colPreview->GetString(), -1);
			m_attachmentCount = colAttach->value;
			m_flag = colFlag->value;
			m_downloadedFlag = colDlFlag->value;
			m_messageSize = colSize->value;
			m_replyMessageId = colReplyId->value;
			m_forwardMessageId = colFwdId->value;
		} while (false);
	}
	stmt->Close();
	db->Unlock();
	return err;
}

int RequestMessageEdit::GetSettingTemplate(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectSettingTemplate(0));
	if (err < 0) {
		db->Unlock();
		return err;
	}
	err = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs->Next(&err)) {
		StringBase *sig = rs->GetString(0, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete sig;
			return err;
		}
		IbisInteger *bccMe = rs->GetInt(1, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete bccMe;
			delete sig;
			return err;
		}
		IbisInteger *defAcc = rs->GetInt(2, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete defAcc;
			delete bccMe;
			delete sig;
			return err;
		}
		StringBase *tmpl = rs->GetString(3, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete tmpl;
			delete defAcc;
			delete bccMe;
			delete sig;
			return err;
		}
		if (m_signature != NULL) {
			delete m_signature;
			m_signature = NULL;
		}
		m_signature = new StringBase(sig->GetString(), -1);
		m_bccMe = bccMe->value;
		m_defaultAccountId = defAcc->value;
		if (m_template != NULL) {
			delete m_template;
			m_template = NULL;
		}
		m_template = new StringBase(tmpl->GetString(), -1);
		delete tmpl;
		delete defAcc;
		delete bccMe;
		delete sig;
	} else {
		err = 0x80106A94;
	}
	stmt->Close();
	db->Unlock();
	return err;
}

int RequestMessageEdit::GetAccountNameAddress(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountNameAddress());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", m_accountId);
	err = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	while (rs->Next(&err)) {
		StringBase *name = rs->GetString(0, &err);
		if (err != 0) {
			delete name;
			break;
		}
		StringBase *addr = rs->GetString(1, &err);
		if (err != 0) {
			delete addr;
			delete name;
			break;
		}
		if (m_accountName != NULL) {
			delete m_accountName;
			m_accountName = NULL;
		}
		m_accountName = new StringBase(name->GetString(), -1);
		if (m_accountAddress != NULL) {
			delete m_accountAddress;
			m_accountAddress = NULL;
		}
		m_accountAddress = new StringBase(addr->GetString(), -1);
		if (m_accountFormatted != NULL) {
			delete m_accountFormatted;
			m_accountFormatted = NULL;
		}
		m_accountFormatted = new StringBase();
		m_accountFormatted->Append(m_accountName);
		m_accountFormatted->Append("<", -1);
		m_accountFormatted->Append(m_accountAddress);
		m_accountFormatted->Append(">", -1);
		delete addr;
		delete name;
	}
	stmt->Close();
	db->Unlock();
	return err;
}

int RequestMessageEdit::GetMessageAccountAndFolder(SqliteDatabase *db, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(),
				       SqlQuery::SelectMessageAccountAndFolder());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":MessageID", messageId);
	err = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs->Next(&err)) {
		IbisInteger *accId = rs->GetInt(0, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete accId;
			return err;
		}
		IbisInteger *folderId = rs->GetInt(1, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete folderId;
			delete accId;
			return err;
		}
		m_accountId = accId->value;
		m_folderId = folderId->value;
		delete folderId;
		delete accId;
	}
	stmt->Close();
	db->Unlock();
	return err;
}

bool RequestMessageEdit::Execute(EventListener *listener)
{
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;

	int err = 0;
	SceInt64 freeBefore = GetDeviceFreeSpace();
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 283);
		}
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 289);
		}
		return false;
	}

	err = GetMessageAccountAndFolder(db.operator->(), m_messageId);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A95, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 298);
		}
		return false;
	}
	if (m_folderId != -4) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A92, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 304);
		}
		return false;
	}

	bool enabled = IsEnabledAccount(db.operator->(), m_accountId, &err);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 312);
		}
		return false;
	}
	if (!enabled) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 317);
		}
		return false;
	}

	err = GetAccountNameAddress(db.operator->());
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 325);
		}
		return false;
	}

	err = GetSettingTemplate(db.operator->());
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 333);
		}
		return false;
	}

	err = GetMessageDetail(db.operator->());
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 341);
		}
		return false;
	}

	if (m_downloadedFlag != 1 && m_downloadedFlag != -1) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AB2, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 350);
		}
		return false;
	}

	for (int idx = 1;; ++idx) {
		m_partIndexParam = idx;
		err = GetMessagePart(db.operator->());
		if (err != 0)
			break;
		if ((m_editType != 2 && m_partType == 0) || m_editType == 2) {
			if (m_partDownloadedFlag != 1 && m_partDownloadedFlag != -1) {
				db.Get()->RollbackTransaction();
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  0x80106AB2, 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 366);
				}
				return false;
			}
		}
	}

	GenerateMessageIdHeader();
	m_downloadedFlag = -3;
	m_statusFlag = 3;
	err = InsertMessageList(db.operator->(), 0);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 382);
		}
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		err = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 390);
		}
		return false;
	}

	IbisPointerVector<EmailAttachment> *attachments =
		new IbisPointerVector<EmailAttachment>(false, true);
	bool needSyntheticBody = false;
	for (int idx = 1;; ++idx) {
		m_partIndexParam = idx;
		err = GetMessagePart(db.operator->());
		if (err != 0)
			break;
		m_partMessageId = m_msgId;
		if (m_partType == 0) {
			m_srcCharset->Clear();
			m_srcCharset->Append(m_partCharset);
			m_dstCharset->Clear();
			delete m_bodySrcCharset;
			m_bodySrcCharset = new StringBase(m_partCharset);
			if (email_strcasecmp(m_partCharset->GetString(), "UTF-8") == 0) {
				m_partEncoding->Clear();
				m_partEncoding->Append("BASE64", -1);
			} else {
				m_partEncoding->Clear();
				m_partEncoding->Append("7bit", -1);
			}
			m_srcBodyPath->Clear();
			m_srcBodyPath->Append(m_partFilePath);
			delete m_messageDir;
			m_messageDir = NULL;
			err = PrepareMessageDir();
			if (err < 0) {
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  err, 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 420);
				}
				return false;
			}
			delete m_partOutPath;
			m_partOutPath = NULL;
			BuildPartFilePath();
			m_partFilePath->Clear();
			m_partFilePath->Append(m_partOutPath);
			m_dstBodyPath->Clear();
			m_dstBodyPath->Append(m_partOutPath);
			if (!db.Get()->BeginTransaction()) {
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  db.Get()->GetLastError(), 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 431);
				}
				return false;
			}
			m_partDownloadedFlag = -3;
			m_partStatusFlag = 3;
			err = InsertMessagePart(db.operator->(), 0);
			if (err != 0) {
				db.Get()->RollbackTransaction();
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  err, 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 441);
				}
				return false;
			}
			if (!db.Get()->CommitTransaction()) {
				err = db.Get()->GetLastError();
				db.Get()->RollbackTransaction();
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  err, 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 448);
				}
				return false;
			}
		} else if (m_partType == 2) {
			if (m_partDownloadedFlag != 1 && m_partDownloadedFlag != -1) {
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  0x80106AB2, 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 456);
				}
				return false;
			}
			if (m_partIndexParam == 1) {
				m_partIndexParam = 2;
				needSyntheticBody = true;
			}
			m_srcAttachmentPath->Clear();
			m_srcAttachmentPath->Append(m_partFilePath);
			delete m_messageDir;
			m_messageDir = NULL;
			err = PrepareMessageDir();
			if (err < 0) {
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  err, 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 477);
				}
				return false;
			}
			delete m_partOutPath;
			m_partOutPath = NULL;
			BuildPartFilePath();
			m_partFilePath->Clear();
			m_partFilePath->Append(m_partOutPath);
			err = CopyAttachmentFile();
			if (err < 0) {
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  err, 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 488);
				}
				return false;
			}
			if (!db.Get()->BeginTransaction()) {
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  db.Get()->GetLastError(), 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 494);
				}
				return false;
			}
			m_partDownloadedFlag = -3;
			m_partStatusFlag = 3;
			err = InsertMessagePart(db.operator->(), 0);
			if (err != 0) {
				db.Get()->RollbackTransaction();
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  err, 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 504);
				}
				return false;
			}
			if (!db.Get()->CommitTransaction()) {
				err = db.Get()->GetLastError();
				db.Get()->RollbackTransaction();
				if (listener != NULL) {
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  err, 0, NULL,
							  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 511);
				}
				return false;
			}
			EmailAttachment *att = new EmailAttachment(
				m_partMimeType, m_partFileName, m_partFilePath, m_partIndexParam);
			attachments->Add(att);
		}
	}

	if (needSyntheticBody) {
		m_srcCharset->Clear();
		m_srcCharset->Append("UTF-8", -1);
		m_dstCharset->Clear();
		m_dstCharset->Append("UTF-8", -1);
		m_partEncoding->Clear();
		m_partEncoding->Append("BASE64", -1);
		m_partCharset->Clear();
		m_partCharset->Append(m_dstCharset);
		m_bodySrcCharset->Clear();
		m_bodySrcCharset->Append(m_dstCharset);
		m_srcBodyPath->Clear();
		m_srcBodyPath->Append("", -1);
		delete m_messageDir;
		m_messageDir = NULL;
		err = PrepareMessageDir();
		if (err < 0) {
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 541);
			}
			return false;
		}
		delete m_partOutPath;
		m_partOutPath = NULL;
		BuildPartFilePath();
		m_partFilePath->Clear();
		m_partFilePath->Append(m_partOutPath);
		m_dstBodyPath->Clear();
		m_dstBodyPath->Append(m_partOutPath);
		m_partType = 0;
		m_partMimeType->Clear();
		m_partMimeType->Append("text/plain", -1);
		m_partFileName->Clear();
		m_partFileName->Append("", -1);
		m_partCid->Clear();
		m_partCid->Append("", -1);
		m_partSection->Clear();
		m_partSection->Append("", -1);
		if (!db.Get()->BeginTransaction()) {
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  db.Get()->GetLastError(), 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 558);
			}
			return false;
		}
		m_partDownloadedFlag = -3;
		m_partStatusFlag = 3;
		err = InsertMessagePart(db.operator->(), 0);
		if (err != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 568);
			}
			return false;
		}
		if (!db.Get()->CommitTransaction()) {
			err = db.Get()->GetLastError();
			db.Get()->RollbackTransaction();
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 575);
			}
			return false;
		}
	}

	delete m_template;
	m_template = new StringBase("%m", -1);
	err = FormatBody();
	if (err != 0) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 585);
		}
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 591);
		}
		return false;
	}
	SceInt64 freeAfter = GetDeviceFreeSpace();
	err = UpdateMessageSize(db.operator->(), freeAfter - freeBefore, 0);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 603);
		}
		return false;
	}
	m_downloadedFlag = -3;
	err = UpdateMessageDownloadedFlag(db.operator->(), 0);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 612);
		}
		return false;
	}
	m_partDownloadedFlag = -3;
	err = UpdateMessagePartsDownloadedFlag(db.operator->(), 0);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 620);
		}
		return false;
	}

	IbisPointerVector<EmailAccount> *accounts = new IbisPointerVector<EmailAccount>(false, true);
	err = GetAccountList(db.operator->(), accounts);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 631);
		}
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		err = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestMessageEdit.cpp"), 639);
		}
		return false;
	}

	EmailDraftMessage *draft = new EmailDraftMessage();
	draft->SetTo(m_to);
	draft->SetCc(m_cc);
	draft->SetBcc(m_bcc);
	draft->SetSubject(m_subject);
	draft->SetBody(m_formattedBody);
	delete m_formattedBody;
	m_formattedBody = NULL;

	IbisList *accList = new IbisList(reinterpret_cast<IbisVector *>(accounts));
	draft->SetAccounts(accList);
	delete accList;
	draft->flags = m_accountId;

	IbisList *attList = new IbisList(reinterpret_cast<IbisVector *>(attachments));
	draft->SetAttachments(attList);
	delete attList;
	draft->accountId = m_msgId;
	draft->messageId = m_messageId;

	if (listener != NULL)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), draft);
	else
		delete draft;
	return true;
}

bool RequestMessageEdit::CheckParameter(EventListener *listener)
{
	(void)listener;
	return false;
}
