#include "RequestCleanRecycleBin.h"
#include "TaskThread.h"
#include "WorkerThread.h"
#include "../Data/Account.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestCleanRecycleBin.cpp")

RequestCleanRecycleBin::RequestCleanRecycleBin(int sequenceId)
	: EventRequest(sequenceId, 500, 507)
{
	m_taskSequenceId = sequenceId;
	m_accountId = 0;
	m_messageIds = NULL;
	m_messageCount = 0;
	m_result = new StringBase();
}

void RequestCleanRecycleBin::ClearParameter()
{
	if (m_result) {
		delete m_result;
		m_result = NULL;
	}
}

RequestCleanRecycleBin::~RequestCleanRecycleBin()
{
	ClearParameter();
}

int RequestCleanRecycleBin::ResetMessageListDownloadedFlag(SqliteDatabase *db, int accountId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessageListDownloadedFlag(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":DownloadedFlag", -3);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", -5);
	stmt->BindInt(":MessageID", messageId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int RequestCleanRecycleBin::ResetMessagePartDownloadedFlag(SqliteDatabase *db, int accountId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessagePartDownloadedFlag(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":DownloadedFlag", -3);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", -5);
	stmt->BindInt(":MessageID", messageId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int RequestCleanRecycleBin::DeleteMessages(SqliteDatabase *db, int accountId, bool isImap,
					   bool leaveOnServer, int *messageIds, int count,
					   EventListener *listener, bool *outTaskInserted)
{
	EmailFolder *folder = new EmailFolder();
	int ret = GetFolder(db, accountId, -5, folder);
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
		{
			IbisScopedLock lock(g_env.m_messageBufferMutex);
			RemoveMessageStatus(accountId, -5, *messageIds, listener, 506, NULL);
		}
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
				ret = db->GetLastError();
				delete message;
				delete folder;
				return ret;
			}
			inTransaction = true;
		}
		int srcFolderId = -5;
		bool deleteData = true;
		if ((isImap && folder->folderPath != NULL && !folder->folderPath->IsEmpty()) ||
		    (!isImap && leaveOnServer &&
		     (message->uid ? message->uid->GetString() : NULL) != NULL &&
		     email_strlen(message->uid ? message->uid->GetString() : NULL) != 0)) {
			TaskRecord *existing = new TaskRecord();
			ret = GetTask(db, *messageIds, existing, true);
			if (ret < 0) {
				db->RollbackTransaction();
				delete existing;
				delete message;
				delete folder;
				return ret;
			}
			TaskRecord *task = new TaskRecord();
			task->accountId = message->accountId;
			task->sequenceId = m_taskSequenceId;
			task->type = 4;
			task->process = 0;
			if (existing->taskId > 0) {
				task->params[0] = new StringBase(existing->params[0]->GetString(), -1);
				task->params[1] = new StringBase(existing->params[1]->GetString(), -1);
				task->params[2] = new StringBase(existing->params[2]->GetString(), -1);
				task->params[7] = new StringBase(existing->params[7]->GetString(), -1);
				task->params[8] = new StringBase(reinterpret_cast<const char *>(existing->params[8]), -1);
				srcFolderId = IbisInteger::ParseInt(task->params[0]->GetString(), -1);
			} else {
				task->params[0] = StringBase::ValueOf(folder->folderId);
				task->params[1] = new StringBase(folder->folderPath ? folder->folderPath->GetString() : NULL, -1);
				task->params[2] = new StringBase(folder->folderUid ? folder->folderUid->GetString() : NULL, -1);
				task->params[7] = new StringBase(message->uid ? message->uid->GetString() : NULL, -1);
				task->params[8] = StringBase::ValueOf(message->flags);
			}
			task->params[3] = new StringBase();
			task->params[4] = new StringBase();
			task->params[5] = new StringBase();
			task->params[6] = StringBase::ValueOf(*messageIds);
			task->params[8] = new StringBase(reinterpret_cast<const char *>(existing->params[8]), -1);
			task->params[9] = StringBase::ValueOf(message->flags);
			ret = InsertTask(db, task);
			if (ret < 0) {
				db->RollbackTransaction();
				delete task;
				delete existing;
				delete message;
				delete folder;
				return ret;
			}
			deleteData = false;
			*outTaskInserted = true;
			delete task;
			delete existing;
		}
		int messageId = *messageIds;
		ret = ResetMessagePartDownloadedFlag(db, accountId, messageId);
		if (ret == 0)
			ret = ResetMessageListDownloadedFlag(db, accountId, messageId);
		if (ret < 0) {
			db->RollbackTransaction();
			delete message;
			delete folder;
			return ret;
		}
		if ((message->flags & 1) == 0) {
			MoveFolderUnreadCount(db, accountId, srcFolderId, -6);
			UpdateAccountUnreadCount(db, accountId, true);
		}
		if (deleteData) {
			ret = DeleteMessageData(db, accountId, -5, *messageIds);
			if (ret < 0) {
				db->RollbackTransaction();
				delete message;
				delete folder;
				return ret;
			}
		}
		if (count <= i + 1 || (i != 0 && i % 100 == 0)) {
			if (!db->CommitTransaction()) {
				ret = db->GetLastError();
				db->RollbackTransaction();
				delete message;
				delete folder;
				return ret;
			}
			inTransaction = false;
		}
		delete message;
	}
	if (inTransaction && !db->CommitTransaction()) {
		ret = db->GetLastError();
		db->RollbackTransaction();
		delete folder;
		return ret;
	}
	delete folder;
	return 0;
}

bool RequestCleanRecycleBin::Execute(EventListener *listener)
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 83);
		return false;
	}
	int ret = 0;
	EmailAccount *account = GetAccountDetail(db.operator->(), m_accountId, &ret);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 92);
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
	bool leaveOnServer = account->leaveMessageFlag == 1;
	bool ready = false;
	ret = IsInboxReady(db.operator->(), account, &ready);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
					  REQUEST_SOURCE, 109);
		delete account;
		return false;
	}
	if (!ready) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AB9, 0, NULL,
					  REQUEST_SOURCE, 113);
		delete account;
		return false;
	}
	bool taskInserted = false;
	if (m_messageCount <= 0) {
		int count = 0;
		ret = GetFolderMessageCount(db.operator->(), m_accountId, -5, &count);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 127);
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
		ret = GetFolderMessageIds(db.operator->(), m_accountId, -5, messageIds, count);
		if (ret < 0) {
			delete[] messageIds;
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 141);
			delete account;
			return false;
		}
		ret = DeleteMessages(db.operator->(), m_accountId, isImap, leaveOnServer, messageIds,
				     count, listener, &taskInserted);
		if (ret < 0) {
			delete[] messageIds;
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 149);
			delete account;
			return false;
		}
	} else {
		ret = DeleteMessages(db.operator->(), m_accountId, isImap, leaveOnServer, m_messageIds,
				     m_messageCount, listener, &taskInserted);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL,
						  REQUEST_SOURCE, 167);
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

void RequestCleanRecycleBin::OnSocketEvent(int event)
{
	switch (event) {
	case 0:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 502, NULL);
		break;
	case 1:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 503, NULL);
		break;
	case 2:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 504, NULL);
		break;
	case 3:
		if (m_listener)
			m_listener->OnSuccess(m_eventRequest, 505, NULL);
		break;
	}
}

bool RequestCleanRecycleBin::CheckParameter(EventListener *listener)
{
	return false;
}
