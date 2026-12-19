#include "RequestNewMessageEdit.h"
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
#include <libkernel/libkernel.h>

RequestNewMessageEdit::RequestNewMessageEdit(int sequenceId)
	: EventRequest(sequenceId, 1120, 1120)
{
	m_accountId = 0;
	m_mimeType = NULL;
	m_fileName = NULL;
	m_filePath = NULL;
	m_partIndexParam = 0;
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
	m_statusFlag = 0;
	m_messageSize = 0;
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
	m_messageDir = NULL;
	m_tmplDate = NULL;
	m_tmplName = NULL;
	m_tmplAddress = NULL;
	m_tmplAccountName = NULL;
	m_tmplAccountAddress = NULL;
	m_tmplQuotePrefix = NULL;
	m_tmplSrcCharset = NULL;
	m_formattedBody = NULL;
	m_bodyFilePath = NULL;
	m_bodyCharset = NULL;
}

void RequestNewMessageEdit::ClearParameter()
{
	if (m_mimeType != NULL) { delete m_mimeType; m_mimeType = NULL; }
	if (m_fileName != NULL) { delete m_fileName; m_fileName = NULL; }
	if (m_filePath != NULL) { delete m_filePath; m_filePath = NULL; }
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
	if (m_bodyFilePath != NULL) { delete m_bodyFilePath; m_bodyFilePath = NULL; }
	if (m_bodyCharset != NULL) { delete m_bodyCharset; m_bodyCharset = NULL; }
	if (m_signature != NULL) { delete m_signature; m_signature = NULL; }
	if (m_template != NULL) { delete m_template; m_template = NULL; }
	if (m_accountName != NULL) { delete m_accountName; m_accountName = NULL; }
	if (m_accountAddress != NULL) { delete m_accountAddress; m_accountAddress = NULL; }
	if (m_messageDir != NULL) { delete m_messageDir; m_messageDir = NULL; }
	if (m_tmplDate != NULL) { delete m_tmplDate; m_tmplDate = NULL; }
	if (m_tmplName != NULL) { delete m_tmplName; m_tmplName = NULL; }
	if (m_tmplAddress != NULL) { delete m_tmplAddress; m_tmplAddress = NULL; }
	if (m_tmplAccountName != NULL) { delete m_tmplAccountName; m_tmplAccountName = NULL; }
	if (m_tmplAccountAddress != NULL) { delete m_tmplAccountAddress; m_tmplAccountAddress = NULL; }
	if (m_tmplQuotePrefix != NULL) { delete m_tmplQuotePrefix; m_tmplQuotePrefix = NULL; }
	if (m_tmplSrcCharset != NULL) { delete m_tmplSrcCharset; m_tmplSrcCharset = NULL; }
	if (m_formattedBody != NULL) { delete m_formattedBody; m_formattedBody = NULL; }
}

RequestNewMessageEdit::~RequestNewMessageEdit()
{
	ClearParameter();
}

int RequestNewMessageEdit::GetAccountList(SqliteDatabase *db,
					  IbisPointerVector<EmailAccount> *accounts)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::SelectEnabledAccountAddresses());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	while (rs->Next(&err)) {
		StringBase *name = rs->GetString(0, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete name;
			delete rs;
			delete stmt;
			return err;
		}
		StringBase *addr = rs->GetString(1, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete addr;
			delete name;
			delete rs;
			delete stmt;
			return err;
		}
		IbisInteger *accId = rs->GetInt(2, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete accId;
			delete addr;
			delete name;
			delete rs;
			delete stmt;
			return err;
		}
		EmailAccount *acc = new EmailAccount();
		acc->accountId = accId->value;
		acc->SetAccountName(name);
		acc->SetAddress(addr);
		accounts->Add(acc);
		delete accId;
		delete addr;
		delete name;
	}
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return err;
}

int RequestNewMessageEdit::UpdateMessageSize(SqliteDatabase *db, SceInt64 size, int mode)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::UpdateMessageSize(mode));
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_msgId);
	stmt->BindInt(":MessageSize", (int)size);
	int updated = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	delete stmt;
	if (updated < 0)
		return updated;
	return 0;
}

