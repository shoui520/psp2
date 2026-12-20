#include "RequestNewMessageList.h"
#include "WorkerThread.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessagePartInfo.h"
#include "../Data/MessageStatus.h"
#include "../Protocol/IMAPMailDownloadManager.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/MailReceiveManager.h"
#include "../Protocol/ReceiveClientBase.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/System.h"
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestNewMessageList.cpp")

RequestNewMessageList::RequestNewMessageList(int sequenceId)
	: RequestMessageReceiveBase(sequenceId, 1100, 1107)
	, m_accountId(0)
	, m_folderId(-6)
{
}

void RequestNewMessageList::ClearParameter()
{
}

RequestNewMessageList::~RequestNewMessageList()
{
}

int RequestNewMessageList::ReceiveImapRange(EventListener *listener, EmailFolder *folder,
					    int startSeq, int endSeq, int maxListCount)
{
	SqliteDatabaseRef db;
	int ret = 0;
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	IbisAutoPtr<IMAPMailDownloadManager> client;
	IbisAutoPtr<ImapFetchInputStream> stream;
	IbisPointerVector<ImapFetchResponse> pending(false, true);
	{
		IbisScopedLock recvLock(g_env.m_receiveProtocolMutex);
		if (IsCanceled(true)) {
			if (listener != NULL)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		client.Reset(static_cast<IMAPMailDownloadManager *>(
			g_env.m_receiveManager->CreateReceiveClient(m_accountId, 0, &ret)));
		if (ret < 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 825);
			return ret;
		}

		client->SetRequest(this);
		client->SetAccountId(m_accountId);
		client->SetFolderId(m_folderId);
		client->SetMessageId(-1);
		client->SetTargetType(m_worker->m_listSortType);
		const char *folderPath = folder->folderPath ? folder->folderPath->GetString() : NULL;
		IbisAutoPtr<StringBase> mailbox(new StringBase(folderPath, -1));
		client->SetMailbox(mailbox->GetString());

		stream.Reset(client->FetchRange(db.operator->(), startSeq, endSeq, &ret));
		if (ret < 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
						  NULL, REQUEST_SOURCE, 838);
			return ret;
		}

		for (;;) {
			if (IsCanceled(false)) {
				if (listener != NULL)
					listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
				return -1;
			}
			ImapFetchResponse *resp = client->ReadNextFetchResponse(stream.Get(), &ret);
			if (ret != 0) {
				stream->Close();
				if (listener != NULL)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  ret, 0, NULL, REQUEST_SOURCE, 853);
				if (resp != NULL)
					delete resp;
				return ret;
			}
			if (resp == NULL)
				break;

			ret = client->CheckAndUpdateFlags(db.operator->(), resp);
			if (ret < 0 || ret > 2) {
				stream->Close();
				if (listener != NULL)
					listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
							  ret, 0, NULL, REQUEST_SOURCE, 863);
				delete resp;
				return ret;
			}
			if (ret == 0) {
				pending.Add(resp);
				continue;
			}

			bool flagChanged = (ret != 2);
			db.Get()->Lock();
			{
				IbisScopedLock bufLock(g_env.m_messageBufferMutex);
				int idx = m_worker->FindMessageIndex(client->GetStatusCode());
				if (idx >= 0 && flagChanged) {
					int version = ++m_worker->m_listVersion;
					EmailMessagePartInfo *info = new EmailMessagePartInfo();
					info->index = idx;
					info->updateType = 1;
					info->count = m_worker->GetMessageCount();
					info->version = version;
					EmailMessage *msg = client->LoadMessage(db.operator->(), &ret);
					info->SetData(msg);
					if (ret < 0) {
						if (listener != NULL)
							listener->OnError(m_eventRequest,
									  m_eventRequest->GetEventId(),
									  ret, 0, NULL, REQUEST_SOURCE, 897);
						stream->Close();
						db.Get()->Unlock();
						delete info;
						delete resp;
						return ret;
					}
					if (listener != NULL)
						listener->OnSuccess(m_eventRequest, 1106, info);
					else
						delete info;
				}
				db.Get()->Unlock();
			}
			ret = 0;
			delete resp;
		}

		stream->Close();
	}

	for (int i = 0; i < pending.GetCount(); ++i) {
		if (IsCanceled(false)) {
			if (listener != NULL)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		ImapFetchResponse *resp = pending.GetAt(i);
		client->SetMessageUid(resp->uid->GetString());
		int stats[3] = { 0, 0, 0 };
		int procRet = client->ProcessFetchResponse(db.operator->(), resp, stats);
		AddConsoleMessageCounters(stats[0], stats[1], stats[2]);
		if (procRet == static_cast<int>(0x8001001Cu) ||
		    procRet == static_cast<int>(0x80106A6Cu)) {
			IbisAutoPtr<EmailMessage> curMsg(client->LoadMessage(db.operator->(), &ret));
			if (ret < 0 && ret != static_cast<int>(0x80106A95u)) {
				if (listener != NULL)
					listener->OnError(m_eventRequest,
							  m_eventRequest->GetEventId(), ret, 0,
							  NULL, REQUEST_SOURCE, 931);
				return ret;
			}
			bool reachedCurrent = false;
			bool hasCurMsg = (ret != static_cast<int>(0x80106A95u));
			int curAcc = m_accountId;
			int curFld = m_folderId;
			int curMsgId = -1;
			const char *curSentDate = NULL;
			if (hasCurMsg) {
				curAcc = curMsg->accountId;
				curFld = curMsg->folderId;
				curMsgId = curMsg->messageId;
				if (curMsg->receivedDate != NULL)
					curSentDate = curMsg->receivedDate->GetString();
			}
			int freeRet = FreeDiskSpaceForReceive(&reachedCurrent, curAcc, curFld,
							      curMsgId, curSentDate, listener,
							      1106, NULL, db.operator->());
			if (freeRet < 0) {
				int outErr = (freeRet == static_cast<int>(0x80106AB4u))
						     ? procRet
						     : freeRet;
				if (listener != NULL)
					listener->OnError(m_eventRequest,
							  m_eventRequest->GetEventId(), procRet, 0,
							  NULL, REQUEST_SOURCE, 953);
				stream->Close();
				return outErr;
			}
			if (!reachedCurrent)
				--i;
			if (hasCurMsg) {
				int delRet = DeleteMessageRecord(db.operator->(), m_accountId,
								 m_folderId,
								 client->GetStatusCode(),
								 listener, 1106, NULL);
				if (delRet < 0) {
					if (listener != NULL)
						listener->OnError(m_eventRequest,
								  m_eventRequest->GetEventId(),
								  delRet, 0, NULL, REQUEST_SOURCE,
								  965);
					return delRet;
				}
			}
			continue;
		}
		if (procRet < 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  procRet, 0, NULL, REQUEST_SOURCE, 972);
			stream->Close();
			return procRet;
		}
		if (!m_active) {
			EmailMessagePartInfo *info = new EmailMessagePartInfo();
			info->updateType = 2;
			info->index = -1;
			info->count = -1;
			info->version = -1;
			info->SetData(NULL);
			if (listener != NULL)
				listener->OnSuccess(m_eventRequest, 1106, info);
			continue;
		}

		EmailMessage *msg = client->LoadMessage(db.operator->(), &ret);
		if (ret < 0) {
			if (ret == static_cast<int>(0x80106A95u)) {
				if (msg != NULL)
					delete msg;
				break;
			}
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 983);
			stream->Close();
			if (msg != NULL)
				delete msg;
			return ret;
		}

		EmailMessageStatus *st = client->CreateMessageStatus(NULL);
		IbisScopedLock bufLock(g_env.m_messageBufferMutex);
		ret = InsertMessageStatus(st, msg, listener, 1106, NULL, true);
		if (m_worker->GetMessageCount() > maxListCount) {
			int lastIdx = m_worker->m_messages->GetCount() - 1;
			EmailMessageStatus *last = m_worker->m_messages->GetAt(lastIdx);
			int removedIdx = 0;
			ret = m_worker->RemoveMessageStatus(last->accountId, last->folderId,
							    last->messageId, &removedIdx);
			if (ret < 0) {
				if (listener != NULL)
					listener->OnError(m_eventRequest,
							  m_eventRequest->GetEventId(), ret, 0,
							  NULL, REQUEST_SOURCE, 1004);
				stream->Close();
				return ret;
			}
			if (removedIdx >= 0) {
				int version = ++m_worker->m_listVersion;
				int count = m_worker->GetMessageCount();
				EmailMessagePartInfo *info = new EmailMessagePartInfo();
				info->updateType = 3;
				info->index = removedIdx;
				info->count = count;
				info->version = version;
				info->SetData(NULL);
				if (listener != NULL)
					listener->OnSuccess(m_eventRequest, 1106, info);
			}
		}
	}
	return 0;
}

