#include "RequestMessagePartFileDownloadImap.h"
#include "../Data/Folder.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/MailReceiveManager.h"
#include "../Protocol/IMAPMailDownloadManager.h"
#include "../Protocol/ReceiveClientBase.h"
#include "../Utility/CharsetConverter.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/Mutex.h"
#include "PRXMain.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"

RequestMessagePartFileDownloadImap::RequestMessagePartFileDownloadImap(int sequenceId)
	: EventRequest(sequenceId, 1260, 1267)
	, m_accountId(0)
	, m_folderId(-6)
	, m_messageId(-1)
	, m_partIndex(0)
	, m_listener(NULL)
{
}

RequestMessagePartFileDownloadImap::~RequestMessagePartFileDownloadImap()
{
}

void RequestMessagePartFileDownloadImap::ClearParameter()
{
}

int RequestMessagePartFileDownloadImap::UpdateDownloadedFlag(SqliteDatabase *db, int flag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessagePartDownloadedFlag(1));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":PartIndex", m_partIndex);
	stmt->BindInt(":DownloadedFlag", flag);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return ret < 0 ? ret : 0;
}

int RequestMessagePartFileDownloadImap::GetAttachmentSections(SqliteDatabase *db,
							      IbisPointerVector<StringBase> *sections)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageParts(3));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":Type", 3);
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
		IbisAutoPtr<StringBase> section(rs->GetString(11, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		sections->Add(new StringBase(section->GetString(), -1));
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestMessagePartFileDownloadImap::DownloadPart(SqliteDatabase *db, EmailFolder *folder,
						     int uid, int type, const char *section,
						     const char *path, const char *encoding,
						     const char *charset, int *downloadedFlag, int *error)
{
	if (folder->flags & 1) {
		*error = 0;
		return false;
	}

	const char *mailbox = folder->folderPath ? folder->folderPath->GetString() : NULL;
	int ret = 0;
	IbisAutoPtr<ImapStatusResult> status;
	{
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		if (g_env.m_receiveManager != NULL)
			status.Reset(g_env.m_receiveManager->GetImapFolderStatus(m_accountId, mailbox, "UIDVALIDITY", &ret));
		else
			ret = 0x80106A1D;
	}
	if (ret != 0) {
		*error = ret;
		return false;
	}
	if (status.Get() == NULL || status->uidValidity == NULL) {
		*error = 0x80106A10;
		return false;
	}
	if (email_strcasecmp(status->uidValidity->GetString(),
			     folder->folderUid ? folder->folderUid->GetString() : NULL) != 0) {
		*error = 0x80106AAC;
		return false;
	}

	IbisAutoPtr<ImapSelectResult> selection;
	{
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		if (g_env.m_receiveManager != NULL)
			selection.Reset(g_env.m_receiveManager->SelectImapFolder(m_accountId, mailbox, &ret));
		else
			ret = 0x80106A1D;
	}
	if (ret != 0) {
		*error = ret;
		return false;
	}
	if (selection.Get() == NULL) {
		*error = 0x80106A92;
		return false;
	}

	IbisAutoPtr<IbisFile> file(new IbisFile(path, false));
	if (file->Exists())
		file->Delete();
	IbisAutoPtr<IbisPointerVector<StringBase> > sections(new IbisPointerVector<StringBase>(false, true));
	if (type == 0) {
		ret = GetAttachmentSections(db, sections.Get());
		if (ret != 0) {
			*error = ret;
			return false;
		}
	}

	IbisAutoPtr<ReceiveClientBase> client(g_env.m_receiveManager->CreateReceiveClient(m_accountId, 0, &ret));
	if (ret < 0) {
		*error = ret;
		return false;
	}
	IbisAutoPtr<StringBase> messageUid(StringBase::ValueOf(uid));
	client->SetMessageUid(messageUid->GetString());
	IbisAutoPtr<StringBase> mailboxName(new StringBase(mailbox, -1));
	client->SetMailbox(mailboxName->GetString());
	client->SetRequest(this);
	const char *guessedCharset = NULL;
	ret = static_cast<IMAPMailDownloadManager *>(client.Get())->DownloadPartSections(section, path, encoding, downloadedFlag, m_accountId, type,
					   CharsetConverter::GetCharsetId(charset) == 0,
					   &guessedCharset, sections.Get());
	if (ret < 0) {
		*error = ret;
		return false;
	}
	if (guessedCharset != NULL) {
		if (!db->BeginTransaction()) {
			*error = db->GetLastError();
			return false;
		}
		ret = ReceiveClientBase::UpdatePartCharset(db, m_accountId, m_messageId, m_partIndex, guessedCharset);
		if (ret < 0) {
			db->RollbackTransaction();
			*error = ret;
			return false;
		}
		if (!db->CommitTransaction()) {
			*error = db->GetLastError();
			db->RollbackTransaction();
			return false;
		}
	}
	return true;
}

int RequestMessagePartFileDownloadImap::GetPartInfo(SqliteDatabase *db, int *type,
						   StringBase **section, StringBase **filePath,
						   StringBase **encoding, StringBase **charset)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageParts(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
	stmt->BindInt(":MessageID", m_messageId);
	stmt->BindInt(":PartIndex", m_partIndex);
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
		IbisAutoPtr<IbisInteger> partType(rs->GetInt(4, &ret));
		IbisAutoPtr<StringBase> partEncoding(rs->GetString(8, &ret));
		IbisAutoPtr<StringBase> partSection(rs->GetString(11, &ret));
		IbisAutoPtr<StringBase> partFilePath(rs->GetString(12, &ret));
		IbisAutoPtr<StringBase> partCharset(rs->GetString(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		*type = partType->value;
		*encoding = new StringBase(partEncoding->GetString(), -1);
		*section = new StringBase(partSection->GetString(), -1);
		*filePath = new StringBase(partFilePath->GetString(), -1);
		*charset = new StringBase(partCharset->GetString(), -1);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestMessagePartFileDownloadImap::GetMessageUid(SqliteDatabase *db, int *uid)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectMessageById);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", m_messageId);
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
		IbisAutoPtr<IbisInteger> value(rs->GetInt(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		*uid = value->value;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestMessagePartFileDownloadImap::GetFolder(SqliteDatabase *db, EmailFolder *folder)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderById());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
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
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> uid(rs->GetString(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> name(rs->GetString(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> parentId(rs->GetInt(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> path(rs->GetString(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> unreadCountDisplayFlag(rs->GetInt(6, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> flags(rs->GetInt(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		folder->accountId = m_accountId;
		folder->folderId = id->value;
		folder->SetFolderUid(uid->GetString(), uid->GetLength());
		folder->SetFolderName(name->GetString(), name->GetLength());
		folder->parentId = parentId->value;
		folder->SetFolderPath(path->GetString(), path->GetLength());
		folder->unreadCount = unreadCount->value;
		folder->unreadCountDisplayFlag = unreadCountDisplayFlag->value;
		folder->flags = flags->value;
	} else {
		ret = 0x80106A92;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestMessagePartFileDownloadImap::CheckParameter(EventListener *listener)
{
	return false;
}

void RequestMessagePartFileDownloadImap::OnSocketEvent(int event)
{
	if (event > 1) {
		if (event <= 2) {
			if (m_listener)
				m_listener->OnSuccess(m_eventRequest, 1264, NULL);
		} else if (event <= 3) {
			if (m_listener)
				m_listener->OnSuccess(m_eventRequest, 1265, NULL);
		}
	} else if (event >= 0) {
		if (event <= 0) {
			if (m_listener)
				m_listener->OnSuccess(m_eventRequest, 1262, NULL);
		} else if (m_listener) {
			m_listener->OnSuccess(m_eventRequest, 1263, NULL);
		}
	}
}

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessagePartFileDownloadImap.cpp")

bool RequestMessagePartFileDownloadImap::Execute(EventListener *listener)
{
	if (listener)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener)) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A03, 0, NULL, REQUEST_SOURCE, 77);
		return false;
	}

	m_listener = listener;
	int ret = 0;
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 89);
		return false;
	}
	bool enabled = IsEnabledAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 97);
		return false;
	}
	if (!enabled) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, REQUEST_SOURCE, 101);
		return false;
	}
	bool imap = IsImapAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 109);
		return false;
	}
	if (!imap) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A96, 0, NULL, REQUEST_SOURCE, 114);
		return false;
	}

	IbisAutoPtr<EmailFolder> folder(new EmailFolder());
	ret = GetFolder(db.operator->(), folder.Get());
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 124);
		return false;
	}
	ret = CheckMessageExists(db.operator->(), m_accountId, m_folderId, m_messageId);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 132);
		return false;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), db.Get()->GetLastError(),
					  0, NULL, REQUEST_SOURCE, 139);
		return false;
	}
	ret = UpdateDownloadedFlag(db.operator->(), -2);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 148);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 154);
		return false;
	}

	int uid = 0;
	ret = GetMessageUid(db.operator->(), &uid);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 163);
		return false;
	}
	int type = 2;
	IbisAutoPtr<StringBase> section;
	IbisAutoPtr<StringBase> path;
	IbisAutoPtr<StringBase> encoding;
	IbisAutoPtr<StringBase> charset;
	ret = GetPartInfo(db.operator->(), &type, section.GetAddress(), path.GetAddress(),
			  encoding.GetAddress(), charset.GetAddress());
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 177);
		return false;
	}
	ret = AcquireReceiveConnection(db.operator->(), m_accountId, listener, this);
	if (ret != 0)
		return false;

	int error = 0;
	int downloadedFlag = 1;
	if (!DownloadPart(db.operator->(), folder.Get(), uid, type, section->GetString(), path->GetString(),
			  encoding->GetString(), charset->GetString(), &downloadedFlag, &error)) {
		if (error != 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), error, 0, NULL,
						  REQUEST_SOURCE, 197);
			return false;
		}
		if (listener)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
		return true;
	}
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), db.Get()->GetLastError(),
					  0, NULL, REQUEST_SOURCE, 210);
		return false;
	}
	ret = UpdateDownloadedFlag(db.operator->(), downloadedFlag);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 219);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 225);
		return false;
	}
	ret = DeletePopOverflowMessages(0, m_accountId, listener, 1268, NULL, db.operator->());
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 233);
		return ret != 0;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}
