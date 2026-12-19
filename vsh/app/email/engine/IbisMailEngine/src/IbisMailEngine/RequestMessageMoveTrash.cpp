#include "RequestMessageMoveTrash.h"
#include "TaskThread.h"
#include "WorkerThread.h"
#include "../Data/Account.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessageStatus.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessageMoveTrash.cpp")

RequestMessageMoveTrash::RequestMessageMoveTrash(int sequenceId)
	: EventRequest(sequenceId, 1216, 1218)
	, m_taskSequenceId(sequenceId)
	, m_accountId(0)
	, m_folderId(-6)
	, m_messageIds(NULL)
	, m_messageCount(0)
	, m_worker(NULL)
{
}

void RequestMessageMoveTrash::ClearParameter()
{
	if (m_messageIds != NULL)
		emailFree(m_messageIds);
	m_worker = NULL;
}

RequestMessageMoveTrash::~RequestMessageMoveTrash()
{
	if (m_messageIds != NULL)
		emailFree(m_messageIds);
	m_worker = NULL;
}

__attribute__((noinline)) int RequestMessageMoveTrash::MoveMessages(
	SqliteDatabase *db, int accountId, bool isImap, int sourceId, int trashId,
	const int *messageIds, int count, EventListener *listener, bool *taskInserted)
{
	IbisAutoPtr<EmailFolder> source(new EmailFolder());
	int ret = GetFolder(db, accountId, sourceId, source.Get());
	if (ret < 0)
		return ret == 0x80106A92 ? 0x80106AAD : ret;
	IbisAutoPtr<EmailFolder> trash(new EmailFolder());
	ret = GetFolder(db, accountId, trashId, trash.Get());
	if (ret < 0)
		return ret == 0x80106A92 ? 0x80106AAE : ret;
	int sourceFolderId = source->folderId;
	int trashFolderId = trash->folderId;
	if (isImap) {
		IbisAutoPtr<StringBase> sourcePath(new StringBase(source->folderPath ? source->folderPath->GetString() : NULL, -1));
		IbisAutoPtr<StringBase> trashPath(new StringBase(trash->folderPath ? trash->folderPath->GetString() : NULL, -1));
		if (sourceFolderId == trashFolderId)
			return 0;
		if (sourceFolderId == 0 || trashFolderId == 0 || trashFolderId == -3 || trashFolderId == -4 ||
		    ((sourceFolderId == -1 || sourceFolderId > 0) && sourcePath.Get() == NULL) ||
		    ((trashFolderId == -1 || trashFolderId > 0) && trashPath.Get() == NULL))
			return 0x80106AAF;
	} else {
		if (sourceFolderId == trashFolderId)
			return 0;
		if (sourceFolderId == 0 || trashFolderId == 0 || trashFolderId == -3 || trashFolderId == -4)
			return 0x80106AAF;
	}

	bool inTransaction = false;
	for (int index = 0; index < count; index++, messageIds++) {
		{
			IbisScopedLock lock(g_env.m_messageBufferMutex);
			RemoveMessageStatus(accountId, sourceId, *messageIds, listener, 1217, NULL);
		}
		IbisAutoPtr<EmailMessage> message(new EmailMessage());
		ret = GetMessage(db, *messageIds, message.Get());
		if (ret == 0x80106A95)
			continue;
		if (ret < 0) {
			if (inTransaction)
				db->RollbackTransaction();
			return ret;
		}
		if (!inTransaction) {
			if (!db->BeginTransaction())
				return db->GetLastError();
			inTransaction = true;
		}
		IbisAutoPtr<StringBase> uid(new StringBase());
		bool sameFolder = true;
		if (isImap) {
			IbisAutoPtr<TaskRecord> existing(new TaskRecord());
			ret = GetTask(db, *messageIds, existing.Get(), true);
			if (ret < 0) {
				db->RollbackTransaction();
				return ret;
			}
			if (existing->taskId <= 0) {
				existing->accountId = message->accountId;
				existing->sequenceId = m_taskSequenceId;
				existing->process = 0;
				existing->params[0] = StringBase::ValueOf(source->folderId);
				existing->params[1] = new StringBase(source->folderPath ? source->folderPath->GetString() : NULL, -1);
				existing->params[2] = new StringBase(source->folderUid ? source->folderUid->GetString() : NULL, -1);
				existing->params[3] = new StringBase();
				existing->params[4] = new StringBase();
				existing->params[5] = new StringBase();
				existing->params[6] = StringBase::ValueOf(message->messageId);
				existing->params[7] = new StringBase(message->uid ? message->uid->GetString() : NULL, -1);
				existing->params[8] = StringBase::ValueOf(message->flags);
				existing->params[9] = StringBase::ValueOf(0);
			}
			IbisAutoPtr<TaskRecord> update(new TaskRecord());
			update->accountId = message->accountId;
			update->sequenceId = m_taskSequenceId;
			update->params[0] = new StringBase();
			update->params[1] = new StringBase();
			update->params[2] = new StringBase();
			update->params[3] = StringBase::ValueOf(trash->folderId);
			update->params[4] = new StringBase(trash->folderPath ? trash->folderPath->GetString() : NULL, -1);
			update->params[5] = new StringBase(trash->folderUid ? trash->folderUid->GetString() : NULL, -1);
			update->params[6] = StringBase::ValueOf(message->messageId);
			update->params[7] = new StringBase();
			update->params[8] = StringBase::ValueOf(0);
			update->params[9] = StringBase::ValueOf(message->flags);
			IbisAutoPtr<TaskRecord> merged(MergeTask(existing.Get(), update.Get()));
			if (merged.Get() != NULL) {
				ret = InsertTask(db, merged.Get());
				if (ret < 0) {
					db->RollbackTransaction();
					return ret;
				}
				*taskInserted = true;
				sameFolder = IsSameString(merged->params[0], merged->params[3]);
			}
			if (existing->params[7] != NULL && existing->params[7]->GetLength() > 0)
				uid->Append(existing->params[7]->GetString(), -1);
		}
		ret = MoveMessage(db, accountId, sourceId, trashId, *messageIds, uid.Get(), isImap, sameFolder);
		if (ret < 0) {
			db->RollbackTransaction();
			return ret;
		}
		if (!(message->flags & 1))
			MoveFolderUnreadCount(db, accountId, source->folderId, trash->folderId);
		{
			IbisScopedLock lock(g_env.m_messageBufferMutex);
			EmailMessageStatus *status = new EmailMessageStatus();
			EmailMessage *statusMessage = new EmailMessage();
			ret = GetMessageStatus(db, *messageIds, g_env.m_worker->m_listSortType, status, statusMessage);
			if (ret < 0)
				return ret;
			InsertMessageStatus(status, statusMessage, listener, 1217, NULL, false);
		}
		if (count <= index + 1 || (index != 0 && index % 100 == 0)) {
			if (!db->CommitTransaction()) {
				int error = db->GetLastError();
				db->RollbackTransaction();
				return error;
			}
			inTransaction = false;
		}
	}
	if (inTransaction && !db->CommitTransaction()) {
		int error = db->GetLastError();
		db->RollbackTransaction();
		return error;
	}
	return 0;
}