int RequestNewMessageEdit::UpdateMessagePartCharset(SqliteDatabase *db)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::UpdateMessagePartCharsetEncoding());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_msgFolderId);
	stmt->BindInt(":MessageID", m_msgId);
	stmt->BindInt(":PartIndex", 1);
	stmt->BindText(":Charset", "UTF-8");
	stmt->BindText(":Encoding", "BASE64");
	int updated = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	delete stmt;
	if (updated < 0)
		return updated;
	return 0;
}

int RequestNewMessageEdit::GetSettingTemplate(SqliteDatabase *db)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::SelectSettingTemplate(0));
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	if (rs->Next(&err)) {
		StringBase *sig = rs->GetString(0, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete sig;
			delete rs;
			delete stmt;
			return err;
		}
		IbisInteger *bccMe = rs->GetInt(1, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete bccMe;
			delete sig;
			delete rs;
			delete stmt;
			return err;
		}
		IbisInteger *defAcc = rs->GetInt(2, &err);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			delete defAcc;
			delete bccMe;
			delete sig;
			delete rs;
			delete stmt;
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
			delete rs;
			delete stmt;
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
	delete rs;
	delete stmt;
	return err;
}

int RequestNewMessageEdit::InsertMessagePart(SqliteDatabase *db, int mode)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::InsertMessagePart(mode));
	if (err < 0) {
		db->Unlock();
		delete stmt;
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
	int updated = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	delete stmt;
	if (updated < 0)
		return updated;
	return 0;
}

int RequestNewMessageEdit::PrepareMessageDir()
{
	char subDir[256];
	sceClibSnprintf(subDir, sizeof(subDir), "message/%02d/%02d",
			(m_msgId / 10000) % 100, (m_msgId / 100) % 100);
	int err = 0;
	StringBase *dirPath = new StringBase(g_env.m_workDir);
	dirPath->Append(subDir, -1);
	IbisFile *dir = new IbisFile(dirPath->GetString(), false);
	if (!dir->Exists() && !dir->Mkdirs())
		err = dir->GetLastError();
	delete m_messageDir;
	m_messageDir = dirPath;
	delete dir;
	return err;
}

int RequestNewMessageEdit::InsertMessageList(SqliteDatabase *db, int mode)
{
	(void)mode;
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::InsertMessageList());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	m_priority = 3;
	if (m_sentDate != NULL) {
		delete m_sentDate;
		m_sentDate = NULL;
	}
	m_sentDate = GetCurrentDateString();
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
	int updated = stmt->ExecuteUpdate();
	m_msgId = stmt->GetLastInsertRowId();
	stmt->Close();
	db->Unlock();
	delete stmt;
	if (updated < 0)
		return updated;
	return 0;
}

int RequestNewMessageEdit::GetAccountNameAddress(SqliteDatabase *db)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int err = db->PrepareStatement(&stmt, SqlQuery::SelectAccountNameAddress());
	if (err < 0) {
		db->Unlock();
		delete stmt;
		return err;
	}
	stmt->BindInt(":AccountID", m_accountId);
	err = 0;
	SqliteResultSet *rs = NULL;
	err = stmt->ExecuteQuery(&rs);
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return err;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	while (rs->Next(&err)) {
		StringBase *name = rs->GetString(0, &err);
		if (err != 0)
			stmt->Close();
		StringBase *addr = rs->GetString(1, &err);
		if (err != 0)
			stmt->Close();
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
		delete addr;
		delete name;
	}
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return err;
}

