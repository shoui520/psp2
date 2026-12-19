#include "RequestSwitchSeen.h"
#include "TaskThread.h"
#include "WorkerThread.h"
#include "../Data/Account.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessageStatus.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestSwitchSeen.cpp")

RequestSwitchSeen::RequestSwitchSeen(int sequenceId)
	: EventRequest(sequenceId, 1300, 1302)
{
	m_seen = false;
	m_accountId = 0;
	m_folderId = -6;
	m_messageIds = NULL;
	m_messageCount = 0;
	m_worker = NULL;
}

void RequestSwitchSeen::ClearParameter()
{
	if (m_messageIds)
		emailFree(m_messageIds);
	m_worker = NULL;
}

RequestSwitchSeen::~RequestSwitchSeen()
{
	ClearParameter();
}

int RequestSwitchSeen::UpdatePop3ReadFlag(SqliteDatabase *db, int accountId, int folderId,
					  int messageId, bool seen)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> flagStmt;
	IbisAutoPtr<StringBase> flagQuery(SqlQuery::BuildUpdateReadFlagQuery(seen, 4));
	int ret = db->PrepareStatement(flagStmt.GetAddress(), flagQuery->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	flagStmt->BindInt(":AccountID", accountId);
	flagStmt->BindInt(":FolderID", m_folderId);
	flagStmt->BindInt(":MessageID", messageId);
	ret = flagStmt->ExecuteUpdate();
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	flagStmt->Close();
	IbisAutoPtr<SqlitePreparedStatement> countStmt;
	ret = db->PrepareStatement(countStmt.GetAddress(), g_sqlSelectUnreadMessageCount);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	countStmt->BindInt(":AccountID", accountId);
	countStmt->BindInt(":FolderID", m_folderId);
	IbisAutoPtr<SqliteResultSet> rs;
	ret = countStmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		countStmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		countStmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	int unreadCount;
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> count(rs->GetInt(0, &ret));
		if (ret < 0) {
			countStmt->Close();
			db->Unlock();
			return ret;
		}
		unreadCount = count->value;
	} else {
		ret = 0x80106A92;
		unreadCount = 0;
	}
	countStmt->Close();
	IbisAutoPtr<SqlitePreparedStatement> folderStmt;
	ret = db->PrepareStatement(folderStmt.GetAddress(), SqlQuery::UpdateFolderUnreadCount(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	folderStmt->BindInt(":AccountID", accountId);
	folderStmt->BindInt(":FolderID", folderId);
	folderStmt->BindInt(":UnreadCount", unreadCount);
	ret = folderStmt->ExecuteUpdate();
	folderStmt->Close();
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<SqlitePreparedStatement> accountStmt;
	ret = db->PrepareStatement(accountStmt.GetAddress(), SqlQuery::UpdateAccountUnreadCount(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	accountStmt->BindInt(":AccountID", accountId);
	accountStmt->BindInt(":UnreadCount", unreadCount);
	ret = accountStmt->ExecuteUpdate();
	accountStmt->Close();
	db->Unlock();
	return ret;
}

int RequestSwitchSeen::UpdateImapReadFlag(SqliteDatabase *db, int accountId, int folderId,
					  int messageId, bool seen)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> flagStmt;
	IbisAutoPtr<StringBase> flagQuery(SqlQuery::BuildUpdateReadFlagQuery(seen, 4));
	int ret = db->PrepareStatement(flagStmt.GetAddress(), flagQuery->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	flagStmt->BindInt(":AccountID", accountId);
	flagStmt->BindInt(":FolderID", m_folderId);
	flagStmt->BindInt(":MessageID", messageId);
	ret = flagStmt->ExecuteUpdate();
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	flagStmt->Close();
	IbisAutoPtr<SqlitePreparedStatement> folderStmt;
	db->PrepareStatement(folderStmt.GetAddress(), seen ? SqlQuery::UpdateFolderUnreadCount(1)
							   : SqlQuery::UpdateFolderUnreadCount(2));
	folderStmt->BindInt(":AccountID", accountId);
	folderStmt->BindInt(":FolderID", folderId);
	ret = folderStmt->ExecuteUpdate();
	folderStmt->Close();
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<SqlitePreparedStatement> accountStmt;
	ret = db->PrepareStatement(accountStmt.GetAddress(), seen ? SqlQuery::UpdateAccountUnreadCount(1)
								 : SqlQuery::UpdateAccountUnreadCount(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	accountStmt->BindInt(":AccountID", accountId);
	ret = accountStmt->ExecuteUpdate();
	accountStmt->Close();
	db->Unlock();
	return ret;
}

int RequestSwitchSeen::GetMessage(SqliteDatabase *db, int messageId, EmailMessage *message)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectMessageById);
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
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(1, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> messageId(rs->GetInt(2, &ret));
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
		message->accountId = accountId->value;
		message->folderId = folderId->value;
		message->SetMessageId(messageId->value);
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

int RequestSwitchSeen::GetFolder(SqliteDatabase *db, int accountId, int folderId, EmailFolder *folder)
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

int RequestSwitchSeen::SwitchSeenMessages(SqliteDatabase *db, int accountId, bool isImap,
					  int folderId, int *messageIds, int count, bool seen,
					  EventListener *listener, bool *outTaskInserted)
{
	EmailFolder *folder = new EmailFolder();
	int ret = GetFolder(db, accountId, folderId, folder);
	if (ret < 0) {
		if (ret == 0x80106A92) {
			delete folder;
			return 0x80106AAD;
		}
		delete folder;
		return ret;
	}
	bool inTransaction = false;
	for (int i = 0; i < count; i++, messageIds++) {
		EmailMessage *message = new EmailMessage();
		ret = GetMessage(db, *messageIds, message);
		if (ret == 0x80106A95) {
			delete message;
			continue;
		}
		if (ret < 0) {
			if (inTransaction)
				db->RollbackTransaction();
			delete message;
			delete folder;
			return ret;
		}
		if (!inTransaction) {
			if (!db->BeginTransaction()) {
				int error = db->GetLastError();
				delete message;
				delete folder;
				return error;
			}
			inTransaction = true;
		}
		int currentSeen = message->flags & 1;
		if (isImap) {
			TaskRecord *existing = new TaskRecord();
			ret = GetTask(db, *messageIds, existing, true);
			if (ret < 0) {
				db->RollbackTransaction();
				delete existing;
				delete message;
				delete folder;
				return ret;
			}
			bool hasTask = existing->taskId > 0;
			if (!hasTask) {
				existing->accountId = message->accountId;
				existing->sequenceId = m_taskSequenceId;
				existing->process = 0;
				existing->params[0] = StringBase::ValueOf(folder->folderId);
				existing->params[1] = new StringBase(folder->folderPath ? folder->folderPath->GetString() : NULL, -1);
				existing->params[2] = new StringBase(folder->folderUid ? folder->folderUid->GetString() : NULL, -1);
				existing->params[3] = new StringBase();
				existing->params[4] = new StringBase();
				existing->params[5] = new StringBase();
				existing->params[6] = StringBase::ValueOf(message->messageId);
				existing->params[7] = new StringBase(message->uid ? message->uid->GetString() : NULL, -1);
				existing->params[8] = StringBase::ValueOf(message->flags);
				existing->params[9] = StringBase::ValueOf(0);
			}
			TaskRecord *update = new TaskRecord();
			update->accountId = message->accountId;
			update->sequenceId = m_taskSequenceId;
			update->process = 0;
			update->params[0] = new StringBase();
			update->params[1] = new StringBase();
			update->params[2] = new StringBase();
			update->params[3] = StringBase::ValueOf(folder->folderId);
			update->params[4] = new StringBase(folder->folderPath ? folder->folderPath->GetString() : NULL, -1);
			update->params[5] = new StringBase(folder->folderUid ? folder->folderUid->GetString() : NULL, -1);
			update->params[6] = StringBase::ValueOf(message->messageId);
			update->params[7] = new StringBase();
			update->params[8] = StringBase::ValueOf(0);
			update->params[9] = StringBase::ValueOf(message->flags | seen);
			TaskRecord *merged = MergeTask(existing, update);
			if (merged) {
				ret = InsertTask(db, merged);
				if (ret < 0) {
					db->RollbackTransaction();
					delete merged;
					delete update;
					delete existing;
					delete message;
					delete folder;
					return ret;
				}
				*outTaskInserted = true;
				delete merged;
			}
			delete update;
			delete existing;
		}
		if (currentSeen != seen) {
			if (isImap)
				UpdateImapReadFlag(db, accountId, folder->folderId, message->messageId, seen);
			else
				UpdatePop3ReadFlag(db, accountId, folder->folderId, message->messageId, seen);
		}
		{
			IbisScopedLock lock(g_env.m_messageBufferMutex);
			EmailMessageStatus *status = new EmailMessageStatus();
			EmailMessage *statusMessage = new EmailMessage();
			ret = GetMessageStatus(db, *messageIds, g_env.m_worker->m_listSortType, status,
					       statusMessage);
			if (ret < 0) {
				delete message;
				delete folder;
				return ret;
			}
			UpdateMessageStatus(status, statusMessage, listener, 1301, false, true);
		}
		if (count <= i + 1 || (i != 0 && i % 100 == 0)) {
			if (!db->CommitTransaction()) {
				int error = db->GetLastError();
				db->RollbackTransaction();
				delete message;
				delete folder;
				return error;
			}
			inTransaction = false;
		}
		delete message;
	}
	if (inTransaction && !db->CommitTransaction()) {
		int error = db->GetLastError();
		db->RollbackTransaction();
		delete folder;
		return error;
	}
	delete folder;
	return 0;
}

int RequestSwitchSeen::GetFolderMessageIds(SqliteDatabase *db, int accountId, int folderId,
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

int RequestSwitchSeen::GetFolderMessageCount(SqliteDatabase *db, int accountId, int folderId,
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

int RequestSwitchSeen::GetFolders(SqliteDatabase *db, IbisPointerVector<EmailFolder> *folders,
				  int accountId, int mode)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolders(mode));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		folders->Add(new EmailFolder());
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> uid(rs->GetString(1, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> path(rs->GetString(4, &ret));
		if (ret != 0)
			break;
		EmailFolder *folder = new EmailFolder();
		folder->accountId = accountId;
		folder->folderId = id->value;
		folder->SetFolderUid(uid->GetString(), -1);
		folder->SetFolderPath(path->GetString(), -1);
		folders->Add(folder);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestSwitchSeen::Execute(EventListener *listener)
{
	if (listener)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 93);
		return false;
	}
	int ret = 0;
	EmailAccount *account = GetAccountDetail(db.operator->(), m_accountId, &ret);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 103);
		delete account;
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		delete account;
		return false;
	}
	bool isImap = account->type == 0;
	bool ready = false;
	ret = IsInboxReady(db.operator->(), account, &ready);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 119);
		delete account;
		return false;
	}
	if (!ready) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AB9, 0, NULL,
					  REQUEST_SOURCE, 123);
		delete account;
		return false;
	}
	bool taskInserted = false;
	if (m_folderId == -6) {
		IbisPointerVector<EmailFolder> *folders = new IbisPointerVector<EmailFolder>(false, true);
		ret = GetFolders(db.operator->(), folders, m_accountId, 2);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 137);
			delete folders;
			delete account;
			return false;
		}
		for (int i = 0; i < folders->GetCount(); i++) {
			int count = 0;
			ret = GetFolderMessageCount(db.operator->(), m_accountId, folders->GetAt(i)->folderId,
						    &count);
			if (ret < 0) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
							  NULL, REQUEST_SOURCE, 147);
				delete folders;
				delete account;
				return false;
			}
			if (count > 0) {
				int *messageIds = new int[count];
				email_memset(messageIds, 0, count * sizeof(int));
				ret = GetFolderMessageIds(db.operator->(), m_accountId,
							  folders->GetAt(i)->folderId, messageIds, count);
				if (ret < 0) {
					delete[] messageIds;
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret,
								  0, NULL, REQUEST_SOURCE, 160);
					delete folders;
					delete account;
					return false;
				}
				ret = SwitchSeenMessages(db.operator->(), m_accountId, isImap,
							 folders->GetAt(i)->folderId, messageIds, count,
							 m_seen, listener, &taskInserted);
				delete[] messageIds;
				if (ret < 0) {
					if (listener)
						listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret,
								  0, NULL, REQUEST_SOURCE, 168);
					delete folders;
					delete account;
					return false;
				}
			}
		}
		delete folders;
	} else if (m_messageCount <= 0) {
		int count = 0;
		ret = GetFolderMessageCount(db.operator->(), m_accountId, m_folderId, &count);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 181);
			delete account;
			return false;
		}
		if (count <= 0) {
			if (listener)
				listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
			delete account;
			return true;
		}
		int *messageIds = new int[count];
		email_memset(messageIds, 0, count * sizeof(int));
		ret = GetFolderMessageIds(db.operator->(), m_accountId, m_folderId, messageIds, count);
		if (ret < 0) {
			delete[] messageIds;
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 195);
			delete account;
			return false;
		}
		ret = SwitchSeenMessages(db.operator->(), m_accountId, isImap, m_folderId, messageIds,
					 count, m_seen, listener, &taskInserted);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 202);
			delete account;
			return false;
		}
	} else {
		ret = SwitchSeenMessages(db.operator->(), m_accountId, isImap, m_folderId, m_messageIds,
					 m_messageCount, m_seen, listener, &taskInserted);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 212);
			delete account;
			return false;
		}
	}
	if (taskInserted) {
		g_env.m_worker->GetTaskThread()->SetSequenceId(m_taskSequenceId);
		g_env.m_worker->GetTaskThread()->Start();
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	delete account;
	return true;
}

bool RequestSwitchSeen::CheckParameter(EventListener *listener)
{
	return false;
}
