#include "RequestMoreMessageList.h"
#include "WorkerThread.h"
#include "../Data/Account.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessageStatus.h"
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

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestMoreMessageList.cpp")

RequestMoreMessageList::RequestMoreMessageList(int sequenceId)
	: RequestMessageReceiveBase(sequenceId, 1110, 1117)
	, m_accountId(0)
	, m_folderId(-6)
{
}

void RequestMoreMessageList::ClearParameter()
{
}

RequestMoreMessageList::~RequestMoreMessageList()
{
}

int RequestMoreMessageList::GetMessageByUid(SqliteDatabase *db, int sortType, const char *uid,
					    EmailMessageStatus *status, EmailMessage *message)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectMessageByUid);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", m_accountId);
	stmt->BindInt(":FolderID", m_folderId);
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

	if (rs->Next(&ret)) {
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> colAccountId(rs->GetInt(0, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> colFolderId(rs->GetInt(1, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> colMessageId(rs->GetInt(2, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> colUid(rs->GetString(3, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> colFrom(rs->GetString(4, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> colTo(rs->GetString(5, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> colCc(rs->GetString(6, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> colBcc(rs->GetString(7, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> colSubject(rs->GetString(8, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> colSentDate(rs->GetString(9, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> colAttachCount(rs->GetInt(10, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<StringBase> colPreviewBody(rs->GetString(11, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> colFlag(rs->GetInt(12, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> colDownloadedFlag(rs->GetInt(13, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		if (colDownloadedFlag->value == -3) {
			stmt->Close();
			db->Unlock();
			return 1;
		}

		status->accountId = colAccountId->value;
		status->folderId = colFolderId->value;
		status->messageId = colMessageId->value;
		if (sortType == 2 || sortType == 3) {
			StringBase *key = new StringBase(colFrom.Get());
			if (status->sortKey != NULL)
				delete status->sortKey;
			status->sortKey = key;
		} else if (sortType == 4 || sortType == 5) {
			StringBase *key = new StringBase(colSubject.Get());
			if (status->sortKey != NULL)
				delete status->sortKey;
			status->sortKey = key;
		} else {
			StringBase *key = new StringBase(colSentDate.Get());
			if (status->sortKey != NULL)
				delete status->sortKey;
			status->sortKey = key;
		}
		if ((colFlag->value & 1) != 0)
			status->flags |= 1;
		else
			status->flags &= ~1;
		status->flags = colFlag->value;

		message->accountId = colAccountId->value;
		message->folderId = colFolderId->value;
		message->SetMessageId(colMessageId->value);
		message->SetUid(colUid->GetString());
		message->SetFromAddress(colFrom->GetString());
		message->SetToAddress(colTo->GetString());
		message->SetCcAddress(colCc->GetString());
		message->SetBccAddress(colBcc->GetString());
		if (message->subject != NULL) {
			delete message->subject;
			message->subject = NULL;
		}
		message->subject = new StringBase(colSubject->GetString(), -1);
		message->SetReceivedDate(colSentDate->GetString());
		message->attachCount = colAttachCount->value;
		message->SetCharset(colPreviewBody->GetString());
		message->flags = colFlag->value;
		if (colDownloadedFlag->value == 1)
			message->receiveStatus = 1;
		else if (colDownloadedFlag->value == -1)
			message->receiveStatus = -1;
		else if (colDownloadedFlag->value == -3)
			message->receiveStatus = -3;
	} else {
		ret = static_cast<int>(0x80106A95u);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestMoreMessageList::ReceiveImapMore(SqliteDatabase *db, EmailFolder *folder)
{
	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 0;
	}

	int ret = 0;
	const char *folderPath = folder->folderPath ? folder->folderPath->GetString() : NULL;
	IbisAutoPtr<ImapStatusResult> statusRes(
		g_env.m_receiveManager->GetImapFolderStatus(m_accountId, folderPath, "UIDVALIDITY", &ret));
	if (ret != 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    g_env.m_receiveManager->GetServerMessage(),
					    REQUEST_SOURCE, 521);
		return ret;
	}
	if (statusRes.Get() == NULL || statusRes->uidValidity == NULL) {
		ret = static_cast<int>(0x80106A10u);
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    g_env.m_receiveManager->GetServerMessage(),
					    REQUEST_SOURCE, 526);
		return ret;
	}
	const char *localUidValidity = folder->folderUid ? folder->folderUid->GetString() : NULL;
	if (email_strcasecmp(statusRes->uidValidity->GetString(), localUidValidity) != 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					    static_cast<int>(0x80106AACu), 0, NULL,
					    REQUEST_SOURCE, 532);
		return static_cast<int>(0x80106AACu);
	}

	IbisAutoPtr<ImapSelectResult> selectRes(
		g_env.m_receiveManager->SelectImapFolder(m_accountId, folderPath, &ret));
	if (ret != 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 539);
		return ret;
	}
	if (selectRes.Get() == NULL) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					    static_cast<int>(0x80106AABu), 0, NULL,
					    REQUEST_SOURCE, 543);
		return static_cast<int>(0x80106A92u);
	}

	int totalServer = selectRes->exists;
	int moreCount = static_cast<int>(g_env.m_moreMessageCount);
	int sortType = 0;
	int loadedCount = 0;
	int startSeq = 0;
	int endSeq = 0;
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		sortType = m_worker->m_listSortType;
		loadedCount = m_worker->GetMessageCount();
		endSeq = totalServer - loadedCount;
		if (endSeq <= 0)
			endSeq = totalServer;
		startSeq = endSeq - moreCount + 1;
		if (startSeq <= 0)
			startSeq = 1;
	}

	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	IbisAutoPtr<IbisPointerVector<EmailMessageStatus> > statusList(
		new IbisPointerVector<EmailMessageStatus>(false, true));
	IbisAutoPtr<IbisPointerVector<EmailMessage> > messageList(
		new IbisPointerVector<EmailMessage>(false, true));
	ret = GetMessageList(db, m_accountId, folder->folderId, sortType, loadedCount,
			     moreCount + 1, statusList.Get(), messageList.Get(), false);
	if (ret != 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 589);
		return ret;
	}

	int resultCode = 0;
	if (statusList->GetCount() > moreCount) {
		statusList->RemoveAt(statusList->GetCount() - 1, true);
		messageList->RemoveAt(messageList->GetCount() - 1, true);
		resultCode = 5;
	}

	ret = SyncDeletedImapMessages(db, m_accountId, folder, statusList.Get(), messageList.Get(),
				      m_listener, 1116);
	if (ret < 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 607);
		return ret;
	}

	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	int maxLimit = loadedCount + moreCount;
	for (int seq = endSeq; seq >= startSeq; --seq) {
		if (IsCanceled(false)) {
			if (m_listener != NULL)
				m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		IbisAutoPtr<ReceiveClientBase> client(
			g_env.m_receiveManager->CreateReceiveClient(m_accountId, 1, &ret));
		if (ret < 0) {
			if (m_listener != NULL)
				m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						    ret, 0, NULL, REQUEST_SOURCE, 630);
			return -1;
		}
		client->SetRequest(this);
		client->SetAccountId(m_accountId);
		client->SetFolderId(m_folderId);
		client->SetMessageId(seq);
		client->SetTargetType(sortType);
		IbisAutoPtr<StringBase> mailbox(new StringBase(folderPath, -1));
		client->SetMailbox(mailbox->GetString());
		client->SetCheckUidLimit(false);

		int stats[3] = { 0, 0, 0 };
		ret = client->ReceiveMessage(db, stats);
		AddConsoleMessageCounters(stats[0], stats[1], stats[2]);
		if (IsCanceled(false)) {
			if (m_listener != NULL)
				m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}
		if (ret == static_cast<int>(0x8001001Cu) || ret == static_cast<int>(0x80106A6Cu)) {
			ret = DeleteMessageRecord(db, m_accountId, m_folderId,
						  client->GetStatusCode(), m_listener, 1116, NULL);
			if (ret < 0) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(), ret, 0,
							    NULL, REQUEST_SOURCE, 659);
				return ret;
			}
			IbisAutoPtr<IbisInteger> res(new IbisInteger(3));
			if (m_listener != NULL)
				m_listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(),
						       res.Release());
			return 0;
		}
		if (ret < 0) {
			if (m_listener != NULL)
				m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						    ret, 0, NULL, REQUEST_SOURCE, 666);
			return ret;
		}

		const char *uidStr = "";
		if (client->GetMessageUid() != NULL)
			uidStr = client->GetMessageUid()->GetString();

		bool matchedLocal = false;
		if (ret == 2) {
			for (int i = 0; i < statusList->GetCount(); ++i) {
				StringBase *msgUid = messageList->GetAt(i)->uid;
				const char *localUid = msgUid ? msgUid->GetString() : NULL;
				if (uidStr != NULL && localUid != NULL &&
				    email_strcmp(uidStr, localUid) == 0) {
					EmailMessageStatus *st = statusList->GetAt(i);
					EmailMessage *msg = messageList->GetAt(i);
					statusList->RemoveAt(i, false);
					messageList->RemoveAt(i, false);
					IbisScopedLock lock(g_env.m_messageBufferMutex);
					ret = InsertMessageStatus(st, msg, m_listener, 1116, NULL, true);
					int trimCount = maxLimit < g_env.m_maxListMessageCount
								? maxLimit
								: g_env.m_maxListMessageCount;
					TrimMessageStatuses(m_accountId, folder->folderId,
							    m_listener, 1116, trimCount);
					matchedLocal = true;
					break;
				}
			}
			if (matchedLocal)
				continue;
		}

		if (ret == 2 || ret == 1) {
			int recvState = ret;
			IbisAutoPtr<EmailMessageStatus> st(new EmailMessageStatus());
			IbisAutoPtr<EmailMessage> msg(new EmailMessage());
			ret = GetMessageByUid(db, sortType, uidStr, st.Get(), msg.Get());
			if (ret < 0) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(), ret, 0,
							    NULL, REQUEST_SOURCE, 722);
				return -1;
			}
			if (ret == 0) {
				IbisScopedLock lock(g_env.m_messageBufferMutex);
				if (recvState == 2)
					ret = InsertMessageStatus(st.Release(), msg.Release(),
								  m_listener, 1116, NULL, true);
				else
					ret = UpdateMessageStatus(st.Release(), msg.Release(),
								  m_listener, 1116, true, true);
				if (ret == 3 && startSeq > 1 &&
				    g_env.m_worker->m_messages->GetCount() <
					    g_env.m_maxListMessageCount - moreCount) {
					--startSeq;
				}
			} else if (ret == 1) {
				if (startSeq > 1 &&
				    g_env.m_worker->m_messages->GetCount() <
					    g_env.m_maxListMessageCount - moreCount) {
					--startSeq;
				}
			}
			int trimCount = maxLimit < g_env.m_maxListMessageCount
						? maxLimit
						: g_env.m_maxListMessageCount;
			TrimMessageStatuses(m_accountId, folder->folderId, m_listener, 1116, trimCount);
		} else {
			EmailMessageStatus *st = client->CreateMessageStatus(NULL);
			EmailMessage *msg = client->LoadMessage(db, &ret);
			if (st == NULL) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(),
							    static_cast<int>(0x80106A04u), 0, NULL,
							    REQUEST_SOURCE, 767);
				if (msg != NULL)
					delete msg;
				return static_cast<int>(0x80106A04u);
			}
			IbisScopedLock lock(g_env.m_messageBufferMutex);
			ret = InsertMessageStatus(st, msg, m_listener, 1116, NULL, false);
			if (ret == 1)
				break;
			int trimCount = maxLimit < g_env.m_maxListMessageCount
						? maxLimit
						: g_env.m_maxListMessageCount;
			TrimMessageStatuses(m_accountId, folder->folderId, m_listener, 1116, trimCount);
		}
	}

	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 0;
	}

	while (statusList->GetCount() > 0) {
		EmailMessageStatus *st = statusList->GetAt(0);
		EmailMessage *msg = messageList->GetAt(0);
		statusList->RemoveAt(0, false);
		messageList->RemoveAt(0, false);
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		ret = InsertMessageStatus(st, msg, m_listener, 1116, NULL, true);
		int trimCount = maxLimit < g_env.m_maxListMessageCount
					? maxLimit
					: g_env.m_maxListMessageCount;
		TrimMessageStatuses(m_accountId, folder->folderId, m_listener, 1116, trimCount);
	}

	ret = DeleteMessagesBeyondOffset(db, m_accountId, folder->folderId,
					 g_env.m_maxListMessageCount);
	if (ret < 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 816);
		return 0;
	}

	if (startSeq > 1) {
		int count = 0;
		if (g_env.m_worker->m_messages != NULL)
			count = g_env.m_worker->m_messages->GetCount();
		resultCode = (count == g_env.m_maxListMessageCount) ? 2 : 1;
	}
	IbisInteger *res = new IbisInteger(resultCode);
	if (m_listener != NULL)
		m_listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), res);
	else
		delete res;
	return 0;
}

int RequestMoreMessageList::LoadLocalMore(SqliteDatabase *db, bool connectFailed)
{
	int sortType = 0;
	int loadedCount = 0;
	int limit = static_cast<int>(g_env.m_moreMessageCount) + 1;
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		sortType = m_worker->m_listSortType;
		loadedCount = m_worker->GetMessageCount();
	}

	IbisAutoPtr<IbisPointerVector<EmailMessageStatus> > statusList(
		new IbisPointerVector<EmailMessageStatus>(false, true));
	IbisAutoPtr<IbisPointerVector<EmailMessage> > messageList(
		new IbisPointerVector<EmailMessage>(false, true));
	int ret = GetMessageList(db, m_accountId, m_folderId, sortType, loadedCount, limit,
				 statusList.Get(), messageList.Get(), false);
	if (ret != 0)
		return ret;

	int resultCode = 0;
	if (statusList->GetCount() >= limit) {
		statusList->DeleteRange(statusList->GetCount() - 1, statusList->GetCount());
		messageList->DeleteRange(messageList->GetCount() - 1, messageList->GetCount());
		resultCode = 5;
	} else if (connectFailed) {
		resultCode = 4;
	}

	while (statusList->GetCount() > 0) {
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		EmailMessageStatus *st = statusList->GetAt(0);
		EmailMessage *msg = messageList->GetAt(0);
		if (InsertMessageStatus(st, msg, m_listener, 1116, NULL, false) == 1) {
			IbisInteger *res = new IbisInteger(2);
			if (m_listener != NULL)
				m_listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), res);
			else
				delete res;
			return 0;
		}
		statusList->RemoveRange(0, 1);
		messageList->RemoveRange(0, 1);
	}

	IbisInteger *res = new IbisInteger(resultCode);
	if (m_listener != NULL)
		m_listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), res);
	else
		delete res;
	return 0;
}

int RequestMoreMessageList::NotifyUnreadCount(SqliteDatabase *db)
{
	IbisAutoPtr<IbisInteger> unreadCount;
	int ret = GetFolderUnreadCount(db, m_accountId, m_folderId, unreadCount.GetAddress());
	if (ret < 0)
		return ret;
	if (m_listener != NULL)
		m_listener->OnSuccess(m_eventRequest, 1118, unreadCount.Release());
	return 0;
}

__attribute__((noinline)) int RequestMoreMessageList::GetPop3CountAndCleanup(SqliteDatabase *db, int *outCount)
{
	int ret = g_env.m_receiveManager->GetPop3MessageCount(m_accountId, 0, outCount);
	if (ret != 0)
		return ret;
	if (*outCount != 0)
		return 0;
	if (!db->BeginTransaction())
		return db->GetLastError();
	ret = DeleteReceivedUids(db, m_accountId);
	if (ret != 0) {
		db->RollbackTransaction();
		return ret;
	}
	if (!db->CommitTransaction()) {
		int err = db->GetLastError();
		db->RollbackTransaction();
		return err;
	}
	return 0;
}

int RequestMoreMessageList::ReceivePop3More(SqliteDatabase *db)
{
	int ret = 0;
	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	int totalServer = 0;
	ret = GetPop3CountAndCleanup(db, &totalServer);
	if (ret < 0) {
		if (m_listener != NULL) {
			StringBase *srvMsg = g_env.m_receiveManager
						     ? g_env.m_receiveManager->GetServerMessage()
						     : NULL;
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    srvMsg, REQUEST_SOURCE, 184);
		}
		return ret;
	}
	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	int limit = static_cast<int>(g_env.m_moreMessageCount) + 1;
	int sortType = 0;
	int loadedCount = 0;
	int endSeq = 0;
	int startSeq = 0;
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		sortType = m_worker->m_listSortType;
		loadedCount = m_worker->GetMessageCount();
		endSeq = totalServer - loadedCount;
		if (endSeq <= 0)
			endSeq = totalServer;
		startSeq = endSeq - static_cast<int>(g_env.m_moreMessageCount) + 1;
		if (startSeq <= 0)
			startSeq = 1;
	}

	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	IbisAutoPtr<IbisPointerVector<EmailMessageStatus> > statusList(
		new IbisPointerVector<EmailMessageStatus>(false, true));
	IbisAutoPtr<IbisPointerVector<EmailMessage> > messageList(
		new IbisPointerVector<EmailMessage>(false, true));
	ret = GetMessageList(db, m_accountId, m_folderId, sortType, loadedCount, limit,
			     statusList.Get(), messageList.Get(), false);
	if (ret != 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 227);
		return ret;
	}

	bool hasMoreLocal = statusList->GetCount() >= limit;
	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	int maxLimit = loadedCount + limit - 1;
	for (int seq = endSeq; seq >= startSeq; --seq) {
		if (IsCanceled(false)) {
			ret = NotifyUnreadCount(db);
			if (ret != 0) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(), ret, 0,
							    NULL, REQUEST_SOURCE, 247);
				return ret;
			}
			if (m_listener != NULL)
				m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		if (m_accountId != g_env.m_receiveManager->GetAccountId()) {
			ret = NotifyUnreadCount(db);
			if (ret != 0) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(), ret, 0,
							    NULL, REQUEST_SOURCE, 259);
				return ret;
			}
			if (m_listener != NULL)
				m_listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(),
						       new IbisInteger(1));
			return 0;
		}

		IbisAutoPtr<ReceiveClientBase> client(
			g_env.m_receiveManager->CreateReceiveClient(m_accountId, 1, &ret));
		if (ret < 0) {
			if (m_listener != NULL)
				m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						    ret, 0, NULL, REQUEST_SOURCE, 269);
			return -1;
		}
		client->SetRequest(this);
		client->SetAccountId(m_accountId);
		client->SetFolderId(m_folderId);
		client->SetMessageId(seq);
		client->SetTargetType(sortType);
		client->SetCheckUidLimit(false);

		int stats[3] = { 0, 0, 0 };
		ret = client->ReceiveMessage(db, stats);
		AddConsoleMessageCounters(stats[0], stats[1], stats[2]);
		if (IsCanceled(false)) {
			ret = NotifyUnreadCount(db);
			if (ret != 0) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(), ret, 0,
							    NULL, REQUEST_SOURCE, 286);
				return ret;
			}
			if (m_listener != NULL)
				m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		if (ret == static_cast<int>(0x8001001Cu) ||
		    ret == static_cast<int>(0x80106A6Cu) || client->IsDiskFull()) {
			int delRet = DeleteMessageRecord(db, m_accountId, m_folderId,
							 client->GetStatusCode(), m_listener, 1116,
							 NULL);
			if (delRet < 0) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(), delRet, 0,
							    NULL, REQUEST_SOURCE, 298);
				return ret;
			}
			int unreadRet = NotifyUnreadCount(db);
			if (unreadRet != 0) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(), unreadRet,
							    0, NULL, REQUEST_SOURCE, 304);
				return ret;
			}
			int code = (ret == static_cast<int>(0x8001001Cu) ||
				    ret == static_cast<int>(0x80106A6Cu))
					   ? 3
					   : 2;
			IbisInteger *res = new IbisInteger(code);
			if (m_listener != NULL)
				m_listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(),
						       res);
			else
				delete res;
			return 0;
		}
		if (ret < 0) {
			if (m_listener != NULL)
				m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						    ret, 0, NULL, REQUEST_SOURCE, 318);
			return ret;
		}

		const char *uidStr = "";
		if (client->GetMessageUid() != NULL)
			uidStr = client->GetMessageUid()->GetString();

		if (ret == 1) {
			bool matched = false;
			for (int i = 0; i < statusList->GetCount() - (hasMoreLocal ? 1 : 0); ++i) {
				StringBase *msgUid = messageList->GetAt(i)->uid;
				const char *localUid = msgUid ? msgUid->GetString() : NULL;
				if (uidStr != NULL && localUid != NULL &&
				    email_strcmp(uidStr, localUid) == 0) {
					EmailMessageStatus *st = statusList->GetAt(i);
					EmailMessage *msg = messageList->GetAt(i);
					statusList->RemoveAt(i, false);
					messageList->RemoveAt(i, false);
					IbisScopedLock lock(g_env.m_messageBufferMutex);
					ret = InsertMessageStatus(st, msg, m_listener, 1116, NULL,
								  true);
					int trimCount = maxLimit < g_env.m_maxListMessageCount
								? maxLimit
								: g_env.m_maxListMessageCount;
					TrimMessageStatuses(m_accountId, m_folderId, m_listener,
							    1116, trimCount);
					matched = true;
					break;
				}
			}
			if (matched)
				continue;

			IbisAutoPtr<EmailMessageStatus> st(new EmailMessageStatus());
			IbisAutoPtr<EmailMessage> msg(new EmailMessage());
			ret = GetMessageByUid(db, sortType, uidStr, st.Get(), msg.Get());
			if (ret < 0) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(), ret, 0,
							    NULL, REQUEST_SOURCE, 368);
				return -1;
			}
			if (ret == 0) {
				IbisScopedLock lock(g_env.m_messageBufferMutex);
				ret = InsertMessageStatus(st.Release(), msg.Release(), m_listener,
							  1116, NULL, true);
				if (ret == 3 && startSeq > 1 &&
				    g_env.m_worker->m_messages->GetCount() <
					    g_env.m_maxListMessageCount -
						    static_cast<int>(g_env.m_moreMessageCount)) {
					--startSeq;
				}
				int trimCount = maxLimit < g_env.m_maxListMessageCount
							? maxLimit
							: g_env.m_maxListMessageCount;
				TrimMessageStatuses(m_accountId, m_folderId, m_listener, 1116,
						    trimCount);
			} else if (ret == 1) {
				if (startSeq > 1 &&
				    g_env.m_worker->m_messages->GetCount() <
					    g_env.m_maxListMessageCount -
						    static_cast<int>(g_env.m_moreMessageCount)) {
					--startSeq;
				}
			}
		} else {
			EmailMessageStatus *st = client->CreateMessageStatus(NULL);
			EmailMessage *msg = client->LoadMessage(db, &ret);
			if (st == NULL) {
				if (m_listener != NULL)
					m_listener->OnError(m_eventRequest,
							    m_eventRequest->GetEventId(),
							    static_cast<int>(0x80106A04u), 0, NULL,
							    REQUEST_SOURCE, 409);
				if (msg != NULL)
					delete msg;
				return static_cast<int>(0x80106A04u);
			}
			IbisScopedLock lock(g_env.m_messageBufferMutex);
			ret = InsertMessageStatus(st, msg, m_listener, 1116, NULL, false);
			if (ret == 1)
				break;
			int trimCount = maxLimit < g_env.m_maxListMessageCount
						? maxLimit
						: g_env.m_maxListMessageCount;
			TrimMessageStatuses(m_accountId, m_folderId, m_listener, 1116, trimCount);
		}
	}

	if (IsCanceled(false)) {
		ret = NotifyUnreadCount(db);
		if (ret != 0) {
			if (m_listener != NULL)
				m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						    ret, 0, NULL, REQUEST_SOURCE, 431);
			return ret;
		}
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return 0;
	}

	while (statusList->GetCount() - (hasMoreLocal ? 1 : 0) > 0) {
		EmailMessageStatus *st = statusList->GetAt(0);
		EmailMessage *msg = messageList->GetAt(0);
		statusList->RemoveAt(0, false);
		messageList->RemoveAt(0, false);
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		ret = InsertMessageStatus(st, msg, m_listener, 1116, NULL, true);
		int trimCount = maxLimit < g_env.m_maxListMessageCount
					? maxLimit
					: g_env.m_maxListMessageCount;
		TrimMessageStatuses(m_accountId, m_folderId, m_listener, 1116, trimCount);
	}

	ret = DeleteMessagesBeyondOffset(db, m_accountId, m_folderId, g_env.m_maxListMessageCount);
	if (ret < 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 464);
		return ret;
	}
	ret = NotifyUnreadCount(db);
	if (ret != 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 471);
		return ret;
	}
	ret = DeletePopOverflowMessages(1, m_accountId, m_listener, 1116, NULL, db);
	if (ret < 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 478);
		return ret;
	}

	int code = 2;
	if (g_env.m_worker->m_messages->GetCount() < g_env.m_maxListMessageCount)
		code = (hasMoreLocal || startSeq > 1) ? 1 : 0;
	IbisInteger *res = new IbisInteger(code);
	if (m_listener != NULL)
		m_listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), res);
	else
		delete res;
	return 0;
}

