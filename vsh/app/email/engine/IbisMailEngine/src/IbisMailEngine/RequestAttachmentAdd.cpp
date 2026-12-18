#include "RequestAttachmentAdd.h"
#include "PRXObjects.h"
#include "../Data/Attachment.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/BufferedOutputStream.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/FileInputStream.h"
#include "../Utility/FileOutputStream.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <libkernel/libkernel.h>
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestAttachmentAdd.cpp")

RequestAttachmentAdd::RequestAttachmentAdd(int sequenceId)
	: EventRequest(sequenceId, 1160, 1160)
{
	m_accountId = 0;
	m_messageId = 0;
	m_messageAccountId = 0;
	m_messageFolderId = 0;
	m_messageMessageId = 0;
	m_messageUid = NULL;
	m_messageIdHeader = NULL;
	m_messageFrom = NULL;
	m_messageOriginalFrom = NULL;
	m_messageTo = NULL;
	m_messageOriginalTo = NULL;
	m_messageCc = NULL;
	m_messageOriginalCc = NULL;
	m_messageBcc = NULL;
	m_messageOriginalBcc = NULL;
	m_messageReplyTo = NULL;
	m_messageOriginalReplyTo = NULL;
	m_messageInReplyTo = NULL;
	m_messageReferences = NULL;
	m_messageSubject = NULL;
	m_messageOriginalSubject = NULL;
	m_messageSentDate = NULL;
	m_messageReceiveDate = NULL;
	m_messagePriority = 0;
	m_messagePreviewBody = NULL;
	m_messageAttachmentCount = 0;
	m_messageFlag = 0;
	m_messageDownloadedFlag = 0;
	m_messageMessageSize = 0;
	m_messageStatusFlag = 0;
	m_messageReplyMessageId = 0;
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
	m_sourcePath = new StringBase();
	m_messageDirectory = NULL;
	m_partFile = NULL;
}

void RequestAttachmentAdd::ClearParameter()
{
	if (m_messageUid) {
		delete m_messageUid;
		m_messageUid = NULL;
	}
	if (m_messageIdHeader) {
		delete m_messageIdHeader;
		m_messageIdHeader = NULL;
	}
	if (m_messageFrom) {
		delete m_messageFrom;
		m_messageFrom = NULL;
	}
	if (m_messageOriginalFrom) {
		delete m_messageOriginalFrom;
		m_messageOriginalFrom = NULL;
	}
	if (m_messageTo) {
		delete m_messageTo;
		m_messageTo = NULL;
	}
	if (m_messageOriginalTo) {
		delete m_messageOriginalTo;
		m_messageOriginalTo = NULL;
	}
	if (m_messageCc) {
		delete m_messageCc;
		m_messageCc = NULL;
	}
	if (m_messageOriginalCc) {
		delete m_messageOriginalCc;
		m_messageOriginalCc = NULL;
	}
	if (m_messageBcc) {
		delete m_messageBcc;
		m_messageBcc = NULL;
	}
	if (m_messageOriginalBcc) {
		delete m_messageOriginalBcc;
		m_messageOriginalBcc = NULL;
	}
	if (m_messageReplyTo) {
		delete m_messageReplyTo;
		m_messageReplyTo = NULL;
	}
	if (m_messageOriginalReplyTo) {
		delete m_messageOriginalReplyTo;
		m_messageOriginalReplyTo = NULL;
	}
	if (m_messageInReplyTo) {
		delete m_messageInReplyTo;
		m_messageInReplyTo = NULL;
	}
	if (m_messageReferences) {
		delete m_messageReferences;
		m_messageReferences = NULL;
	}
	if (m_messageSubject) {
		delete m_messageSubject;
		m_messageSubject = NULL;
	}
	if (m_messageOriginalSubject) {
		delete m_messageOriginalSubject;
		m_messageOriginalSubject = NULL;
	}
	if (m_messageSentDate) {
		delete m_messageSentDate;
		m_messageSentDate = NULL;
	}
	if (m_messageReceiveDate) {
		delete m_messageReceiveDate;
		m_messageReceiveDate = NULL;
	}
	if (m_messagePreviewBody) {
		delete m_messagePreviewBody;
		m_messagePreviewBody = NULL;
	}
	if (m_partOriginalHeader) {
		delete m_partOriginalHeader;
		m_partOriginalHeader = NULL;
	}
	if (m_partMimeType) {
		delete m_partMimeType;
		m_partMimeType = NULL;
	}
	if (m_partCharset) {
		delete m_partCharset;
		m_partCharset = NULL;
	}
	if (m_partEncoding) {
		delete m_partEncoding;
		m_partEncoding = NULL;
	}
	if (m_partFileName) {
		delete m_partFileName;
		m_partFileName = NULL;
	}
	if (m_partCid) {
		delete m_partCid;
		m_partCid = NULL;
	}
	if (m_partSection) {
		delete m_partSection;
		m_partSection = NULL;
	}
	if (m_partFilePath) {
		delete m_partFilePath;
		m_partFilePath = NULL;
	}
	if (m_sourcePath) {
		delete m_sourcePath;
		m_sourcePath = NULL;
	}
	if (m_messageDirectory) {
		delete m_messageDirectory;
		m_messageDirectory = NULL;
	}
	if (m_partFile) {
		delete m_partFile;
		m_partFile = NULL;
	}
}

