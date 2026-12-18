#include "RequestAttachmentDelete.h"
#include "../Data/Attachment.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <libkernel/libkernel.h>
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestAttachmentDelete.cpp")

RequestAttachmentDelete::RequestAttachmentDelete(int sequenceId)
	: EventRequest(sequenceId, 1170, 1170)
{
	m_accountId = 0;
	m_messageId = 0;
	m_attachmentIndex = 0;
	m_attachmentList = NULL;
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
	m_sourcePath = new StringBase();
	m_messageDirectory = NULL;
	m_partFile = NULL;
}

void RequestAttachmentDelete::ClearParameter()
{
	if (m_attachmentList) {
		delete m_attachmentList;
		m_attachmentList = NULL;
	}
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

RequestAttachmentDelete::~RequestAttachmentDelete()
{
	ClearParameter();
}

int RequestAttachmentDelete::UpdateMessageSize(SqliteDatabase *db, SceInt64 messageSize, int mode)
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

int RequestAttachmentDelete::UpdateFollowingPartsDownloadedFlag(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateDraftPartsDownloadedFlagFromIndexNoSpace(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":PartIndex", m_attachmentIndex);
	stmt->BindInt(":DownloadedFlag", m_partDownloadedFlag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentDelete::UpdateMessageDownloadedFlag(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessageDownloadedFlagById(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":DownloadedFlag", m_messageDownloadedFlag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentDelete::DecrementPartIndices(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DecrementPartIndicesFrom(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_partMessageId);
	stmt->BindInt(":PartIndex", m_attachmentIndex);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentDelete::UpdatePartFilePath(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdatePartFilePath(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_partMessageId);
	stmt->BindInt(":PartIndex", m_partIndex);
	stmt->BindText(":FilePath", m_partFilePath->GetString());
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

__attribute__((noinline)) void RequestAttachmentDelete::MakePartFilePath()
{
	StringBase *path = new StringBase(m_messageDirectory);
	char name[32];
	sceClibSnprintf(name, sizeof(name), "/%02d.Part.%d.dat", m_messageMessageId % 100, m_partIndex);
	path->Append(name, -1);
	if (m_partFile)
		delete m_partFile;
	m_partFile = path;
}

int RequestAttachmentDelete::MakeMessageDirectory()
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

int RequestAttachmentDelete::GetFollowingAttachments(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectPartsFromIndex());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_partMessageId);
	stmt->BindInt(":PartIndex", m_attachmentIndex);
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
	while (rs->Next(&ret)) {
		IbisAutoPtr<StringBase> mimeType(rs->GetString(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> fileName(rs->GetString(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> filePath(rs->GetString(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> partIndex(rs->GetInt(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		EmailAttachment *attachment =
			new EmailAttachment(new StringBase(mimeType->GetString(), -1),
					    new StringBase(fileName->GetString(), -1),
					    new StringBase(filePath->GetString(), -1), partIndex->value);
		m_attachmentList->Add(attachment);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestAttachmentDelete::UpdateAttachmentCount(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessageAttachmentCount(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_partMessageId);
	stmt->BindInt(":AttachmentCount", m_attachmentCount);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentDelete::DeleteAttachmentPart(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteDraftPartByIndex(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_partMessageId);
	stmt->BindInt(":PartIndex", m_attachmentIndex);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentDelete::UpdatePartsDownloadedFlag(SqliteDatabase *db, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateDraftPartsDownloadedFlagFromIndex(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":PartIndex", m_attachmentIndex);
	stmt->BindInt(":DownloadedFlag", m_partDownloadedFlag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAttachmentDelete::GetPartFilePath(SqliteDatabase *db)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectPartFilePath());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":PartIndex", m_attachmentIndex);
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
		IbisAutoPtr<StringBase> filePath(rs->GetString(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		m_partFilePath = new StringBase(filePath->GetString(), -1);
	} else {
		ret = -1;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestAttachmentDelete::GetMessageInfo(SqliteDatabase *db, int messageId)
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

bool RequestAttachmentDelete::Execute(EventListener *listener)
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 211);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 217);
		return false;
	}
	if (GetMessageInfo(db.operator->(), m_messageId) != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A95, 0, NULL, REQUEST_SOURCE, 226);
		return false;
	}
	if (GetPartFilePath(db.operator->()) != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AA0, 0, NULL, REQUEST_SOURCE, 234);
		return false;
	}
	IbisFile *file = new IbisFile(m_partFilePath->GetString(), false);
	if (!file->Exists()) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A41, 0, NULL, REQUEST_SOURCE, 240);
		delete file;
		return false;
	}
	SceUInt64 freeSpaceBefore = GetDeviceFreeSpace();
	m_partDownloadedFlag = -3;
	int ret = UpdatePartsDownloadedFlag(db.operator->(), 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 252);
		delete file;
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		int error = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  error, 0, NULL, REQUEST_SOURCE, 260);
		delete file;
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 266);
		delete file;
		return false;
	}
	if (!file->Delete()) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A41, 0, NULL, REQUEST_SOURCE, 273);
		delete file;
		return false;
	}
	m_partMessageId = m_messageId;
	ret = DeleteAttachmentPart(db.operator->(), 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 282);
		delete file;
		return false;
	}
	--m_attachmentCount;
	ret = UpdateAttachmentCount(db.operator->(), 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 291);
		delete file;
		return false;
	}
	m_attachmentList = new IbisPointerVector<EmailAttachment>(false, true);
	if (GetFollowingAttachments(db.operator->()) != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AA0, 0, NULL, REQUEST_SOURCE, 301);
		delete file;
		return false;
	}
	m_messageMessageId = m_messageId;
	for (int i = 0; i < m_attachmentList->GetCount(); ++i) {
		IbisFile *partFile = new IbisFile(
			m_attachmentList->GetAt(i)->filePath->GetString(), false);
		ret = MakeMessageDirectory();
		if (ret < 0) {
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 314);
			delete file;
			return false;
		}
		m_partIndex = m_attachmentList->GetAt(i)->partIndex - 1;
		MakePartFilePath();
		ret = partFile->RenameTo(m_partFile->GetString());
		if (ret < 0) {
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 324);
			delete file;
			return false;
		}
		EmailAttachment *attachment = m_attachmentList->GetAt(i);
		if (attachment->filePath) {
			delete attachment->filePath;
			attachment->filePath = NULL;
		}
		attachment->filePath = new StringBase(m_partFile);
		m_attachmentList->GetAt(i)->partIndex = m_partIndex;
		++m_partIndex;
		m_partFilePath->Clear();
		m_partFilePath->Append(m_partFile);
		ret = UpdatePartFilePath(db.operator->(), 0);
		if (ret != 0) {
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 339);
			delete file;
			return false;
		}
		delete partFile;
	}
	if (m_attachmentList->GetCount() > 0) {
		ret = DecrementPartIndices(db.operator->(), 0);
		if (ret != 0) {
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 350);
			delete file;
			return false;
		}
	}
	if (!db.Get()->CommitTransaction()) {
		int error = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  error, 0, NULL, REQUEST_SOURCE, 359);
		delete file;
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 365);
		delete file;
		return false;
	}
	m_messageDownloadedFlag = -3;
	ret = UpdateMessageDownloadedFlag(db.operator->(), 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 374);
		delete file;
		return false;
	}
	if (m_attachmentList->GetCount() > 0) {
		m_partDownloadedFlag = -3;
		ret = UpdateFollowingPartsDownloadedFlag(db.operator->(), 0);
		if (ret != 0) {
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 384);
			delete file;
			return false;
		}
	}
	if (!db.Get()->CommitTransaction()) {
		int error = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  error, 0, NULL, REQUEST_SOURCE, 393);
		delete file;
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 399);
		delete file;
		return false;
	}
	SceUInt64 freeSpaceAfter = GetDeviceFreeSpace();
	ret = UpdateMessageSize(db.operator->(), m_messageSize - (freeSpaceBefore - freeSpaceAfter), 0);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 412);
		delete file;
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		int error = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  error, 0, NULL, REQUEST_SOURCE, 420);
		delete file;
		return false;
	}
	IbisPointerVector<EmailAttachment> *attachments = new IbisPointerVector<EmailAttachment>(false, true);
	for (int i = 0; i < m_attachmentList->GetCount(); ++i) {
		EmailAttachment *attachment = m_attachmentList->GetAt(i);
		if (attachment)
			attachments->Add(new EmailAttachment(attachment));
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), new IbisList(reinterpret_cast<IbisVector *>(attachments)));
	delete file;
	return true;
}

bool RequestAttachmentDelete::CheckParameter(EventListener *listener)
{
	return false;
}