int RequestNewMessageList::GetUndownloadedMessageIds(SqliteDatabase *db, int accountId,
						     int folderId,
						     IbisPointerVector<IbisInteger> *outIds)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectUndownloadedMessages);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":DownloadedFlag", -3);
	stmt->BindInt(":StatusFlag", 3);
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
		return static_cast<int>(0x80106A04u);
	}
	while (rs->Next(&ret)) {
		IbisInteger *msgId = rs->GetInt(2, &ret);
		if (ret != 0) {
			if (msgId != NULL)
				delete msgId;
			break;
		}
		outIds->Add(msgId);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestNewMessageList::DeleteUndownloadedMessages(SqliteDatabase *db, EventListener *listener,
						      int eventId, EventResultBase *result)
{
	IbisScopedLock lock(g_env.m_messageIdMutex);
	IbisAutoPtr<IbisPointerVector<IbisInteger> > ids(
		new IbisPointerVector<IbisInteger>(false, true));
	IbisAutoPtr<StringBase> idList(new StringBase());
	int ret = GetUndownloadedMessageIds(db, m_accountId, m_folderId, ids.Get());
	if (ret < 0)
		return ret;
	for (int i = 0; i < ids->GetCount(); ++i) {
		if (!m_worker->IsLoadingMessageId(ids->GetAt(i)->value)) {
			IbisAutoPtr<StringBase> val(StringBase::ValueOf(ids->GetAt(i)->value));
			idList->Append(val.Get());
			idList->Append(",", -1);
		}
	}
	if (idList->GetLength() > 0)
		idList.Reset(idList->Substring(0, idList->GetLength() - 1));
	if (idList->GetLength() > 0) {
		if (!db->BeginTransaction())
			return db->GetLastError();
		ret = DeleteMessageRecords(db, m_accountId, m_folderId, idList.Get(), listener,
					   eventId, result);
		if (ret != 0) {
			db->RollbackTransaction();
			return ret;
		}
		if (!db->CommitTransaction()) {
			int err = db->GetLastError();
			db->RollbackTransaction();
			return err;
		}
	}
	return 0;
}

int RequestNewMessageList::MarkMessageListUndownloaded(SqliteDatabase *db, int accountId,
						       int folderId, StringBase *excludeIds)
{
	IbisAutoPtr<StringBase> sql;
	if (excludeIds != NULL && excludeIds->GetLength() > 0) {
		IbisAutoPtr<StringBase> tmpl(
			new StringBase(SqlQuery::UpdateMessageListDownloadedFlag(6), -1));
		sql.Reset(tmpl->Replace(":MessageID", excludeIds->GetString()));
	} else {
		sql.Reset(new StringBase(SqlQuery::UpdateMessageListDownloadedFlag(5), -1));
	}
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":DownloadedFlag", -3);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":StatusFlag", 3);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int RequestNewMessageList::MarkMessagePartsUndownloaded(SqliteDatabase *db, int accountId,
							int folderId, StringBase *excludeIds)
{
	IbisAutoPtr<StringBase> sql;
	if (excludeIds != NULL && excludeIds->GetLength() > 0) {
		IbisAutoPtr<StringBase> tmpl(
			new StringBase(SqlQuery::UpdateMessagePartDownloadedFlag(6), -1));
		sql.Reset(tmpl->Replace(":MessageID", excludeIds->GetString()));
	} else {
		sql.Reset(new StringBase(SqlQuery::UpdateMessagePartDownloadedFlag(5), -1));
	}
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":DownloadedFlag", -3);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":StatusFlag", 3);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

