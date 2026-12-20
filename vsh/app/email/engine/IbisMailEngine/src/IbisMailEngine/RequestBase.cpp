#include "RequestBase.h"
#include "EventRequest.h"
#include "../Protocol/MailReceiveManager.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Mutex.h"
#include "../Utility/Thread.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Date.h"
#include "../Utility/File.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include "../Utility/CharsetConverter.h"
#include "../Data/Account.h"
#include "../Data/SmtpInfo.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessagePart.h"
#include "../Data/MessagePartInfo.h"
#include "../Data/MessageStatus.h"
#include "EventResultBase.h"
#include "WorkerThread.h"
#include "../Utility/List.h"
#include "PRXMain.h"
#include <stddef.h>

#define REQUEST_BASE_FILE EMAIL_ENGINE_SOURCE("RequestBase.cpp")

static int s_connectedAccountId = -1;
static int s_connectionCount;

RequestBase::RequestBase()
{
	m_active = true;
	m_connected = false;
}

RequestBase::~RequestBase()
{
}

void RequestBase::ReleaseReceiveConnection()
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (m_connected) {
		if (--s_connectionCount == 0) {
			if (g_env.m_receiveManager && g_env.m_receiveManager->GetProtocolType() == 1)
				g_env.m_receiveManager->Disconnect();
			s_connectedAccountId = -1;
		}
		m_connected = false;
	}
}

int RequestBase::ConnectReceiveServer(int accountId, int protocol, const char *host, int port,
				      const char *user, const char *password,
				      const char *pathPrefix, int useSsl, int authType, int eventId,
				      EventListener *listener, SocketEventListener *socketListener)
{
	if (g_env.m_receiveManager == NULL) {
		MailReceiveManager *manager = new MailReceiveManager();
		if (manager == NULL) {
			if (listener)
				listener->OnError(m_eventRequest, eventId, 0x80106A04, 0, NULL,
						  REQUEST_BASE_FILE, 153);
			return 0x80106A04;
		}
		if (g_env.m_receiveManager)
			delete g_env.m_receiveManager;
		g_env.m_receiveManager = manager;
	} else {
		g_env.m_receiveManager->Disconnect();
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, eventId);
		return 0x80106A02;
	}
	int ret = g_env.m_receiveManager->Connect(accountId, host, protocol, port, user, password,
						  pathPrefix, useSsl, 0, authType, socketListener);
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, eventId);
		return 0x80106A02;
	}
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, eventId, ret, 0,
					  g_env.m_receiveManager->GetServerMessage(), REQUEST_BASE_FILE,
					  188);
		return ret;
	}
	return 0;
}

int RequestBase::AcquireReceiveConnection(SqliteDatabase *db, int accountId, int eventId,
					  EventListener *listener,
					  SocketEventListener *socketListener)
{
	int ret = 0;
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (IsCanceled(true)) {
		if (listener)
			listener->OnCancel(m_eventRequest, eventId);
		return 0x80106A02;
	}
	while (s_connectedAccountId != -1 && s_connectedAccountId != accountId) {
		g_env.m_receiveProtocolMutex->Unlock();
		IbisThread::Sleep(10);
		g_env.m_receiveProtocolMutex->Lock();
		if (IsCanceled(true)) {
			if (listener)
				listener->OnCancel(m_eventRequest, eventId);
			return 0x80106A02;
		}
	}
	MailReceiveManager *manager = g_env.m_receiveManager;
	if (manager == NULL || !manager->IsConnected(accountId)) {
		EmailAccount *account = GetAccountDetail(db, accountId, &ret);
		if (ret != 0) {
			if (m_eventRequest && listener)
				listener->OnError(m_eventRequest, eventId, ret, 0, NULL,
						  REQUEST_BASE_FILE, 96);
			delete account;
			return ret;
		}
		ret = ConnectReceiveServer(accountId, account->type, account->hostName->GetString(),
					     account->port, account->userId->GetString(),
					     account->password->GetString(),
					     account->address->GetString(), account->useSSL,
					     account->authType, eventId, listener, socketListener);
		if (ret != 0) {
			delete account;
			return ret;
		}
		delete account;
	}
	if (!m_connected) {
		m_connected = true;
		s_connectedAccountId = accountId;
		++s_connectionCount;
	}
	return ret;
}