bool RequestNewMessageEdit::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	int err = 0;
	IbisAutoPtr<IbisFile> attachFile;
	if (m_filePath != NULL && m_filePath->GetLength() > 0) {
		attachFile.Reset(new IbisFile(m_filePath->GetString(), true));
		if (!attachFile->Exists()) {
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106A41, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 269);
			}
			return false;
		}
		if (attachFile->GetTotalSize() == 0) {
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106A41, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 274);
			}
			return false;
		}
		if ((SceInt64)g_env.m_maxAttachmentSize < attachFile->GetTotalSize()) {
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  0x80106AB7, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 279);
			}
			return false;
		}
	}

	SceInt64 freeBefore = (SceInt64)GetDeviceFreeSpace();
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 291);
		}
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 296);
		}
		return false;
	}
	bool enabled = IsEnabledAccount(db.operator->(), m_accountId, &err);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 304);
		}
		return false;
	}
	if (!enabled) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 309);
		}
		return false;
	}
	err = GetSettingTemplate(db.operator->());
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 317);
		}
		return false;
	}
	err = GetAccountNameAddress(db.operator->());
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 325);
		}
		return false;
	}
	IbisAutoPtr<EmailAccount> account(GetAccountDetail(db.operator->(), m_accountId, &err));
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 333);
		}
		return false;
	}
	int specialCount = 0;
	err = GetSpecialFolderMessageCount(db.operator->(), m_accountId, &specialCount);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 342);
		}
		return false;
	}
	if (specialCount >= g_env.m_maxListMessageCount) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106ABD, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 347);
		}
		return false;
	}

	IbisAutoPtr<StringBase> fromAddr(new StringBase());
	if (!m_accountName->IsEmpty()) {
		fromAddr->Append("\"", -1);
		fromAddr->Append(m_accountName);
		fromAddr->Append("\" ", -1);
	}
	fromAddr->Append("<", -1);
	fromAddr->Append(m_accountAddress);
	fromAddr->Append(">", -1);

	m_msgAccountId = m_accountId;
	m_msgFolderId = -4;
	if (m_msgUid != NULL) { delete m_msgUid; m_msgUid = NULL; }
	m_msgUid = new StringBase("", -1);
	if (m_msgIdHeader != NULL) { delete m_msgIdHeader; m_msgIdHeader = NULL; }
	m_msgIdHeader = new StringBase("", -1);

	IbisAutoPtr<IbisMessageDigest> md5(IbisMessageDigest::GetInstance("MD5"));
	if (md5.Get() == NULL) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A04, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 373);
		}
		return false;
	}
	IbisAutoPtr<StringBase> dateStr(GetCurrentDateString());
	md5->Update(dateStr.Get());
	char digestBuf[16];
	int digestLen = md5->GetDigestLength();
	err = md5->Digest(digestBuf, 0, digestLen);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 384);
		}
		return err != 0;
	}
	IbisAutoPtr<StringBase> b64Digest(Base64Encoder::EncodeToString(digestBuf, digestLen));
	m_msgIdHeader->Append("<", -1);
	m_msgIdHeader->Append(b64Digest.Get());
	m_msgIdHeader->Append(".", -1);
	m_msgIdHeader->Append(m_accountAddress->GetString(), -1);
	m_msgIdHeader->Append(">", -1);

	if (m_from != NULL) { delete m_from; m_from = NULL; }
	m_from = new StringBase(fromAddr.Get());
	if (m_origFrom != NULL) { delete m_origFrom; m_origFrom = NULL; }
	m_origFrom = new StringBase("", -1);
	if (m_to != NULL) { delete m_to; m_to = NULL; }
	m_to = new StringBase("", -1);
	if (m_origTo != NULL) { delete m_origTo; m_origTo = NULL; }
	m_origTo = new StringBase("", -1);
	if (m_cc != NULL) { delete m_cc; m_cc = NULL; }
	m_cc = new StringBase("", -1);
	if (m_origCc != NULL) { delete m_origCc; m_origCc = NULL; }
	m_origCc = new StringBase("", -1);
	if (m_bcc != NULL) { delete m_bcc; m_bcc = NULL; }
	if (m_bccMe == 1)
		m_bcc = new StringBase(fromAddr.Get());
	else
		m_bcc = new StringBase("", -1);
	if (m_origBcc != NULL) { delete m_origBcc; m_origBcc = NULL; }
	m_origBcc = new StringBase("", -1);
	if (m_replyTo != NULL) { delete m_replyTo; m_replyTo = NULL; }
	m_replyTo = new StringBase("", -1);
	if (m_origReplyTo != NULL) { delete m_origReplyTo; m_origReplyTo = NULL; }
	m_origReplyTo = new StringBase("", -1);
	if (m_inReplyTo != NULL) { delete m_inReplyTo; m_inReplyTo = NULL; }
	m_inReplyTo = new StringBase("", -1);
	if (m_references != NULL) { delete m_references; m_references = NULL; }
	m_references = new StringBase("", -1);
	if (m_subject != NULL) { delete m_subject; m_subject = NULL; }
	m_subject = new StringBase("", -1);
	if (m_origSubject != NULL) { delete m_origSubject; m_origSubject = NULL; }
	m_origSubject = new StringBase("", -1);
	if (m_sentDate != NULL) { delete m_sentDate; m_sentDate = NULL; }
	m_sentDate = new StringBase("", -1);
	if (m_receiveDate != NULL) { delete m_receiveDate; m_receiveDate = NULL; }
	m_receiveDate = new StringBase("", -1);
	m_priority = 0;
	if (m_previewBody != NULL) { delete m_previewBody; m_previewBody = NULL; }
	m_previewBody = new StringBase("", -1);
	m_attachmentCount = (m_attachment != NULL) ? 1 : 0;
	m_flag = 0;
	m_downloadedFlag = -3;
	m_statusFlag = 3;
	m_messageSize = 0;

	err = InsertMessageList(db.operator->(), 0);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 432);
		}
		return false;
	}

	m_partAccountId = m_accountId;
	m_partFolderId = -4;
	m_partMessageId = m_msgId;
	m_partIndex = 1;
	m_partType = 0;
	if (m_partOriginalHeader != NULL) { delete m_partOriginalHeader; m_partOriginalHeader = NULL; }
	m_partOriginalHeader = new StringBase("", -1);
	if (m_partMimeType != NULL) { delete m_partMimeType; m_partMimeType = NULL; }
	m_partMimeType = new StringBase("text/plain", -1);
	if (m_partCharset != NULL) { delete m_partCharset; m_partCharset = NULL; }
	m_partCharset = new StringBase("UTF-8", -1);
	if (m_partEncoding != NULL) { delete m_partEncoding; m_partEncoding = NULL; }
	m_partEncoding = new StringBase("BASE64", -1);
	if (m_partFileName != NULL) { delete m_partFileName; m_partFileName = NULL; }
	m_partFileName = new StringBase("", -1);
	if (m_partCid != NULL) { delete m_partCid; m_partCid = NULL; }
	m_partCid = new StringBase("", -1);
	if (m_partSection != NULL) { delete m_partSection; m_partSection = NULL; }
	m_partSection = new StringBase("", -1);
	if (m_partFilePath != NULL) { delete m_partFilePath; m_partFilePath = NULL; }
	m_partFilePath = new StringBase("", -1);
	if (m_messageDir != NULL) { delete m_messageDir; m_messageDir = NULL; }

	err = PrepareMessageDir();
	if (err < 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 455);
		}
		return false;
	}

	IbisAutoPtr<StringBase> part1Path(new StringBase(m_messageDir));
	char partFileBuf[32];
	sceClibSnprintf(partFileBuf, sizeof(partFileBuf), "/%02d.Part.%d.dat",
			m_partMessageId % 100, m_partIndex);
	part1Path->Append(partFileBuf, -1);
	IbisAutoPtr<IbisFile> part1File(new IbisFile(part1Path->GetString(), false));
	if (part1File->Exists())
		part1File->Delete();
	m_partFilePath->Append(part1Path.Get());
	m_partDownloadedFlag = -3;
	m_partStatusFlag = 3;

	err = InsertMessagePart(db.operator->(), 0);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 473);
		}
		return false;
	}

	if (m_bodyFilePath != NULL) { delete m_bodyFilePath; m_bodyFilePath = NULL; }
	m_bodyFilePath = new StringBase(m_partFilePath);
	if (m_bodyCharset != NULL) { delete m_bodyCharset; m_bodyCharset = NULL; }
	m_bodyCharset = new StringBase(m_partCharset);

	if (m_attachment != NULL) {
		m_partAccountId = m_accountId;
		m_partFolderId = -4;
		m_partMessageId = m_msgId;
		m_partIndex = 2;
		m_partType = 2;
		if (m_partOriginalHeader != NULL) { delete m_partOriginalHeader; m_partOriginalHeader = NULL; }
		m_partOriginalHeader = new StringBase("", -1);
		if (m_partMimeType != NULL) { delete m_partMimeType; m_partMimeType = NULL; }
		m_partMimeType = new StringBase(m_mimeType);
		if (m_partCharset != NULL) { delete m_partCharset; m_partCharset = NULL; }
		m_partCharset = new StringBase("", -1);
		if (m_partEncoding != NULL) { delete m_partEncoding; m_partEncoding = NULL; }
		m_partEncoding = new StringBase("BASE64", -1);
		if (m_partFileName != NULL) { delete m_partFileName; m_partFileName = NULL; }
		m_partFileName = new StringBase(m_fileName);
		if (m_partCid != NULL) { delete m_partCid; m_partCid = NULL; }
		m_partCid = new StringBase("", -1);
		if (m_partSection != NULL) { delete m_partSection; m_partSection = NULL; }
		m_partSection = new StringBase("", -1);
		if (m_partFilePath != NULL) { delete m_partFilePath; m_partFilePath = NULL; }
		m_partFilePath = new StringBase("", -1);
		if (m_messageDir != NULL) { delete m_messageDir; m_messageDir = NULL; }
		PrepareMessageDir();
		IbisAutoPtr<StringBase> part2Path(new StringBase(m_messageDir));
		char part2FileBuf[32];
		sceClibSnprintf(part2FileBuf, sizeof(part2FileBuf), "/%02d.Part.%d.dat",
				m_partMessageId % 100, m_partIndex);
		part2Path->Append(part2FileBuf, -1);
		IbisAutoPtr<IbisFile> part2File(new IbisFile(part2Path->GetString(), false));
		if (part2File->Exists())
			part2File->Delete();
		m_partFilePath->Append(part2Path.Get());
		m_partDownloadedFlag = -3;
		m_partStatusFlag = 3;
		err = InsertMessagePart(db.operator->(), 0);
		if (err != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 511);
			}
			return false;
		}
	}

	if (!db.Get()->CommitTransaction()) {
		err = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 520);
		}
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 526);
		}
		return false;
	}

	if (m_attachment != NULL) {
		IbisAutoPtr<BufferedInputStream> inStream(
			new BufferedInputStream(new FileInputStream(attachFile.Get(), false), 0, true));
		IbisFile *dstFile = new IbisFile(m_partFilePath->GetString(), false);
		dstFile->Delete();
		IbisAutoPtr<BufferedOutputStream> outStream(
			new BufferedOutputStream(new FileOutputStream(dstFile), true));
		char *buf = new char[0x2000];
		while (true) {
			err = inStream->Read(buf, 0, 0x2000);
			if (err <= 0)
				break;
			int written = 0;
			while (written < err) {
				int w = outStream->Write(buf, written, err - written);
				if (w == 0)
					break;
				if (w < 0) {
					db.Get()->RollbackTransaction();
					delete[] buf;
					outStream->Close();
					inStream->Close();
					if (listener != NULL) {
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
								  err, 0, NULL,
								  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 555);
					}
					return false;
				}
				written += w;
			}
		}
		delete[] buf;
		outStream->Close();
		inStream->Close();
	}

	err = GetSettingTemplate(db.operator->());
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 571);
		}
		return false;
	}

	if (m_tmplDate != NULL) { delete m_tmplDate; m_tmplDate = NULL; }
	m_tmplDate = new StringBase("", -1);
	if (m_tmplName != NULL) { delete m_tmplName; m_tmplName = NULL; }
	m_tmplName = new StringBase("", -1);
	if (m_tmplAddress != NULL) { delete m_tmplAddress; m_tmplAddress = NULL; }
	m_tmplAddress = new StringBase("", -1);
	if (m_tmplAccountName != NULL) { delete m_tmplAccountName; m_tmplAccountName = NULL; }
	m_tmplAccountName = new StringBase(m_accountName);
	if (m_tmplAccountAddress != NULL) { delete m_tmplAccountAddress; m_tmplAccountAddress = NULL; }
	m_tmplAccountAddress = new StringBase(m_accountAddress);
	if (m_tmplQuotePrefix != NULL) { delete m_tmplQuotePrefix; m_tmplQuotePrefix = NULL; }
	m_tmplQuotePrefix = new StringBase("> ", -1);
	if (m_tmplSrcCharset != NULL) { delete m_tmplSrcCharset; m_tmplSrcCharset = NULL; }
	m_tmplSrcCharset = new StringBase("UTF-8", -1);

	bool fallbackUtf8 = false;
	err = FormatTemplateBody(m_template->GetString(), m_from->GetString(), m_to->GetString(),
				 m_cc->GetString(), m_tmplDate->GetString(), m_subject->GetString(),
				 m_tmplName->GetString(), m_tmplAddress->GetString(),
				 m_signature->GetString(), m_tmplAccountName->GetString(),
				 m_tmplAccountAddress->GetString(), m_tmplQuotePrefix->GetString(),
				 NULL, m_tmplSrcCharset->GetString(), m_bodyFilePath->GetString(),
				 m_bodyCharset->GetString(), &m_formattedBody, &fallbackUtf8);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 608);
		}
		return false;
	}
	if (fallbackUtf8) {
		err = UpdateMessagePartCharset(db.operator->());
		if (err != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL) {
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL,
						  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 617);
			}
			return false;
		}
	}
	if (IsCanceled(false)) {
		db.Get()->RollbackTransaction();
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	SceInt64 freeAfter = (SceInt64)GetDeviceFreeSpace();
	err = UpdateMessageSize(db.operator->(), freeAfter - freeBefore, 0);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 635);
		}
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		err = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 643);
		}
		return false;
	}

	IbisPointerVector<EmailAccount> *accVec = new IbisPointerVector<EmailAccount>(0, true);
	err = GetAccountList(db.operator->(), accVec);
	if (err != 0) {
		if (listener != NULL) {
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  err, 0, NULL,
					  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 651);
		}
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	IbisAutoPtr<EmailDraftMessage> draft(new EmailDraftMessage());
	draft->SetTo("");
	draft->SetCc("");
	if (m_bccMe == 1)
		draft->SetBcc(fromAddr.Get());
	else
		draft->SetBcc("");
	draft->SetSubject("");
	draft->SetBody(m_formattedBody);
	if (m_formattedBody != NULL) {
		delete m_formattedBody;
		m_formattedBody = NULL;
	}
	IbisList *accList = new IbisList(reinterpret_cast<IbisVector *>(accVec));
	draft->SetAccounts(accList);
	delete accList;
	draft->flags = m_accountId;

	IbisPointerVector<EmailAttachment> *attVec = new IbisPointerVector<EmailAttachment>(0, true);
	if (m_attachment != NULL) {
		EmailAttachment *att = new EmailAttachment(m_partMimeType, m_partFileName,
							   m_partFilePath, m_partIndex);
		attVec->Add(att);
	}
	IbisList *attList = new IbisList(reinterpret_cast<IbisVector *>(attVec));
	draft->SetAttachments(attList);
	delete attList;
	draft->accountId = m_msgId;
	draft->messageId = -1;

	if (listener != NULL) {
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), draft.Release());
	}
	return true;
}

bool RequestNewMessageEdit::CheckParameter(EventListener *listener)
{
	int detail = 0;
	if (m_attachment == NULL)
		return false;
	if (m_fileName == NULL || m_fileName->GetLength() == 0)
		detail = 2;
	if (m_filePath != NULL && m_filePath->GetLength() == 0)
		detail |= 4;
	if (detail == 0)
		return false;
	if (listener != NULL) {
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
				  0x80106A03, detail, NULL,
				  EMAIL_ENGINE_SOURCE("RequestNewMessageEdit.cpp"), 732);
	}
	return true;
}