__attribute__((noinline)) int RequestNewMessageList::MarkMessagesUndownloaded(SqliteDatabase *db, int accountId,
						    int folderId, StringBase *excludeIds)
{
	int ret = MarkMessagePartsUndownloaded(db, accountId, folderId, excludeIds);
	if (ret == 0)
		return MarkMessageListUndownloaded(db, accountId, folderId, excludeIds);
	return ret;
}

int RequestNewMessageList::CheckMessageUidExists(SqliteDatabase *db, int accountId, int folderId,
						 const char *uid)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectMessageByUid);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindText(":MessageUID", uid);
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
		return static_cast<int>(0x80106A04u);
	}
	ret = rs->Next(&ret) ? 0 : static_cast<int>(0x80106A95u);
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestNewMessageList::CheckMessageUidExists(SqliteDatabase *db, int accountId, int folderId,
						 int uid)
{
	IbisAutoPtr<StringBase> uidStr(StringBase::ValueOf(uid));
	const char *text = "";
	if (uidStr.Get() != NULL && uidStr->GetString() != NULL && uidStr->GetLength() > 0)
		text = uidStr->GetString();
	return CheckMessageUidExists(db, accountId, folderId, text);
}

int RequestNewMessageList::UpdateAccountUnreadCount(SqliteDatabase *db, int accountId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountUnreadSum());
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
		stmt->Close();
		db->Unlock();
		return static_cast<int>(0x80106A04u);
	}
	int unread = 0;
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> val(rs->GetInt(13, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		unread = val->value;
	} else {
		ret = static_cast<int>(0x80106A92u);
	}
	stmt->Close();
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateAccountUnreadCount(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":UnreadCount", unread);
	stmt->BindInt(":AccountID", accountId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestNewMessageList::UpdateFolderUnreadCount(SqliteDatabase *db, int accountId, int folderId,
						   int unreadCount)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateFolderUnreadCount(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":UnreadCount", unreadCount);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int RequestNewMessageList::ReceiveImapNew(EventListener *listener)
{
	SqliteDatabaseRef db;
	int ret = 0;
	IbisAutoPtr<EmailFolder> folder(GetFolder(db.operator->(), m_accountId, m_folderId, &ret));
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 462);
		return ret;
	}
	if (folder.Get() == NULL) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  static_cast<int>(0x80106A92u), 0, NULL,
					  REQUEST_SOURCE, 469);
		return static_cast<int>(0x80106A92u);
	}
	if ((folder->flags & 1) != 0 || folder->folderPath == NULL ||
	    folder->folderPath->IsEmpty()) {
		return 0;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	{
		IbisScopedLock recvLock(g_env.m_receiveProtocolMutex);
		if (IsCanceled(true)) {
			if (listener != NULL)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}
		if (g_env.m_receiveManager == NULL)
			return static_cast<int>(0x80106A1Du);

		int statusErr = 0;
		const char *folderPath =
			folder->folderPath ? folder->folderPath->GetString() : NULL;
		IbisAutoPtr<ImapStatusResult> statusRes(
			g_env.m_receiveManager->GetImapFolderStatus(
				m_accountId, folderPath, "UIDVALIDITY UNSEEN", &statusErr));
		if (statusErr != 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  statusErr, 0,
						  g_env.m_receiveManager->GetServerMessage(),
						  REQUEST_SOURCE, 511);
			return statusErr;
		}
		if (statusRes.Get() == NULL || statusRes->uidValidity == NULL) {
			statusErr = static_cast<int>(0x80106A10u);
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  statusErr, 0,
						  g_env.m_receiveManager->GetServerMessage(),
						  REQUEST_SOURCE, 516);
			return statusErr;
		}
		const char *localUidValidity =
			folder->folderUid ? folder->folderUid->GetString() : NULL;
		if (email_strcasecmp(statusRes->uidValidity->GetString(), localUidValidity) != 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  static_cast<int>(0x80106AACu), 0, NULL,
						  REQUEST_SOURCE, 522);
			return static_cast<int>(0x80106AACu);
		}
		if (!db.Get()->BeginTransaction()) {
			ret = db.Get()->GetLastError();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 531);
			return ret;
		}
		ret = UpdateFolderUnreadCount(db.operator->(), m_accountId, m_folderId,
					      statusRes->unseen);
		if (ret != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 539);
			return ret;
		}
		ret = UpdateAccountUnreadCount(db.operator->(), m_accountId);
		if (ret != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 547);
			return ret;
		}
		if (!db.Get()->CommitTransaction()) {
			ret = db.Get()->GetLastError();
			db.Get()->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 555);
			return ret;
		}
		IbisAutoPtr<IbisInteger> unseenObj(new IbisInteger(statusRes->unseen));
		if (listener != NULL)
			listener->OnSuccess(m_eventRequest, 1108, unseenObj.Release());
	}

	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	const char *folderPath = folder->folderPath ? folder->folderPath->GetString() : NULL;
	IbisAutoPtr<ImapSelectResult> selectRes;
	{
		IbisScopedLock recvLock(g_env.m_receiveProtocolMutex);
		if (g_env.m_receiveManager != NULL) {
			ret = 0;
			selectRes.Reset(g_env.m_receiveManager->SelectImapFolder(
				m_accountId, folderPath, &ret));
		} else {
			ret = static_cast<int>(0x80106A1Du);
		}
	}
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 578);
		return ret;
	}
	if (selectRes.Get() == NULL) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  static_cast<int>(0x80106A92u), 0, NULL,
					  REQUEST_SOURCE, 582);
		return static_cast<int>(0x80106A92u);
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	int exists = selectRes->exists;
	int curCount = m_worker->GetMessageCount();
	int syncCount = static_cast<int>(g_env.m_syncMessageCount);
	int rangeLen = (syncCount >= curCount) ? syncCount : curCount;
	int rangeStart = exists - rangeLen + 1;
	if (rangeStart <= 0)
		rangeStart = 1;
	int rangeEnd = (exists <= 0) ? 1 : exists;
	char seqRange[24];
	sceClibSnprintf(seqRange, sizeof(seqRange), "%d:%d", rangeStart, rangeEnd);

	IbisAutoPtr<ImapUidList> uidList;
	{
		IbisScopedLock recvLock(g_env.m_receiveProtocolMutex);
		if (g_env.m_receiveManager != NULL) {
			ret = 0;
			uidList.Reset(g_env.m_receiveManager->UidSearch(m_accountId, folderPath,
									seqRange, &ret));
		} else {
			ret = static_cast<int>(0x80106A1Du);
		}
	}
	if (ret < 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 612);
		return ret;
	}
	if (uidList.Get() == NULL) {
		ret = static_cast<int>(0x80106A04u);
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 617);
		return ret;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	if (uidList->count <= 0) {
		if (!db.Get()->BeginTransaction()) {
			ret = db.Get()->GetLastError();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 635);
			return ret;
		}
		ret = MarkMessagesUndownloaded(db.operator->(), m_accountId, m_folderId, NULL);
		if (ret != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 643);
			return ret;
		}
		if (!db.Get()->CommitTransaction()) {
			ret = db.Get()->GetLastError();
			db.Get()->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 651);
			return ret;
		}
		ret = DeleteUndownloadedMessages(db.operator->(), listener, 1106, NULL);
		if (ret < 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 658);
			return ret;
		}
		return 0;
	}

	ret = CheckMessageUidExists(db.operator->(), m_accountId, m_folderId, uidList->uids[0]);
	if (ret == static_cast<int>(0x80106A95u)) {
		if (!db.Get()->BeginTransaction()) {
			ret = db.Get()->GetLastError();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 681);
			return ret;
		}
		IbisAutoPtr<StringBase> excludeIds(new StringBase());
		{
			IbisScopedLock bufLock(g_env.m_messageBufferMutex);
			if (m_worker->m_messages != NULL) {
				int count = m_worker->m_messages->GetCount();
				for (int i = 0; i < count; ++i) {
					IbisAutoPtr<StringBase> val(StringBase::ValueOf(
						m_worker->m_messages->GetAt(i)->messageId));
					excludeIds->Append(val.Get());
					if (i + 1 < count)
						excludeIds->Append(",", -1);
				}
			}
		}
		ret = MarkMessagesUndownloaded(db.operator->(), m_accountId, m_folderId,
					       excludeIds.Get());
		if (ret != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 710);
			return ret;
		}
		if (!db.Get()->CommitTransaction()) {
			ret = db.Get()->GetLastError();
			db.Get()->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 718);
			return ret;
		}
		ret = DeleteUndownloadedMessages(db.operator->(), listener, 1106, NULL);
		if (ret < 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 724);
			return ret;
		}
	}

	IbisAutoPtr<IbisPointerVector<EmailMessageStatus> > statusList(
		new IbisPointerVector<EmailMessageStatus>(false, true));
	IbisAutoPtr<IbisPointerVector<EmailMessage> > messageList(
		new IbisPointerVector<EmailMessage>(false, true));
	int listCount = 0;
	int sortType = 0;
	{
		IbisScopedLock bufLock(g_env.m_messageBufferMutex);
		listCount = m_worker->GetMessageCount();
		sortType = m_worker->m_listSortType;
	}
	ret = GetMessageList(db.operator->(), m_accountId, m_folderId, sortType, 0, listCount,
			     statusList.Get(), messageList.Get(), true);
	if (ret != 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 745);
		return ret;
	}

	ret = SyncDeletedImapMessages(db.operator->(), m_accountId, folder.Get(), statusList.Get(),
				      messageList.Get(), m_listener, 1106);
	if (ret < 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 750);
		return ret;
	}

	int fetchStart = 1;
	int maxListCount = 0;
	{
		IbisScopedLock bufLock(g_env.m_messageBufferMutex);
		int count = m_worker->GetMessageCount();
		int syncMax = static_cast<int>(g_env.m_syncMessageCount);
		if (syncMax > count) {
			fetchStart = selectRes->exists - syncMax + 1;
			if (fetchStart <= 0)
				fetchStart = 1;
		} else {
			fetchStart = selectRes->exists - count + 1;
			if (fetchStart <= 0)
				fetchStart = 1;
		}
		maxListCount = (count < syncMax) ? syncMax : count;
	}

	ret = ReceiveImapRange(listener, folder.Get(), fetchStart, selectRes->exists, maxListCount);
	if (ret != 0)
		return ret;

	ret = DeleteMessagesBeyondOffset(db.operator->(), m_accountId, m_folderId,
					 g_env.m_maxListMessageCount);
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 793);
		return ret;
	}
	return 0;
}