EmailAccount *RequestBase::GetAccountDetail(SqliteDatabase *db, int accountId, int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountDetail());
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return NULL;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		*outError = ret;
		db->Unlock();
		return NULL;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		*outError = 0x80106A04;
		db->Unlock();
		return NULL;
	}
	EmailAccount *account = new EmailAccount();
	if (rs->Next(&ret)) {
		do {
			IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<IbisInteger> enable(rs->GetInt(1, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<IbisInteger> type(rs->GetInt(2, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<StringBase> accountName(rs->GetString(3, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<StringBase> name(rs->GetString(4, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<StringBase> address(rs->GetString(5, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<StringBase> hostName(rs->GetString(6, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<IbisInteger> port(rs->GetInt(7, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<StringBase> userId(rs->GetString(8, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<StringBase> password(rs->GetString(9, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<IbisInteger> useSSL(rs->GetInt(10, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<IbisInteger> authType(rs->GetInt(11, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<IbisInteger> viewOrder(rs->GetInt(12, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(13, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<IbisInteger> primarySmtpId(rs->GetInt(14, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<IbisInteger> leaveMessageFlag(rs->GetInt(15, &ret));
			if (ret != 0)
				break;
			IbisAutoPtr<StringBase> imapPathPrefix(rs->GetString(16, &ret));
			if (ret != 0)
				break;

			account->accountId = id->value;
			switch (enable->value) {
			case 0:
				account->enable = 0;
				break;
			case -1:
				account->enable = -1;
				break;
			default:
				account->enable = 1;
				break;
			}
			switch (type->value) {
			case 0:
			case 1:
				account->type = type->value;
				break;
			default:
				account->type = -1;
				break;
			}
			account->SetAccountName(accountName->GetString());
			account->SetName(name->GetString());
			account->SetAddress(address->GetString());
			account->SetHostName(hostName->GetString());
			account->port = port->value;
			account->SetUserId(userId->GetString());
			account->SetPassword(password->GetString());
			switch (useSSL->value) {
			case 0:
			case 1:
			case 2:
				account->useSSL = useSSL->value;
				break;
			default:
				account->useSSL = -1;
				break;
			}
			switch (authType->value) {
			case 1:
			case 2:
			case 3:
			case 4:
			case 5:
			case 6:
				account->authType = authType->value;
				break;
			default:
				account->authType = -1;
				break;
			}
			account->viewOrder = viewOrder->value;
			account->unreadCount = unreadCount->value;
			account->primarySmtpId = primarySmtpId->value;
			account->leaveMessageFlag = leaveMessageFlag->value;
			account->SetImapPathPrefix(imapPathPrefix->GetString());
		} while (0);
	}
	if (rs->GetRowCount() == 0)
		ret = 0x80106A91;
	stmt->Close();
	db->Unlock();
	*outError = ret;
	if (ret != 0) {
		delete account;
		return NULL;
	}
	return account;
}

int RequestBase::GetMessageParts(SqliteDatabase *db, int accountId, int folderId, int messageId,
				 IbisVector *parts)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessagePartSummaries());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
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
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> partIndex(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> type(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> fileName(rs->GetString(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> mimeType(rs->GetString(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> filePath(rs->GetString(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> downloadedFlag(rs->GetInt(5, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> contentId(rs->GetString(6, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> charset(rs->GetString(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		EmailMessagePart *part = new EmailMessagePart();
		part->accountId = accountId;
		part->folderId = folderId;
		part->messageId = messageId;
		part->partId = partIndex->value;
		part->type = type->value;
		part->SetFileName(fileName->GetString());
		part->SetContentType(mimeType->GetString());
		part->SetFilePath(filePath->GetString());
		part->SetContentId(contentId->GetString());
		part->SetCharset(charset->GetString());
		switch (downloadedFlag->value) {
		case 1:
			part->downloadStatus = 1;
			break;
		case -1:
			part->downloadStatus = -1;
			break;
		case -2:
			part->downloadStatus = -2;
			break;
		case -3:
			part->downloadStatus = -3;
			break;
		default:
			part->downloadStatus = 0;
			break;
		}
		parts->Add(part);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::DeleteTask(SqliteDatabase *db, StringBase *taskId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteTaskById());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":Prameter7", taskId->GetString());
	ret = stmt->ExecuteUpdate();
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

StringBase *RequestBase::GetMhtmlPath(int messageId)
{
	return EmailMessage::BuildMhtmlPath(messageId);
}

int RequestBase::DeleteMhtmlFile(int messageId)
{
	StringBase *path = EmailMessage::BuildMhtmlPath(messageId);
	if (path == NULL)
		return 0x80106A04;
	IbisFile *file = new IbisFile(path->GetString(), false);
	if (file == NULL) {
		delete path;
		return 0x80106A04;
	}
	if (file->Exists())
		file->Delete();
	delete file;
	delete path;
	return 0;
}

int RequestBase::DeleteMessagePartFiles(SqliteDatabase *db, int accountId, int folderId,
					int messageId)
{
	db->Lock();
	int ret = DeleteMhtmlFile(messageId);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectPartFilePaths(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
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
		IbisAutoPtr<StringBase> path(rs->GetString(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisFile> file(new IbisFile(path->GetString(), false));
		if (file->Exists() && file->Delete())
			continue;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::DeleteMessagePartFiles(SqliteDatabase *db, int accountId, int folderId,
					StringBase *messageIds)
{
	db->Lock();
	int ret = DeleteMhtmlFile(email_atoi(messageIds->GetString()));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	StringBase *query = new StringBase(SqlQuery::SelectPartFilePaths(3), -1);
	IbisAutoPtr<StringBase> sql(query->Replace(":MessageID", messageIds->GetString()));
	delete query;
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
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
		IbisAutoPtr<StringBase> path(rs->GetString(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisFile> file(new IbisFile(path->GetString(), false));
		if (!file->Exists())
			continue;
		if (file->Delete())
			continue;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::DeleteMessagePart(SqliteDatabase *db, int accountId, int folderId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteMessagePart(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestBase::DeleteMessagePart(SqliteDatabase *db, int accountId, int folderId, StringBase *messageIds)
{
	StringBase *query = new StringBase(SqlQuery::DeleteMessagePart(5), -1);
	IbisAutoPtr<StringBase> sql(query->Replace(":MessageID", messageIds->GetString()));
	delete query;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestBase::DeleteMessage(SqliteDatabase *db, int accountId, int folderId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteMessageList(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestBase::DeleteMessage(SqliteDatabase *db, int accountId, int folderId, StringBase *messageIds)
{
	StringBase *query = new StringBase(SqlQuery::DeleteMessageList(5), -1);
	IbisAutoPtr<StringBase> sql(query->Replace(":MessageID", messageIds->GetString()));
	delete query;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestBase::DeleteReceivedUids(SqliteDatabase *db, int accountId)
{
	IbisAutoPtr<StringBase> sql(new StringBase(SqlQuery::DeleteReceivedUidList(0), -1));
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestBase::DeleteReceivedUid(SqliteDatabase *db, int accountId, int folderId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteReceivedUidList(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":MessageID", messageId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestBase::DeleteReceivedUid(SqliteDatabase *db, int accountId, int folderId,
				   StringBase *messageIds)
{
	StringBase *query = new StringBase(SqlQuery::DeleteReceivedUidList(3), -1);
	IbisAutoPtr<StringBase> sql(query->Replace(":MessageID", messageIds->GetString()));
	delete query;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestBase::UpdateMessageUid(SqliteDatabase *db, int accountId, int folderId, int messageId,
				  StringBase *messageUid)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlUpdateMessageUid);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindText(":MessageUID", messageUid->GetString());
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

bool RequestBase::IsImapAccount(SqliteDatabase *db, int accountId, int *outError)
{
	bool isImap = true;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountType());
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return isImap;
	}
	stmt->BindInt(":AccountID", accountId);
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		*outError = ret;
		db->Unlock();
		return isImap;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		*outError = 0x80106A04;
		db->Unlock();
		return isImap;
	}
	ret = 0;
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> type(rs->GetInt(0, &ret));
		if (ret != 0) {
			*outError = ret;
			stmt->Close();
			db->Unlock();
			return isImap;
		}
		isImap = type->value == 0;
	}
	*outError = ret;
	stmt->Close();
	db->Unlock();
	return isImap;
}

int RequestBase::UpdateMessageStatusFlag(SqliteDatabase *db, int messageId, int statusFlag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessageListStatusFlag());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":StatusFlag", statusFlag);
	ret = stmt->ExecuteUpdate();
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

int RequestBase::UpdateMessagePartStatusFlag(SqliteDatabase *db, int messageId, int statusFlag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessagePartStatusFlag());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":StatusFlag", statusFlag);
	ret = stmt->ExecuteUpdate();
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

bool RequestBase::IsNonGmailTrash(int flag, StringBase *hostName, int folderType)
{
	if (folderType != -4)
		return false;
	if (flag != 0)
		return false;
	if (hostName != NULL && email_strcmp(hostName->GetString(), "imap.gmail.com") == 0)
		return false;
	return true;
}

int RequestBase::DeleteTask(SqliteDatabase *db, int taskId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteTaskById());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":TaskID", taskId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::GetTask(SqliteDatabase *db, int taskId, TaskRecord *task, bool remove)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = 0;
	if (taskId > 0) {
		db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectTasks(4));
		if (ret < 0) {
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> taskIdText(StringBase::ValueOf(taskId));
		stmt->BindText(":Prameter7", taskIdText->GetString());
	} else {
		db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectTasks(5));
		if (ret < 0) {
			db->Unlock();
			return ret;
		}
	}
	IbisAutoPtr<SqliteResultSet> rs;
	if (stmt->ExecuteQuery(rs.GetAddress()) != 0) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (!rs->Next(&ret)) {
		stmt->Close();
		db->Unlock();
		return 0;
	}
	IbisAutoPtr<IbisInteger> taskIdValue(rs->GetInt(0, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<IbisInteger> accountId(rs->GetInt(1, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<IbisInteger> sequenceId(rs->GetInt(2, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<IbisInteger> type(rs->GetInt(3, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<IbisInteger> process(rs->GetInt(4, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter1(rs->GetString(5, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter2(rs->GetString(6, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter3(rs->GetString(7, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter4(rs->GetString(8, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter5(rs->GetString(9, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter6(rs->GetString(10, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter7(rs->GetString(11, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter8(rs->GetString(12, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter9(rs->GetString(13, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<StringBase> prameter10(rs->GetString(14, &ret));
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	task->taskId = taskIdValue->value;
	task->accountId = accountId->value;
	task->sequenceId = sequenceId->value;
	task->type = type->value;
	task->process = process->value;
	task->params[0] = prameter1.Release();
	task->params[1] = prameter2.Release();
	task->params[2] = prameter3.Release();
	task->params[3] = prameter4.Release();
	task->params[4] = prameter5.Release();
	task->params[5] = prameter6.Release();
	task->params[6] = prameter7.Release();
	task->params[7] = prameter8.Release();
	task->params[8] = prameter9.Release();
	task->params[9] = prameter10.Release();
	stmt->Close();
	if (remove)
		ret = DeleteTask(db, task->taskId);
	db->Unlock();
	return 0;
}

bool RequestBase::IsSameString(StringBase *left, StringBase *right)
{
	bool same = false;
	if (((left == NULL || left->IsEmpty()) && (right == NULL || right->IsEmpty())) ||
	    (left != NULL && left->Equals(right)))
		same = true;
	return same;
}

TaskRecord *RequestBase::MergeTask(TaskRecord *existing, TaskRecord *update)
{
	if (existing->accountId == update->accountId &&
	    IsSameString(existing->params[0], update->params[3]) &&
	    IsSameString(existing->params[1], update->params[4]) &&
	    IsSameString(existing->params[2], update->params[5]) &&
	    IsSameString(existing->params[6], update->params[6]) &&
	    IsSameString(existing->params[8], update->params[9]))
		return NULL;
	TaskRecord *task = new TaskRecord();
	task->accountId = update->accountId;
	task->sequenceId = update->sequenceId;
	task->process = update->process;
	task->params[0] = new StringBase(existing->params[0]->GetString(), -1);
	task->params[1] = new StringBase(existing->params[1]->GetString(), -1);
	task->params[2] = new StringBase(existing->params[2]->GetString(), -1);
	task->params[3] = new StringBase(update->params[3]->GetString(), -1);
	task->params[4] = new StringBase(update->params[4]->GetString(), -1);
	task->params[5] = new StringBase(update->params[5]->GetString(), -1);
	task->params[6] = new StringBase(update->params[6]->GetString(), -1);
	task->params[7] = new StringBase(existing->params[7]->GetString(), -1);
	task->params[8] = new StringBase(existing->params[8]->GetString(), -1);
	task->params[9] = new StringBase(update->params[9]->GetString(), -1);
	if (IsSameString(existing->params[0], update->params[3])) {
		if (task->params[1] != NULL && !task->params[1]->IsEmpty()) {
			if (IsSameString(existing->params[8], update->params[9])) {
				delete task;
				return NULL;
			}
			task->type = 0;
			return task;
		}
		delete task;
		return NULL;
	}
	if ((task->params[1] != NULL && !task->params[1]->IsEmpty()) ||
	    (task->params[4] != NULL && !task->params[4]->IsEmpty())) {
		if ((task->params[1] != NULL && !task->params[1]->IsEmpty()) &&
		    (task->params[4] == NULL || task->params[4]->IsEmpty())) {
			StringBase *trashId = StringBase::ValueOf(-6);
			task->type = IsSameString(task->params[3], trashId) ? 4 : 2;
			delete trashId;
		} else if ((task->params[1] == NULL || task->params[1]->IsEmpty()) &&
			   (task->params[4] != NULL && !task->params[4]->IsEmpty())) {
			StringBase *trashId = StringBase::ValueOf(-6);
			task->type = IsSameString(task->params[0], trashId) ? 5 : 3;
			delete trashId;
		} else {
			task->type = 1;
		}
	} else {
		delete task;
		return NULL;
	}
	return task;
}

int RequestBase::UpdateAccountUnreadCount(SqliteDatabase *db, int accountId, bool decrement)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), decrement ?
						       SqlQuery::UpdateAccountUnreadCount(1) :
						       SqlQuery::UpdateAccountUnreadCount(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::GetFolderCount(SqliteDatabase *db, const char *sql, int accountId, int folderId,
				int *outCount)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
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
		IbisInteger *count = rs->GetInt(0, &ret);
		if (ret != 0)
			stmt->Close();
		*outCount = count->value;
		delete count;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::GetSpecialFolderMessageCount(SqliteDatabase *db, int accountId, int *outCount)
{
	return GetFolderCount(db, g_sqlSelectMessageCount, accountId, -3, outCount);
}

int RequestBase::MoveFolderUnreadCount(SqliteDatabase *db, int accountId, int srcFolderId,
				       int dstFolderId)
{
	int ret = 0;
	db->Lock();
	if (srcFolderId != -6) {
		IbisAutoPtr<SqlitePreparedStatement> stmt;
		int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateFolderUnreadCount(1));
		if (err < 0) {
			db->Unlock();
			return err;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":FolderID", srcFolderId);
		ret = stmt->ExecuteUpdate();
		stmt->Close();
		if (ret < 0) {
			db->Unlock();
			return ret;
		}
	}
	if (dstFolderId != -6) {
		IbisAutoPtr<SqlitePreparedStatement> stmt;
		int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateFolderUnreadCount(2));
		if (err < 0) {
			db->Unlock();
			return err;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":FolderID", dstFolderId);
		ret = stmt->ExecuteUpdate();
		stmt->Close();
	}
	db->Unlock();
	return ret;
}

int RequestBase::SetMessageFlag(SqliteDatabase *db, int accountId, int folderId, int messageId,
				bool set)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), set ? SqlQuery::SetMessageFlagBits() :
								 SqlQuery::ClearMessageFlagBits());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":Flag", 256);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::InsertTask(SqliteDatabase *db, const TaskRecord *task)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertTask(1));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", task->accountId);
	stmt->BindInt(":SequenceID", task->sequenceId);
	stmt->BindInt(":Type", task->type);
	stmt->BindInt(":Process", task->process);
	stmt->BindText(":Prameter1", task->params[0]->GetString());
	stmt->BindText(":Prameter2", task->params[1]->GetString());
	stmt->BindText(":Prameter3", task->params[2]->GetString());
	stmt->BindText(":Prameter4", task->params[3]->GetString());
	stmt->BindText(":Prameter5", task->params[4]->GetString());
	stmt->BindText(":Prameter6", task->params[5]->GetString());
	stmt->BindText(":Prameter7", task->params[6]->GetString());
	stmt->BindText(":Prameter8", task->params[7]->GetString());
	stmt->BindText(":Prameter9", task->params[8]->GetString());
	stmt->BindText(":Prameter10", task->params[9]->GetString());
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::GetFolderMessageCount(SqliteDatabase *db, int accountId, int folderId,
				       int *outCount)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderMessageCount());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":DownloadedFlag", -1);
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
		IbisAutoPtr<IbisInteger> count(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		*outCount = count->value;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::GetFolderMessageIds(SqliteDatabase *db, int accountId, int folderId,
				     int *outIds, int maxCount)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderMessageIds());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":DownloadedFlag", -1);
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
	int count = 0;
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> messageId(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		++count;
		*outIds++ = messageId->value;
		if (count >= maxCount)
			break;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::GetMessage(SqliteDatabase *db, int messageId, EmailMessage *message)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectMessageById);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", messageId);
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
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> messageIdValue(rs->GetInt(2, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> uid(rs->GetString(3, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> from(rs->GetString(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> to(rs->GetString(5, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> cc(rs->GetString(6, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> bcc(rs->GetString(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> subject(rs->GetString(8, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> sentDate(rs->GetString(9, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> attachmentCount(rs->GetInt(10, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> previewBody(rs->GetString(11, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> flag(rs->GetInt(12, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> downloadedFlag(rs->GetInt(13, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> statusFlag(rs->GetInt(14, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		message->accountId = accountId->value;
		message->folderId = folderId->value;
		message->SetMessageId(messageIdValue->value);
		message->SetUid(uid->GetString());
		message->SetFromAddress(from->GetString());
		message->SetToAddress(to->GetString());
		message->SetCcAddress(cc->GetString());
		message->SetBccAddress(bcc->GetString());
		message->SetReceivedDate(subject->GetString());
		message->SetReferences(sentDate->GetString());
		message->attachCount = attachmentCount->value;
		message->SetCharset(previewBody->GetString());
		message->flags = flag->value;
		switch (downloadedFlag->value) {
		case 1:
			message->receiveStatus = 1;
			break;
		case -1:
			message->receiveStatus = -1;
			break;
		case -3:
			message->receiveStatus = -3;
			break;
		}
		message->sortOrder = statusFlag->value;
	} else {
		ret = 0x80106A95;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::MoveMessage(SqliteDatabase *db, int accountId, int srcFolderId, int dstFolderId,
			     int messageId, StringBase *messageUid, bool moved, bool synced)
{
	int mode = 0;
	if (moved) {
		mode = 1;
		if (synced)
			mode = 2;
	}
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> listStmt;
	int ret = db->PrepareStatement(listStmt.GetAddress(), SqlQuery::UpdateMessageFolderSync(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	listStmt->BindInt(":AccountID", accountId);
	listStmt->BindInt(":MessageID", messageId);
	listStmt->BindInt(":srcFolderID", srcFolderId);
	listStmt->BindInt(":destFolderID", dstFolderId);
	if (mode == 1) {
		listStmt->BindInt(":StatusFlag", 3);
	} else if (mode == 2) {
		if (messageUid != NULL && messageUid->GetLength() > 0)
			listStmt->BindText(":MessageUID", messageUid->GetString());
		else
			listStmt->BindText(":MessageUID", "");
		listStmt->BindInt(":StatusFlag", 1);
	}
	ret = listStmt->ExecuteUpdate();
	if (ret < 0) {
		listStmt->Close();
		db->Unlock();
		return ret;
	}
	listStmt->Close();
	IbisAutoPtr<SqlitePreparedStatement> partStmt;
	ret = db->PrepareStatement(partStmt.GetAddress(),
				   SqlQuery::UpdateMessagePartFolderByMessage(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	partStmt->BindInt(":AccountID", accountId);
	partStmt->BindInt(":MessageID", messageId);
	partStmt->BindInt(":srcFolderID", srcFolderId);
	partStmt->BindInt(":destFolderID", dstFolderId);
	if (mode == 1)
		partStmt->BindInt(":StatusFlag", 3);
	else if (mode == 2)
		partStmt->BindInt(":StatusFlag", 1);
	ret = partStmt->ExecuteUpdate();
	partStmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::IsInboxReady(SqliteDatabase *db, EmailAccount *account, bool *outReady)
{
	db->Lock();
	int ret = 0;
	*outReady = false;
	if (account->type == 1) {
		*outReady = true;
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderById());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", account->accountId);
	stmt->BindInt(":FolderID", -1);
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret < 0) {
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
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> folderUid(rs->GetString(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> folderPath(rs->GetString(4, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		*outReady = !folderUid->IsEmpty() && !folderPath->IsEmpty();
	} else {
		*outReady = true;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestBase::IsCustomSentFolder(EmailAccount *account, EmailSmtpInfo *smtpInfo,
				     EmailFolder *folder)
{
	if (account->type != 0)
		return false;
	if (folder->folderPath == NULL || folder->folderPath->IsEmpty())
		return false;
	if (account->hostName == NULL || smtpInfo->hostName == NULL)
		return true;
	if (email_strcmp(account->hostName->GetString(), "imap.gmail.com") != 0 &&
	    email_strcmp(account->hostName->GetString(), "imap.zoho.com") != 0) {
		return true;
	}
	if (email_strcmp(smtpInfo->hostName->GetString(), "smtp.gmail.com") != 0 &&
	    email_strcmp(smtpInfo->hostName->GetString(), "smtp.zoho.com") != 0) {
		return true;
	}

	static const char *const kSentFolderNames[57] = {
		"Surat Terkirim",
		"Mel Dihantar",
		"Enviats",
		"Odeslan\xc3\xa1 po\xc5\xa1ta",
		"Negeseuon a anfonwyd",
		"Sendte e-mails",
		"Gesendet",
		"Saadetud kirjad",
		"Sent Mail",
		"Sent Mail",
		"Enviados",
		"Enviados",
		"Bidalitako mezuak",
		"Ipinadalang Mail",
		"Messages envoy\xc3\xa9s",
		"Poslana po\xc5\xa1ta",
		"Posta inviata",
		"Sendur p\xc3\xb3stur",
		"Barua Zilizotumwa",
		"Nos\xc5\xabtne",
		"I\xc5\xa1si\xc5\xb3sti lai\xc5\xa1kai",
		"Elk\xc3\xbcld\xc3\xb6tt levelek",
		"Verzonden berichten",
		"Sendt e-post",
		"Wys\xc5\x82ane",
		"E-mails enviados",
		"Correio enviado",
		"Mesaje trimise",
		"Odoslan\xc3\xa9 spr\xc3\xa1vy",
		"Poslano",
		"L\xc3\xa4hetetyt viestit",
		"Skickade mail",
		"Th\xc6\xb0 \xc4\x91\xc3\xa3 g\xe1\xbb\xadi",
		"G\xc3\xb6nderilmi\xc5\x9f Postalar",
		"\xce\x91\xcf\x80\xce\xb5\xcf\x83\xcf\x84\xce\xb1\xce\xbb\xce\xbc\xce\xad\xce\xbd\xce\xb1",
		"\xd0\x9e\xd1\x82\xd0\xbf\xd1\x80\xd0\xb0\xd0\xb2\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xbd\xd1\x8b\xd0\xb5",
		"\xd0\x9f\xd0\xbe\xd1\x81\xd0\xbb\xd0\xb0\xd1\x82\xd0\xb5",
		"\xd0\x9d\xd0\xb0\xd0\xb4\xd1\x96\xd1\x81\xd0\xbb\xd0\xb0\xd0\xbd\xd1\x96",
		"\xd0\x98\xd0\xb7\xd0\xbf\xd1\x80\xd0\xb0\xd1\x82\xd0\xb5\xd0\xbd\xd0\xb8",
		"\xd7\x93\xd7\x95\xd7\x90\xd7\xa8 \xd7\x99\xd7\x95\xd7\xa6\xd7\x90",
		"\xd8\xa8\xd8\xb1\xd9\x8a\xd8\xaf \xd9\x85\xd8\xb1\xd8\xb3\xd9\x84",
		"\xd9\x86\xd8\xa7\xd9\x85\xd9\x87\xe2\x80\x8c\xd9\x87\xd8\xa7\xdb\x8c \xd9\x81\xd8\xb1\xd8\xb3\xd8\xaa\xd8\xa7\xd8\xaf\xd9\x87 \xd8\xb4\xd8\xaf\xd9\x87",
		"\xd8\xa8\xda\xbe\xdb\x8c\xd8\xac\xdb\x92 \xda\xaf\xd8\xa6\xdb\x92 \xd9\xbe\xdb\x8c\xd8\xba\xd8\xa7\xd9\x85\xd8\xa7\xd8\xaa",
		"\xe0\xa4\xaa\xe0\xa4\xbe\xe0\xa4\xa0\xe0\xa4\xb5\xe0\xa4\xb2\xe0\xa5\x87\xe0\xa4\xb2\xe0\xa5\x87 \xe0\xa4\xae\xe0\xa5\x87\xe0\xa4\xb2",
		"\xe0\xa4\xad\xe0\xa5\x87\xe0\xa4\x9c\xe0\xa5\x80 \xe0\xa4\x97\xe0\xa4\x88 \xe0\xa4\xae\xe0\xa5\x87\xe0\xa4\xb2",
		"\xe0\xa6\xaa\xe0\xa7\x8d\xe0\xa6\xb0\xe0\xa7\x87\xe0\xa6\xb0\xe0\xa6\xbf\xe0\xa6\xa4 \xe0\xa6\xae\xe0\xa7\x87\xe0\xa6\xb2",
		"\xe0\xaa\xae\xe0\xab\x8b\xe0\xaa\x95\xe0\xaa\xb2\xe0\xab\x87\xe0\xaa\xb2\xe0\xaa\xbe \xe0\xaa\xae\xe0\xab\x87\xe0\xaa\x87\xe0\xaa\xb2",
		"\xe0\xae\x85\xe0\xae\xa9\xe0\xaf\x81\xe0\xae\xaa\xe0\xaf\x8d\xe0\xae\xaa\xe0\xae\xbf\xe0\xae\xaf \xe0\xae\x85\xe0\xae\x9e\xe0\xaf\x8d\xe0\xae\x9a\xe0\xae\xb2\xe0\xaf\x8d",
		"\xe0\xb0\xaa\xe0\xb0\x82\xe0\xb0\xaa\xe0\xb0\xbf\xe0\xb0\xa8 \xe0\xb0\xb8\xe0\xb0\x82\xe0\xb0\xa6\xe0\xb1\x87\xe0\xb0\xb6\xe0\xb0\xbe\xe0\xb0\xb2\xe0\xb1\x81",
		"\xe0\xb2\x95\xe0\xb2\xb3\xe0\xb3\x81\xe0\xb2\xb9\xe0\xb2\xbf\xe0\xb2\xb8\xe0\xb2\xbf\xe0\xb2\xa6 \xe0\xb2\xae\xe0\xb3\x87\xe0\xb2\xb2\xe0\xb3\x8d",
		"\xe0\xb4\x85\xe0\xb4\xaf\xe0\xb4\x9a\xe0\xb5\x8d\xe0\xb4\x9a \xe0\xb4\xae\xe0\xb5\x86\xe0\xb4\xaf\xe0\xb4\xbf\xe0\xb4\xb2\xe0\xb5\x8d\xe2\x80\x8d",
		"\xe0\xb8\x88\xe0\xb8\x94\xe0\xb8\xab\xe0\xb8\xa1\xe0\xb8\xb2\xe0\xb8\xa2\xe0\xb8\x97\xe0\xb8\xb5\xe0\xb9\x88\xe0\xb8\xaa\xe0\xb9\x88\xe0\xb8\x87\xe0\xb9\x81\xe0\xb8\xa5\xe0\xb9\x89\xe0\xb8\xa7",
		"\xe1\x8b\xa8\xe1\x89\xb0\xe1\x88\x8b\xe1\x8a\xa8 \xe1\x8a\xa2\xe1\x88\x9c\xe1\x8b\xad\xe1\x88\x8d",
		"\xe5\xaf\x84\xe4\xbb\xb6\xe5\x82\x99\xe4\xbb\xbd",
		"\xe5\xb7\xb2\xe5\x8f\x91\xe9\x82\xae\xe4\xbb\xb6",
		"\xe9\x80\x81\xe4\xbf\xa1\xe6\xb8\x88\xe3\x81\xbf\xe3\x83\xa1\xe3\x83\xbc\xe3\x83\xab",
		"\xeb\xb3\xb4\xeb\x82\xb8\xed\x8e\xb8\xec\xa7\x80\xed\x95\xa8",
	};

	const char *prefix = "";
	if (email_strcmp(account->hostName->GetString(), "imap.gmail.com") == 0)
		prefix = "[Gmail]/";

	const char *folderPathStr = NULL;
	if (folder->folderPath != NULL)
		folderPathStr = folder->folderPath->GetString();
	StringBase *decoded = CharsetConverter::DecodeImapUtf7(folderPathStr, -1);

	for (int i = 0; i < 57; i++) {
		StringBase *candidate = new StringBase(prefix, -1);
		candidate->Append(kSentFolderNames[i], -1);
		if (candidate != NULL) {
			if (candidate->Equals(decoded)) {
				delete candidate;
				if (decoded != NULL)
					delete decoded;
				return false;
			}
			delete candidate;
		}
	}
	if (decoded != NULL)
		delete decoded;
	return true;
}

int RequestBase::DecrementPop3UnreadCount(SqliteDatabase *db, int accountId, int folderId,
					  int messageId)
{
	int type = -1;
	db->Lock();
	int ret = 0;
	IbisAutoPtr<SqlitePreparedStatement> typeStmt;
	ret = db->PrepareStatement(typeStmt.GetAddress(), SqlQuery::SelectAccountType());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	typeStmt->BindInt(":AccountID", accountId);
	IbisAutoPtr<SqliteResultSet> typeRs;
	ret = typeStmt->ExecuteQuery(typeRs.GetAddress());
	if (ret != 0) {
		typeStmt->Close();
		db->Unlock();
		return ret;
	}
	if (typeRs.Get() == NULL) {
		typeStmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (typeRs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> typeValue(typeRs->GetInt(0, &ret));
		if (ret != 0) {
			typeStmt->Close();
			db->Unlock();
			return ret;
		}
		type = typeValue->value;
	}
	if (type != 1) {
		typeStmt->Close();
		db->Unlock();
		return ret;
	}
	typeStmt->Close();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageList(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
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
		IbisAutoPtr<IbisInteger> flag(rs->GetInt(24, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		if ((flag->value & 1) == 0) {
			int error = 0;
			DecrementFolderUnreadCount(db, accountId, folderId, &error);
			if (error != 0) {
				stmt->Close();
				db->Unlock();
				ret = error;
				return error;
			}
			DecrementAccountUnreadCount(db, accountId, &error);
			if (error != 0) {
				stmt->Close();
				db->Unlock();
				ret = error;
				return error;
			}
		}
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::GetFolder(SqliteDatabase *db, int accountId, int folderId, EmailFolder *folder)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderById());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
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
		IbisAutoPtr<StringBase> uid(rs->GetString(1, &ret));
		IbisAutoPtr<StringBase> name(rs->GetString(2, &ret));
		IbisAutoPtr<IbisInteger> parentId(rs->GetInt(3, &ret));
		IbisAutoPtr<StringBase> path(rs->GetString(4, &ret));
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
		IbisAutoPtr<IbisInteger> unreadCountDisplayFlag(rs->GetInt(6, &ret));
		IbisAutoPtr<IbisInteger> flags(rs->GetInt(7, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		folder->accountId = accountId;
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

void RequestBase::DecrementAccountUnreadCount(SqliteDatabase *db, int accountId, int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateAccountUnreadCount(1));
	if (ret < 0) {
		db->Unlock();
		*outError = ret;
		return;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0) {
		*outError = ret;
		return;
	}
	*outError = 0;
}

void RequestBase::DecrementFolderUnreadCount(SqliteDatabase *db, int accountId, int folderId,
					     int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateFolderUnreadCount(1));
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	ret = stmt->ExecuteUpdate();
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		*outError = ret;
		return;
	}
	*outError = 0;
	db->Unlock();
}

int RequestBase::InsertMessageStatus(EmailMessageStatus *status, IbisObject *message,
				     EventListener *listener, int eventId, EventResultBase *result,
				     bool ignoreLimit)
{
	int index = g_env.m_worker->FindInsertPosition(status);
	if (index >= 0) {
		if (ignoreLimit || g_env.m_maxListMessageCount > g_env.m_worker->GetMessageCount()) {
			if (g_env.m_worker->InsertMessageStatus(status, index) != 0) {
				if (status)
					delete status;
				if (message)
					delete message;
				return 2;
			}
			int version = ++g_env.m_worker->m_listVersion;
			if (listener == NULL && result == NULL) {
				if (message)
					delete message;
				return 0;
			}
			EmailMessagePartInfo *info = new EmailMessagePartInfo();
			info->index = index;
			info->updateType = 2;
			info->count = g_env.m_worker->GetMessageCount();
			info->version = version;
			info->SetData(message);
			if (result) {
				result->SetResult(info);
				g_env.m_worker->PushResult(result);
			} else if (listener) {
				listener->OnSuccess(m_eventRequest, eventId, info);
			}
			return 0;
		}
		if (status)
			delete status;
		if (message)
			delete message;
		return 1;
	}
	if (index == -2) {
		if (status)
			delete status;
		if (message)
			delete message;
		return 3;
	}
	if (status)
		delete status;
	if (message)
		delete message;
	return 2;
}

EmailMessagePartInfo *RequestBase::CreateRemovedInfo(int index)
{
	EmailMessagePartInfo *info = new EmailMessagePartInfo();
	info->index = index;
	info->updateType = 3;
	info->count = g_env.m_worker->GetMessageCount();
	info->version = g_env.m_worker->m_listVersion;
	info->SetData(NULL);
	return info;
}

int RequestBase::UpdateMessageStatus(EmailMessageStatus *status, IbisObject *message,
				     EventListener *listener, int eventId, bool insertIfMissing,
				     bool ignoreLimit)
{
	int index = g_env.m_worker->FindMessageStatus(status);
	if (index == -1) {
		if (status)
			delete status;
		if (message)
			delete message;
		return 2;
	}
	if (!insertIfMissing && index == -2) {
		if (status)
			delete status;
		if (message)
			delete message;
		return 3;
	}
	if (index >= 0) {
		if (g_env.m_worker->ReplaceMessageStatus(status, index) != 0) {
			if (status)
				delete status;
			if (message)
				delete message;
			return 2;
		}
		int version = ++g_env.m_worker->m_listVersion;
		if (listener == NULL) {
			if (message)
				delete message;
			return 0;
		}
		EmailMessagePartInfo *info = new EmailMessagePartInfo();
		info->index = index;
		info->updateType = 1;
		info->count = g_env.m_worker->GetMessageCount();
		info->version = version;
		info->SetData(message);
		listener->OnSuccess(m_eventRequest, eventId, info);
		return 0;
	}
	if (index != -2) {
		if (status)
			delete status;
		if (message)
			delete message;
		return 2;
	}
	int position = g_env.m_worker->FindInsertPosition(status);
	if (position < 0) {
		if (status)
			delete status;
		if (message)
			delete message;
		return 2;
	}
	if (!ignoreLimit && g_env.m_maxListMessageCount <= g_env.m_worker->GetMessageCount()) {
		if (status)
			delete status;
		if (message)
			delete message;
		return 1;
	}
	if (g_env.m_worker->InsertMessageStatus(status, position) != 0) {
		if (status)
			delete status;
		if (message)
			delete message;
		return 2;
	}
	int version = ++g_env.m_worker->m_listVersion;
	if (listener == NULL) {
		if (message)
			delete message;
		return 0;
	}
	EmailMessagePartInfo *info = new EmailMessagePartInfo();
	info->index = position;
	info->updateType = 2;
	info->count = g_env.m_worker->GetMessageCount();
	info->version = version;
	info->SetData(message);
	listener->OnSuccess(m_eventRequest, eventId, info);
	return 0;
}

int RequestBase::TrimMessageStatuses(int accountId, int folderId, EventListener *listener,
				     int eventId, int maxCount)
{
	while (maxCount < g_env.m_worker->GetMessageCount()) {
		int index = g_env.m_worker->RemoveLastMessageStatus(accountId, folderId);
		if (index < 0)
			return -1;
		int version = ++g_env.m_worker->m_listVersion;
		int count = g_env.m_worker->GetMessageCount();
		if (listener) {
			EmailMessagePartInfo *info = new EmailMessagePartInfo();
			info->index = index;
			info->updateType = 3;
			info->count = count;
			info->version = version;
			info->SetData(NULL);
			listener->OnSuccess(m_eventRequest, eventId, info);
		}
	}
	return 0;
}

int RequestBase::RemoveMessageStatus(int accountId, int folderId, int messageId,
				     EventListener *listener, int eventId, EventResultBase *result)
{
	int index = -1;
	g_env.m_worker->RemoveMessageStatus(accountId, folderId, messageId, &index);
	if (index < 0)
		return 0;
	++g_env.m_worker->m_listVersion;
	if ((listener && eventId) || result) {
		EmailMessagePartInfo *info = CreateRemovedInfo(index);
		if (result) {
			result->SetResult(info);
			g_env.m_worker->PushResult(result);
		} else if (listener) {
			listener->OnSuccess(m_eventRequest, eventId, info);
		}
	}
	return 0;
}

int RequestBase::RemoveMessageStatuses(int accountId, int folderId, StringBase *messageIds,
				       EventListener *listener, int eventId,
				       EventResultBase *result)
{
	IbisVector *ids = messageIds->Split(",");
	for (int i = 0; i < ids->GetCount(); ++i) {
		StringBase *id = static_cast<StringBase *>(ids->GetAt(i));
		RemoveMessageStatus(accountId, folderId, IbisInteger::ParseInt(id->GetString(), -1),
				    listener, eventId, result);
	}
	if (ids)
		delete ids;
	return 0;
}

int RequestBase::GetMessageStatus(SqliteDatabase *db, int messageId, int sortType,
				  EmailMessageStatus *status, EmailMessage *message)
{
	IbisAutoPtr<StringBase> sql(new StringBase(g_sqlSelectMessageById, -1));
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":MessageID", messageId);
	IbisAutoPtr<SqliteResultSet> rs;
	if (stmt->ExecuteQuery(rs.GetAddress()) != 0 || rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	ret = 0;
	if (rs->Next(&ret)) {
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> accountId(rs->GetInt(0, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(1, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> messageIdValue(rs->GetInt(2, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> uid(rs->GetString(3, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> from(rs->GetString(4, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> to(rs->GetString(5, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> cc(rs->GetString(6, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> bcc(rs->GetString(7, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> subject(rs->GetString(8, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> sentDate(rs->GetString(9, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> attachmentCount(rs->GetInt(10, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> previewBody(rs->GetString(11, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> flag(rs->GetInt(12, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> downloadedFlag(rs->GetInt(13, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		status->accountId = accountId->value;
		status->folderId = folderId->value;
		status->messageId = messageIdValue->value;
		switch (sortType) {
		case 2:
		case 3: {
			StringBase *copy = new StringBase(from.Get());
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		case 4:
		case 5: {
			StringBase *copy = new StringBase(subject.Get());
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		default: {
			StringBase *copy = new StringBase(sentDate.Get());
			if (status->sortKey)
				delete status->sortKey;
			status->sortKey = copy;
			break;
		}
		}
		if (flag->value & 1)
			status->flags |= 1;
		else
			status->flags &= ~1;
		message->accountId = accountId->value;
		message->folderId = folderId->value;
		message->SetMessageId(messageIdValue->value);
		message->SetUid(uid->GetString());
		message->SetFromAddress(from->GetString());
		message->SetToAddress(to->GetString());
		message->SetCcAddress(cc->GetString());
		message->SetBccAddress(bcc->GetString());
		message->SetReceivedDate(subject->GetString());
		message->SetReferences(sentDate->GetString());
		message->attachCount = attachmentCount->value;
		message->SetCharset(previewBody->GetString());
		message->flags = flag->value;
		switch (downloadedFlag->value) {
		case 1:
			message->receiveStatus = 1;
			break;
		case -1:
			message->receiveStatus = -1;
			break;
		case -3:
			message->receiveStatus = -3;
			break;
		}
	} else {
		ret = 0x80106A95;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestBase::BuildMimeHeaders(SqliteDatabase *, EmailMessage *message,
				  IbisPointerVector<EmailMessagePart> *parts, StringBase *outHeaders,
				  IbisPointerVector<StringBase> *outPartHeaders,
				  StringBase *outUtcDate, bool useNow)
{
	outHeaders->Append("Message-ID: ", -1);
	outHeaders->Append(message->messageIdHeader ? message->messageIdHeader->GetString() : NULL, -1);
	outHeaders->Append("\r\n", -1);

	IbisAutoPtr<StringBase> unusedStr(new StringBase());
	IbisDate *date = useNow
		? new IbisDate()
		: new IbisDate(message->references ? message->references->GetString() : NULL);

	outHeaders->Append("Date: ", -1);
	StringBase *rfc2822 = date->ToRfc2822String();
	outHeaders->Append(rfc2822->GetString(), -1);
	outHeaders->Append("\r\n", -1);

	outHeaders->Append("From: ", -1);
	outHeaders->Append(message->fromName ? message->fromName->GetString() : NULL, -1);
	outHeaders->Append("\r\n", -1);

	outHeaders->Append("To: ", -1);
	outHeaders->Append(message->toName ? message->toName->GetString() : NULL, -1);
	outHeaders->Append("\r\n", -1);

	if (message->ccName != NULL && message->ccName->GetString() != NULL) {
		const char *cc = message->ccName ? message->ccName->GetString() : NULL;
		if (email_strlen(cc) != 0) {
			outHeaders->Append("CC: ", -1);
			outHeaders->Append(message->ccName ? message->ccName->GetString() : NULL, -1);
			outHeaders->Append("\r\n", -1);
		}
	}

	if (message->replyToAddress != NULL && message->replyToAddress->GetString() != NULL) {
		const char *replyTo = message->replyToAddress ? message->replyToAddress->GetString() : NULL;
		if (email_strlen(replyTo) != 0) {
			outHeaders->Append("Reply-To: ", -1);
			outHeaders->Append(message->replyToAddress ? message->replyToAddress->GetString() : NULL, -1);
			outHeaders->Append("\r\n", -1);
		}
	}

	if (message->subject != NULL && message->subject->GetString() != NULL) {
		const char *inReplyTo = message->subject ? message->subject->GetString() : NULL;
		if (email_strlen(inReplyTo) != 0) {
			outHeaders->Append("In-Reply-To: ", -1);
			outHeaders->Append(message->subject ? message->subject->GetString() : NULL, -1);
			outHeaders->Append("\r\n", -1);
		}
	}

	if (message->dateHeader != NULL && message->dateHeader->GetString() != NULL) {
		const char *refs = message->dateHeader ? message->dateHeader->GetString() : NULL;
		if (email_strlen(refs) != 0) {
			outHeaders->Append("References: ", -1);
			outHeaders->Append(message->dateHeader ? message->dateHeader->GetString() : NULL, -1);
			outHeaders->Append("\r\n", -1);
		}
	}

	outHeaders->Append("Subject: ", -1);
	if (message->inReplyTo != NULL && message->inReplyTo->GetString() != NULL) {
		outHeaders->Append(message->inReplyTo ? message->inReplyTo->GetString() : NULL, -1);
	}
	outHeaders->Append("\r\n", -1);

	outHeaders->Append("MIME-Version: 1.0\r\n", -1);
	outHeaders->Append("X-Mailer: PlayStation(R)Vita Email (", -1);
	outHeaders->Append(g_env.m_swVersion->GetString(), -1);
	outHeaders->Append(")\r\n", -1);

	for (int i = 0; i < parts->GetCount(); ++i) {
		EmailMessagePart *part = parts->GetAt(i);
		StringBase *partHeader = new StringBase("", -1);
		partHeader->Append("Content-Type: ", -1);
		partHeader->Append(part->contentType->GetString(), -1);
		partHeader->Append("; ", -1);
		if (static_cast<unsigned int>(part->type) > 1u) {
			partHeader->Append("\r\n name=\"", -1);
			partHeader->Append(part->fileName->GetString(), -1);
			partHeader->Append('"');
		} else {
			partHeader->Append("charset=", -1);
			partHeader->Append(part->charset->GetString(), -1);
		}
		partHeader->Append("\r\n", -1);
		partHeader->Append("Content-Transfer-Encoding: ", -1);
		partHeader->Append(part->encoding->GetString(), -1);
		partHeader->Append("\r\n", -1);
		partHeader->Append("\r\n", -1);
		outPartHeaders->Add(partHeader);
	}

	if (outUtcDate != NULL) {
		outUtcDate->Clear();
		StringBase *utc = date->ToUtcString();
		outUtcDate->Append(utc);
		if (utc)
			delete utc;
	}

	if (rfc2822)
		delete rfc2822;
	if (date)
		delete date;
	return 0;
}