bool RequestMoreMessageList::Execute(EventListener *listener)
{
	if (listener != NULL)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	m_listener = listener;
	int ret = 0;
	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(m_listener)) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					    static_cast<int>(0x80106A03u), 0, NULL,
					    REQUEST_SOURCE, 75);
		return false;
	}
	if (!m_worker->m_listLoaded) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					    static_cast<int>(0x80106AB0u), 0, NULL,
					    REQUEST_SOURCE, 81);
		return false;
	}
	if (IsCanceled(false)) {
		if (m_listener != NULL)
			m_listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					    SqliteDatabase::GetInitializeError(), 0, NULL,
					    REQUEST_SOURCE, 94);
		return false;
	}

	IbisAutoPtr<EmailAccount> account(GetAccountDetail(db.operator->(), m_accountId, &ret));
	if (ret != 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 101);
		return false;
	}
	if (account->enable != 1 || (account->type != 0 && account->type != 1)) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					    static_cast<int>(0x80106A91u), 0, NULL,
					    REQUEST_SOURCE, 107);
		return false;
	}

	if (account->type == 1) {
		if (m_folderId != -1) {
			ret = LoadLocalMore(db.operator->(), false);
			return ret == 0;
		}
		ret = AcquireReceiveConnection(db.operator->(), m_accountId, NULL, this);
		if (ret != 0) {
			ret = LoadLocalMore(db.operator->(), true);
			return ret == 0;
		}
		ret = ReceivePop3More(db.operator->());
		return ret == 0;
	}

	IbisAutoPtr<EmailFolder> folder(GetFolder(db.operator->(), m_accountId, m_folderId, &ret));
	if (ret != 0) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					    NULL, REQUEST_SOURCE, 133);
		return false;
	}
	if (folder.Get() == NULL) {
		if (m_listener != NULL)
			m_listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					    static_cast<int>(0x80106A92u), 0, NULL,
					    REQUEST_SOURCE, 137);
		return false;
	}
	if ((folder->flags & 1) != 0) {
		IbisInteger *res = new IbisInteger(0);
		if (m_listener != NULL)
			m_listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), res);
		else
			delete res;
		return true;
	}
	if (folder->folderPath == NULL || folder->folderPath->IsEmpty()) {
		ret = LoadLocalMore(db.operator->(), false);
		return ret == 0;
	}
	ret = AcquireReceiveConnection(db.operator->(), m_accountId, NULL, this);
	if (ret != 0) {
		ret = LoadLocalMore(db.operator->(), true);
		return ret == 0;
	}
	ret = ReceiveImapMore(db.operator->(), folder.Get());
	return ret == 0;
}

void RequestMoreMessageList::OnSocketEvent(int event)
{
	switch (event) {
	case 0:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1112, NULL);
		break;
	case 1:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1113, NULL);
		break;
	case 2:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1114, NULL);
		break;
	case 3:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1115, NULL);
		break;
	default:
		break;
	}
}

bool RequestMoreMessageList::CheckParameter(EventListener *listener)
{
	(void)listener;
	return false;
}
