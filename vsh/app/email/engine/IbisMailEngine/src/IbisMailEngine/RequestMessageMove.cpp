#include "RequestMessageMove.h"
#include "../Data/Account.h"
#include "../Data/Message.h"
#include "../Data/Folder.h"
#include "../Data/MessageStatus.h"
#include "TaskThread.h"
#include "WorkerThread.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMessageMove.cpp")

RequestMessageMove::RequestMessageMove(int sequenceId)
	: EventRequest(sequenceId, 1271, 1277)
	, m_taskSequenceId(sequenceId)
	, m_accountId(0)
	, m_sourceFolderId(-6)
	, m_destinationFolderId(-6)
	, m_messageIds(NULL)
	, m_messageCount(0)
	, m_reserved(0)
{
}

RequestMessageMove::~RequestMessageMove()
{
	if (m_messageIds)
		emailFree(m_messageIds);
}

int RequestMessageMove::UpdateFolderUnreadCount(SqliteDatabase *db, int accountId,
						 int sourceId, int destinationId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> source;
	int ret = db->PrepareStatement(source.GetAddress(), SqlQuery::UpdateFolderUnreadCount(1));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	source->BindInt(":AccountID", accountId);
	source->BindInt(":FolderID", sourceId);
	ret = source->ExecuteUpdate();
	source->Close();
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	IbisAutoPtr<SqlitePreparedStatement> destination;
	ret = db->PrepareStatement(destination.GetAddress(), SqlQuery::UpdateFolderUnreadCount(2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	destination->BindInt(":AccountID", accountId);
	destination->BindInt(":FolderID", destinationId);
	ret = destination->ExecuteUpdate();
	destination->Close();
	db->Unlock();
	return ret;
}

int RequestMessageMove::GetMoveMessage(SqliteDatabase *db, int messageId, EmailMessage *message)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> statement;
	int ret = db->PrepareStatement(statement.GetAddress(), g_sqlSelectMessageById);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	statement->BindInt(":MessageID", messageId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> result;
	ret = statement->ExecuteQuery(result.GetAddress());
	if (ret != 0) {
		statement->Close();
		db->Unlock();
		return ret;
	}
	if (!result) {
		statement->Close();
		db->Unlock();
		return static_cast<int>(0x80106A04u);
	}

	if (result->Next(&ret)) {
		IbisAutoPtr<IbisInteger> accountId(result->GetInt(0, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> folderId(result->GetInt(1, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> id(result->GetInt(2, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> uid(result->GetString(3, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> from(result->GetString(4, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> to(result->GetString(5, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> cc(result->GetString(6, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> bcc(result->GetString(7, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> subject(result->GetString(8, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> sentDate(result->GetString(9, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> attachments(result->GetInt(10, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> preview(result->GetString(11, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> flags(result->GetInt(12, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> downloaded(result->GetInt(13, &ret));
		if (ret != 0) {
			statement->Close();
			db->Unlock();
			return ret;
		}

		message->accountId = accountId->value;
		message->folderId = folderId->value;
		message->SetMessageId(id->value);
		message->SetUid(uid->GetString());
		message->SetFromAddress(from->GetString());
		message->SetToAddress(to->GetString());
		message->SetCcAddress(cc->GetString());
		message->SetBccAddress(bcc->GetString());

		// This query populates the summary fields consumed by the move notification.
		message->SetReceivedDate(subject->GetString());
		message->SetReferences(sentDate->GetString());
		message->attachCount = attachments->value;
		message->SetCharset(preview->GetString());
		message->flags = flags->value;
		switch (downloaded->value) {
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
		ret = static_cast<int>(0x80106A95u);
	}

	statement->Close();
	db->Unlock();
	return ret;
}

__attribute__((noinline)) int RequestMessageMove::CheckFolders(const StringBase *sourcePath,
							       const StringBase *destinationPath)
{
	const int destinationId = m_destinationFolderId;
	const int sourceId = m_sourceFolderId;
	if (sourceId == destinationId)
		return 2;
	if (sourceId == 0 || destinationId == 0 || destinationId == -3 || destinationId == -4)
		return 1;
	if ((sourceId == -1 && !sourcePath) || (sourceId > 0 && !sourcePath) ||
	    (destinationId == -1 && !destinationPath) || (destinationId > 0 && !destinationPath))
		return 1;
	return 0;
}

__attribute__((noinline)) int RequestMessageMove::MoveMessages(
	SqliteDatabase *db, int accountId, bool isImap, int sourceId, int destinationId,
	const int *messageIds, int count, EventListener *listener, bool *taskInserted)
{
	IbisAutoPtr<EmailFolder> source(new EmailFolder());
	int ret = GetFolder(db, accountId, sourceId, source.Get());
	if (ret < 0)
		return ret == 0x80106A92 ? 0x80106AAD : ret;
	IbisAutoPtr<EmailFolder> destination(new EmailFolder());
	ret = GetFolder(db, accountId, destinationId, destination.Get());
	if (ret < 0)
		return ret == 0x80106A92 ? 0x80106AAE : ret;
	if (destination->flags & 1)
		return static_cast<int>(0x80106AAAu);

	int validation;
	if (isImap) {
		IbisAutoPtr<StringBase> sourcePath(
			new StringBase(source->folderPath ? source->folderPath->GetString() : NULL, -1));
		IbisAutoPtr<StringBase> destinationPath(
			new StringBase(destination->folderPath ? destination->folderPath->GetString() : NULL, -1));
		validation = CheckFolders(sourcePath.Get(), destinationPath.Get());
	} else if (m_sourceFolderId == m_destinationFolderId) {
		validation = 2;
	} else {
		validation = m_sourceFolderId == 0 || m_destinationFolderId == 0 ||
			     m_destinationFolderId == -3 || m_destinationFolderId == -4;
	}
	if (validation == 1)
		return static_cast<int>(0x80106AAFu);
	if (validation == 2)
		return 0;

	bool inTransaction = false;
	for (int index = 0; index < count; index++, messageIds++) {
		{
			IbisScopedLock lock(g_env.m_messageBufferMutex);
			RemoveMessageStatus(accountId, sourceId, *messageIds, listener, 1276, NULL);
		}
		IbisAutoPtr<EmailMessage> message(new EmailMessage());
		ret = GetMoveMessage(db, *messageIds, message.Get());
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
			update->process = 0;
			update->params[0] = new StringBase();
			update->params[1] = new StringBase();
			update->params[2] = new StringBase();
			update->params[3] = StringBase::ValueOf(destination->folderId);
			update->params[4] = new StringBase(destination->folderPath ? destination->folderPath->GetString() : NULL, -1);
			update->params[5] = new StringBase(destination->folderUid ? destination->folderUid->GetString() : NULL, -1);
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
		ret = MoveMessage(db, accountId, sourceId, destinationId, *messageIds, uid.Get(), isImap, sameFolder);
		if (ret < 0) {
			db->RollbackTransaction();
			return ret;
		}
		if (!(message->flags & 1))
			UpdateFolderUnreadCount(db, accountId, source->folderId, destination->folderId);
		{
			IbisScopedLock lock(g_env.m_messageBufferMutex);
			EmailMessageStatus *status = new EmailMessageStatus();
			EmailMessage *statusMessage = new EmailMessage();
			ret = GetMessageStatus(db, *messageIds, g_env.m_worker->m_listSortType, status, statusMessage);
			if (ret < 0)
				return ret;
			InsertMessageStatus(status, statusMessage, listener, 1276, NULL, false);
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

bool RequestMessageMove::Execute(EventListener *listener)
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 82);
		return false;
	}
	int ret = 0;
	IbisAutoPtr<EmailAccount> account(GetAccountDetail(db.operator->(), m_accountId, &ret));
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 91);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	const bool isImap = account->type == 0;
	bool ready = false;
	ret = IsInboxReady(db.operator->(), account.Get(), &ready);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 107);
		return false;
	}
	if (!ready) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AB9, 0, NULL, REQUEST_SOURCE, 111);
		return false;
	}
	bool taskInserted = false;
	ret = MoveMessages(db.operator->(), m_accountId, isImap, m_sourceFolderId, m_destinationFolderId,
			   m_messageIds, m_messageCount, listener, &taskInserted);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 119);
		return false;
	}
	ret = DeleteMessagesBeyondOffset(db.operator->(), m_accountId, m_destinationFolderId,
					 g_env.m_maxListMessageCount);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0, NULL, REQUEST_SOURCE, 126);
		return false;
	}
	if (taskInserted) {
		g_env.m_worker->GetTaskThread()->SetSequenceId(m_taskSequenceId);
		g_env.m_worker->GetTaskThread()->Start();
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestMessageMove::CheckParameter(EventListener *listener)
{
	return false;
}