RequestAttachmentAdd::~RequestAttachmentAdd()
{
	ClearParameter();
}

int RequestAttachmentAdd::UpdateMessageSize(SqliteDatabase *db, SceInt64 messageSize, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessageSize(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_messageMessageId);
	stmt->BindInt(":MessageSize", messageSize);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentAdd::UpdateDraftPartsDownloadedFlag(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateDraftPartsDownloadedFlag(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":DownloadedFlag", m_partDownloadedFlag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentAdd::UpdateMessageDownloadedFlag(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(),
				       SqlQuery::UpdateMessageDownloadedAndAttachmentCount(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":AttachmentCount", m_messageAttachmentCount);
	stmt->BindInt(":DownloadedFlag", m_messageDownloadedFlag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentAdd::UpdateDraftPartDownloadedFlag(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(),
				       SqlQuery::UpdateDraftPartDownloadedFlagByIndex(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_partMessageId);
	stmt->BindInt(":PartIndex", m_partIndex);
	stmt->BindInt(":DownloadedFlag", m_partDownloadedFlag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentAdd::DeleteAttachmentPart(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteMessagePart(6));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_partAccountId);
	stmt->BindInt(":FolderID", m_partFolderId);
	stmt->BindInt(":MessageID", m_partMessageId);
	stmt->BindInt(":PartIndex", m_partIndex);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentAdd::CopyAttachmentFile()
{
	IbisFile *sourceFile = new IbisFile(m_sourcePath->GetString(), true);
	IbisInputStream *input =
		new BufferedInputStream(new FileInputStream(sourceFile, false), 0, true);
	IbisFile *destFile = new IbisFile(m_partFilePath->GetString(), false);
	destFile->Delete();
	IbisOutputStream *output = new BufferedOutputStream(new FileOutputStream(destFile), true);
	char buffer[256];
	int length;
	do {
		length = input->Read(buffer, 0, sizeof(buffer));
		if (length <= 0)
			break;
		int offset = 0;
		while (offset < length) {
			int written = output->Write(buffer, offset, length - offset);
			if (written <= 0) {
				length = written;
				break;
			}
			offset += written;
		}
	} while (length > 0);
	output->Close();
	input->Close();
	delete output;
	delete input;
	delete sourceFile;
	return length;
}

int RequestAttachmentAdd::InsertMessagePart(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertMessagePart(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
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
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

__attribute__((noinline)) void RequestAttachmentAdd::MakePartFilePath()
{
	StringBase *path = new StringBase(m_messageDirectory);
	char name[32];
	sceClibSnprintf(name, sizeof(name), "/%02d.Part.%d.dat", m_messageMessageId % 100, m_partIndex);
	path->Append(name, -1);
	if (m_partFile)
		delete m_partFile;
	m_partFile = path;
}

int RequestAttachmentAdd::MakeMessageDirectory()
{
	char subPath[256];
	sceClibSnprintf(subPath, sizeof(subPath), "message/%02d/%02d", m_messageMessageId / 10000 % 100,
			m_messageMessageId / 100 % 100);
	int ret = 0;
	StringBase *directory = new StringBase(g_env.m_workDir);
	directory->Append(subPath, -1);
	IbisFile *file = new IbisFile(directory->GetString(), false);
	if (!file->Exists() && !file->Mkdirs())
		ret = file->GetLastError();
	if (m_messageDirectory)
		delete m_messageDirectory;
	m_messageDirectory = directory;
	delete file;
	return ret;
}

int RequestAttachmentAdd::GetMessageInfo(SqliteDatabase *db, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageAccountAttachmentSize());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", messageId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> accountId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> attachmentCount(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> messageSize(rs->GetInt(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		m_accountId = accountId->value;
		m_attachmentCount = attachmentCount->value;
		m_messageSize = messageSize->value;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestAttachmentAdd::Execute(EventListener *listener)
{
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 206);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 212);
		return false;
	}
	if (GetMessageInfo(db.operator->(), m_messageId) != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A95, 0, NULL, REQUEST_SOURCE, 221);
		return false;
	}
	IbisFile *file = new IbisFile(SceEmailEngine_350598E0(SceEmailEngine_56C70B77(m_attachment)), true);
	if (!file->Exists()) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A41, 0, NULL, REQUEST_SOURCE, 229);
		delete file;
		return false;
	}
	if (file->GetTotalSize() == 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A41, 0, NULL, REQUEST_SOURCE, 235);
		delete file;
		return false;
	}
	if (g_env.m_maxAttachmentSize < file->GetTotalSize()) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AB7, 0, NULL, REQUEST_SOURCE, 242);
		delete file;
		return false;
	}
	SceUInt64 freeSpaceBefore = GetDeviceFreeSpace();
	m_partAccountId = m_accountId;
	m_partFolderId = -4;
	m_partMessageId = m_messageId;
	m_partIndex = m_attachmentCount + 2;
	m_partType = 2;
	m_partOriginalHeader = new StringBase("", -1);
	m_partMimeType = new StringBase(SceEmailEngine_CB4B2DDC(m_attachment));
	m_partCharset = new StringBase("", -1);
	m_partEncoding = new StringBase("base64", -1);
	m_partFileName = new StringBase(SceEmailEngine_B2F60098(m_attachment));
	m_partCid = new StringBase("", -1);
	m_partSection = new StringBase("", -1);
	m_partFilePath = new StringBase("", -1);
	m_sourcePath->Clear();
	m_sourcePath->Append(SceEmailEngine_350598E0(SceEmailEngine_56C70B77(m_attachment)), -1);
	m_messageMessageId = m_messageId;
	int ret = MakeMessageDirectory();
	if (ret < 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 271);
		delete file;
		return false;
	}
	MakePartFilePath();
	m_partFilePath->Clear();
	m_partFilePath->Append(m_partFile);
	m_partDownloadedFlag = 0;
	m_partStatusFlag = 0;
	ret = InsertMessagePart(db.operator->(), 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 283);
		delete file;
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		int error = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  error, 0, NULL, REQUEST_SOURCE, 291);
		delete file;
		return false;
	}
	int copied = CopyAttachmentFile();
	if (copied < 0) {
		if (!db.Get()->BeginTransaction()) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 300);
			delete file;
			return false;
		}
		ret = DeleteAttachmentPart(db.operator->());
		if (ret != 0) {
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 306);
			delete file;
			return false;
		}
		if (!db.Get()->CommitTransaction()) {
			int error = db.Get()->GetLastError();
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  error, 0, NULL, REQUEST_SOURCE, 313);
			delete file;
			return false;
		}
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  copied, 0, NULL, REQUEST_SOURCE, 316);
		delete file;
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 322);
		delete file;
		return false;
	}
	m_partDownloadedFlag = -2;
	ret = UpdateDraftPartDownloadedFlag(db.operator->(), 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 331);
		delete file;
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		int error = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  error, 0, NULL, REQUEST_SOURCE, 339);
		delete file;
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 345);
		delete file;
		return false;
	}
	SceUInt64 freeSpaceAfter = GetDeviceFreeSpace();
	m_messageAttachmentCount = m_attachmentCount + 1;
	m_messageDownloadedFlag = -3;
	ret = UpdateMessageDownloadedFlag(db.operator->(), 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 359);
		delete file;
		return false;
	}
	m_partDownloadedFlag = -3;
	ret = UpdateDraftPartsDownloadedFlag(db.operator->(), 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 367);
		delete file;
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		int error = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  error, 0, NULL, REQUEST_SOURCE, 375);
		delete file;
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 381);
		delete file;
		return false;
	}
	ret = UpdateMessageSize(db.operator->(), m_messageSize + freeSpaceAfter - freeSpaceBefore, 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 389);
		delete file;
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		int error = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  error, 0, NULL, REQUEST_SOURCE, 397);
		delete file;
		return false;
	}
	EmailAttachment *attachment =
		new EmailAttachment(m_partMimeType, m_partFileName, m_partFilePath, m_partIndex);
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), attachment);
	else
		delete attachment;
	delete file;
	return true;
}

bool RequestAttachmentAdd::CheckParameter(EventListener *listener)
{
	int invalid = 0;
	if (m_attachment == NULL) {
		invalid = 1;
	} else {
		if (SceEmailEngine_812E7ADA(SceEmailEngine_B2F60098(m_attachment)) == 0)
			invalid = 2;
		if (SceEmailEngine_812E7ADA(SceEmailEngine_56C70B77(m_attachment)) == 0)
			invalid |= 4;
		if (invalid == 0)
			return false;
	}
	if (listener)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A03, invalid, NULL,
				  REQUEST_SOURCE, 437);
	return true;
}