int RequestMessageMoveTrash::GetFolders(SqliteDatabase *db, IbisPointerVector<EmailFolder> *folders,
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

bool RequestMessageMoveTrash::Execute(EventListener *listener)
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 92);
		return false;
	}
	int ret = 0;
	IbisAutoPtr<EmailAccount> account(GetAccountDetail(db.operator->(), m_accountId, &ret));
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 101);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	bool isImap = account->type == 0;
	bool ready = false;
	ret = IsInboxReady(db.operator->(), account.Get(), &ready);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 117);
		return false;
	}
	if (!ready) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AB9, 0, NULL, REQUEST_SOURCE, 121);
		return false;
	}

	bool taskInserted = false;
	if (m_folderId == -6) {
		IbisAutoPtr<IbisPointerVector<EmailFolder> > folders(new IbisPointerVector<EmailFolder>(false, true));
		ret = GetFolders(db.operator->(), folders.Get(), m_accountId, 2);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 135);
			return false;
		}
		int trashIndex = -1;
		for (int index = 0; index < folders->GetCount(); index++) {
			if (folders->GetAt(index)->folderId == -5) {
				trashIndex = index;
				break;
			}
		}
		if (trashIndex == -1) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AAE, 0, NULL, REQUEST_SOURCE, 149);
			return false;
		}
		for (int index = 0; index < folders->GetCount(); index++) {
			if (index == trashIndex)
				continue;
			int count = 0;
			ret = GetFolderMessageCount(db.operator->(), m_accountId, folders->GetAt(index)->folderId, &count);
			if (ret < 0) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 162);
				return false;
			}
			if (count <= 0)
				continue;
			int *messageIds = new int[count];
			email_memset(messageIds, 0, count * sizeof(int));
			ret = GetFolderMessageIds(db.operator->(), m_accountId, folders->GetAt(index)->folderId, messageIds, count);
			if (ret < 0) {
				delete[] messageIds;
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 175);
				return false;
			}
			ret = MoveMessages(db.operator->(), m_accountId, isImap, folders->GetAt(index)->folderId,
					   folders->GetAt(trashIndex)->folderId, messageIds, count, listener, &taskInserted);
			delete[] messageIds;
			if (ret < 0) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 183);
				return false;
			}
			ret = DeleteMessagesBeyondOffset(db.operator->(), m_accountId,
							 folders->GetAt(trashIndex)->folderId, g_env.m_maxListMessageCount);
			if (ret < 0) {
				if (listener)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 190);
				return false;
			}
		}
	} else if (m_messageCount <= 0) {
		int count = 0;
		ret = GetFolderMessageCount(db.operator->(), m_accountId, m_folderId, &count);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 203);
			return false;
		}
		if (count <= 0) {
			if (listener)
				listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
			return true;
		}
		int *messageIds = new int[count];
		email_memset(messageIds, 0, count * sizeof(int));
		ret = GetFolderMessageIds(db.operator->(), m_accountId, m_folderId, messageIds, count);
		if (ret < 0) {
			delete[] messageIds;
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 217);
			return false;
		}
		ret = MoveMessages(db.operator->(), m_accountId, isImap, m_folderId, -5, messageIds, count,
				   listener, &taskInserted);
		delete[] messageIds;
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 225);
			return false;
		}
		ret = DeleteMessagesBeyondOffset(db.operator->(), m_accountId, -5, g_env.m_maxListMessageCount);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 232);
			return false;
		}
	} else {
		ret = MoveMessages(db.operator->(), m_accountId, isImap, m_folderId, -5, m_messageIds,
				   m_messageCount, listener, &taskInserted);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 242);
			return false;
		}
		ret = DeleteMessagesBeyondOffset(db.operator->(), m_accountId, -5, g_env.m_maxListMessageCount);
		if (ret < 0) {
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 249);
			return false;
		}
	}
	if (taskInserted) {
		g_env.m_worker->GetTaskThread()->SetSequenceId(m_taskSequenceId);
		g_env.m_worker->GetTaskThread()->Start();
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestMessageMoveTrash::CheckParameter(EventListener *listener)
{
	return false;
}