int RequestNewMessageList::ReceivePop3New(EventListener *listener)
{
	if (m_folderId != -1)
		return 0;

	SqliteDatabase *db = SqliteDatabase::GetInstance();
	if (db == NULL) {
		int err = SqliteDatabase::GetInitializeError();
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 199);
		return err;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	int totalServer = 0;
	int ret = g_env.m_receiveManager->GetPop3MessageCount(m_accountId, 0, &totalServer);
	if (ret != 0) {
		if (listener != NULL) {
			StringBase *srvMsg = g_env.m_receiveManager
						     ? g_env.m_receiveManager->GetServerMessage()
						     : NULL;
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  srvMsg, REQUEST_SOURCE, 213);
		}
		return ret;
	}
	if (totalServer == 0)
		return 0;
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	int startSeq = 1;
	int endSeq = totalServer;
	int maxListCount = 0;
	{
		IbisScopedLock bufLock(g_env.m_messageBufferMutex);
		int count = m_worker->GetMessageCount();
		int syncMax = static_cast<int>(g_env.m_syncMessageCount);
		maxListCount = (count < syncMax) ? syncMax : count;
		if (maxListCount < totalServer)
			startSeq = totalServer - maxListCount + 1;
	}

	bool allSkipped = true;
	for (;;) {
		for (int seq = startSeq; seq <= endSeq; ++seq) {
			if (IsCanceled(false))
				break;
			IbisAutoPtr<ReceiveClientBase> client(
				g_env.m_receiveManager->CreateReceiveClient(m_accountId, 0, &ret));
			if (ret < 0)
				return ret;

			client->SetRequest(this);
			client->SetAccountId(m_accountId);
			client->SetFolderId(m_folderId);
			client->SetMessageId(seq);
			client->SetTargetType(m_worker->m_listSortType);
			client->SetCheckUidLimit(false);

			int stats[3] = { 0, 0, 0 };
			ret = client->ReceiveMessage(db, stats);
			AddConsoleMessageCounters(stats[0], stats[1], stats[2]);
			if (ret == static_cast<int>(0x8001001Cu) ||
			    ret == static_cast<int>(0x80106A6Cu)) {
				int diskErr = ret;
				IbisAutoPtr<EmailMessage> curMsg(client->LoadMessage(db, &ret));
				if (ret < 0 && ret != static_cast<int>(0x80106A95u)) {
					if (listener != NULL)
						listener->OnError(m_eventRequest,
								  m_eventRequest->GetEventId(),
								  ret, 0, NULL, REQUEST_SOURCE,
								  277);
					return ret;
				}
				bool reachedCurrent = false;
				bool hasCurMsg = (ret != static_cast<int>(0x80106A95u));
				int curAcc = m_accountId;
				int curFld = m_folderId;
				int curMsgId = -1;
				const char *curSentDate = NULL;
				if (hasCurMsg) {
					curAcc = curMsg->accountId;
					curFld = curMsg->folderId;
					curMsgId = curMsg->messageId;
					if (curMsg->receivedDate != NULL)
						curSentDate = curMsg->receivedDate->GetString();
				}
				ret = FreeDiskSpaceForReceive(&reachedCurrent, curAcc, curFld,
							      curMsgId, curSentDate, listener,
							      1106, NULL, db);
				if (ret < 0) {
					if (ret == static_cast<int>(0x80106AB4u))
						ret = diskErr;
					if (listener != NULL)
						listener->OnError(m_eventRequest,
								  m_eventRequest->GetEventId(),
								  diskErr, 0, NULL, REQUEST_SOURCE,
								  299);
					return ret;
				}
				if (!reachedCurrent)
					--seq;
				if (hasCurMsg) {
					ret = DeleteMessageRecord(db, m_accountId, m_folderId,
								  client->GetStatusCode(),
								  m_listener, 1106, NULL);
					if (ret < 0) {
						if (listener != NULL)
							listener->OnError(
								m_eventRequest,
								m_eventRequest->GetEventId(), ret,
								0, NULL, REQUEST_SOURCE, 310);
						return ret;
					}
				}
				continue;
			}
			if (ret < 0) {
				if (listener != NULL)
					listener->OnError(m_eventRequest,
							  m_eventRequest->GetEventId(), ret, 0,
							  NULL, REQUEST_SOURCE, 317);
				return ret;
			}

			bool alreadyExists = false;
			if (ret == 1) {
				const char *uidRaw = client->GetMessageUid()
							     ? client->GetMessageUid()->GetString()
							     : "";
				IbisAutoPtr<StringBase> uidCopy(new StringBase(uidRaw, -1));
				const char *uidText =
					(uidCopy.Get() != NULL && uidCopy->GetString() != NULL &&
					 uidCopy->GetLength() > 0)
						? uidCopy->GetString()
						: "";
				ret = CheckMessageUidExists(db, m_accountId, m_folderId, uidText);
				if (ret == static_cast<int>(0x80106A95u)) {
					ret = 0;
					continue;
				}
				if (ret < 0) {
					if (listener != NULL)
						listener->OnError(m_eventRequest,
								  m_eventRequest->GetEventId(),
								  ret, 0, NULL, REQUEST_SOURCE,
								  331);
					return ret;
				}
				alreadyExists = true;
			}

			if (m_active) {
				EmailMessage *msg = client->LoadMessage(db, &ret);
				if (ret < 0) {
					if (ret == static_cast<int>(0x80106A95u)) {
						if (msg != NULL)
							delete msg;
						allSkipped = false;
						break;
					}
					if (listener != NULL)
						listener->OnError(m_eventRequest,
								  m_eventRequest->GetEventId(),
								  ret, 0, NULL, REQUEST_SOURCE,
								  346);
					if (msg != NULL)
						delete msg;
					return ret;
				}
				EmailMessageStatus *st = client->CreateMessageStatus(msg);
				IbisScopedLock bufLock(g_env.m_messageBufferMutex);
				ret = InsertMessageStatus(st, msg, listener, 1106, NULL, true);
				if (m_worker->GetMessageCount() > maxListCount) {
					int lastIdx = m_worker->m_messages->GetCount() - 1;
					EmailMessageStatus *last =
						m_worker->m_messages->GetAt(lastIdx);
					int removedIdx = 0;
					ret = m_worker->RemoveMessageStatus(
						last->accountId, last->folderId, last->messageId,
						&removedIdx);
					if (ret < 0) {
						if (listener != NULL)
							listener->OnError(
								m_eventRequest,
								m_eventRequest->GetEventId(), ret,
								0, NULL, REQUEST_SOURCE, 363);
						return ret;
					}
					if (removedIdx >= 0) {
						int version = ++m_worker->m_listVersion;
						int count = m_worker->GetMessageCount();
						EmailMessagePartInfo *info =
							new EmailMessagePartInfo();
						info->updateType = 3;
						info->index = removedIdx;
						info->count = count;
						info->version = version;
						info->SetData(NULL);
						if (listener != NULL)
							listener->OnSuccess(m_eventRequest, 1106,
									    info);
					}
				}
			} else if (!alreadyExists) {
				EmailMessagePartInfo *info = new EmailMessagePartInfo();
				info->updateType = 2;
				info->index = -1;
				info->count = -1;
				info->version = -1;
				info->SetData(NULL);
				if (listener != NULL)
					listener->OnSuccess(m_eventRequest, 1106, info);
			}

			ret = DeletePopOverflowMessages(1, m_accountId, listener, 1106, NULL, db);
			if (ret < 0) {
				if (listener != NULL)
					listener->OnError(m_eventRequest,
							  m_eventRequest->GetEventId(), ret, 0,
							  NULL, REQUEST_SOURCE, 395);
				return ret;
			}
			allSkipped = false;
		}

		if (!allSkipped || startSeq <= 1)
			break;
		if (m_active) {
			IbisScopedLock bufLock(g_env.m_messageBufferMutex);
			if (m_worker->GetMessageCount() > 0)
				break;
		} else {
			int count = 0;
			ret = GetFolderCount(db, g_sqlSelectMessageCount, m_accountId, m_folderId,
					     &count);
			if (ret < 0) {
				if (listener != NULL)
					listener->OnError(m_eventRequest,
							  m_eventRequest->GetEventId(), ret, 0,
							  NULL, REQUEST_SOURCE, 412);
				return ret;
			}
			if (count > 0)
				break;
		}
		--startSeq;
		endSeq = startSeq;
	}

	if (m_folderId == -1) {
		IbisAutoPtr<IbisInteger> unreadCount;
		ret = GetFolderUnreadCount(db, m_accountId, m_folderId, unreadCount.GetAddress());
		if (ret < 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  ret, 0, NULL, REQUEST_SOURCE, 431);
			return ret;
		}
		if (listener != NULL)
			listener->OnSuccess(m_eventRequest, 1108, unreadCount.Release());
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}
	return 0;
}

bool RequestNewMessageList::Execute(EventListener *listener)
{
	if (listener != NULL)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;

	m_listener = listener;
	if (m_active && !m_worker->m_listLoaded) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  static_cast<int>(0x80106AB0u), 0, NULL,
					  REQUEST_SOURCE, 94);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL,
					  REQUEST_SOURCE, 111);
		return false;
	}
	if (AcquireReceiveConnection(db.operator->(), m_accountId, listener, this) != 0)
		return false;
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	int ret = (g_env.m_receiveManager->GetProtocolType() == 1)
			  ? ReceivePop3New(listener)
			  : ReceiveImapNew(listener);
	if (ret != 0)
		return false;

	if (listener != NULL)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

void RequestNewMessageList::OnSocketEvent(int event)
{
	switch (event) {
	case 0:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1102, NULL);
		break;
	case 1:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1103, NULL);
		break;
	case 2:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1104, NULL);
		break;
	case 3:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1105, NULL);
		break;
	default:
		break;
	}
}

bool RequestNewMessageList::CheckParameter(EventListener *listener)
{
	(void)listener;
	return false;
}
