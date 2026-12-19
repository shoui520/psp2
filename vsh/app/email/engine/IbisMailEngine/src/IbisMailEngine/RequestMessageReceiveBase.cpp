#include "RequestMessageReceiveBase.h"
#include "RequestMessageList.h"
#include "WorkerThread.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessagePartInfo.h"
#include "../Data/MessageStatus.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/MailReceiveManager.h"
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

RequestMessageReceiveBase::RequestMessageReceiveBase(int sequenceId, int startEventId, int eventId)
	: EventRequest(sequenceId, startEventId, eventId)
{
}

void RequestMessageReceiveBase::ClearParameter()
{
}

RequestMessageReceiveBase::~RequestMessageReceiveBase()
{
}

EmailFolder *RequestMessageReceiveBase::GetFolder(SqliteDatabase *db, int accountId, int folderId,
						  int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolders(3));
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return NULL;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		*outError = ret;
		return NULL;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		*outError = static_cast<int>(0x80106A04u);
		return NULL;
	}
	if (!rs->Next(&ret)) {
		stmt->Close();
		db->Unlock();
		*outError = static_cast<int>(0x80106A92u);
		return NULL;
	}

	IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
	IbisAutoPtr<StringBase> uid(rs->GetString(1, &ret));
	IbisAutoPtr<StringBase> name(rs->GetString(2, &ret));
	IbisAutoPtr<IbisInteger> parentId(rs->GetInt(3, &ret));
	IbisAutoPtr<StringBase> path(rs->GetString(4, &ret));
	IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
	IbisAutoPtr<IbisInteger> flags(rs->GetInt(7, &ret));

	stmt->Close();
	db->Unlock();
	if (ret != 0) {
		*outError = ret;
		return NULL;
	}

	EmailFolder *folder = new EmailFolder();
	folder->accountId = accountId;
	folder->folderId = id->value;
	folder->SetFolderUid(uid->GetString(), uid->GetLength());
	folder->SetFolderName(name->GetString(), name->GetLength());
	folder->parentId = parentId->value;
	folder->SetFolderPath(path->GetString(), path->GetLength());
	folder->unreadCount = unreadCount->value;
	folder->flags = flags->value;
	*outError = 0;
	return folder;
}

int RequestMessageReceiveBase::DeleteUnloadedMessages(SqliteDatabase *db, int accountId,
						      int folderId,
						      IbisPointerVector<IbisInteger> *messageIds)
{
	IbisScopedLock lock(g_env.m_messageIdMutex);
	IbisAutoPtr<StringBase> idList(new StringBase());
	for (int i = 0; i < messageIds->GetCount(); ++i) {
		if (!g_env.m_worker->IsLoadingMessageId(messageIds->GetAt(i)->value)) {
			IbisAutoPtr<StringBase> val(StringBase::ValueOf(messageIds->GetAt(i)->value));
			idList->Append(val.Get());
			idList->Append(",", -1);
		}
	}
	if (idList->GetLength() > 0)
		idList.Reset(idList->Substring(0, idList->GetLength() - 1));

	if (idList->GetLength() > 0) {
		if (!db->BeginTransaction())
			return db->GetLastError();
		DeleteMessageRecords(db, accountId, folderId, idList.Get(), NULL, 0, NULL);
		if (!db->CommitTransaction()) {
			int err = db->GetLastError();
			db->RollbackTransaction();
			return err;
		}
	}
	return 0;
}

int RequestMessageReceiveBase::SyncDeletedImapMessages(
	SqliteDatabase *db, int accountId, EmailFolder *folder,
	IbisPointerVector<EmailMessageStatus> *statusList,
	IbisPointerVector<EmailMessage> *messageList,
	EventListener *listener, int eventId)
{
	int ret = 0;
	IbisAutoPtr<IbisPointerVector<IbisInteger> > deletedIds(new IbisPointerVector<IbisInteger>());
	IbisAutoPtr<StringBase> uidSet(new StringBase());

	for (int i = 0; i < messageList->GetCount(); ++i) {
		StringBase *uidObj = messageList->GetAt(i)->uid;
		const char *uidStr = NULL;
		if (uidObj == NULL || (uidStr = uidObj->GetString()) == NULL ||
		    email_strlen(uidStr) == 0) {
			if (messageList->GetAt(i)->sortOrder != 3) {
				deletedIds->Add(new IbisInteger(messageList->GetAt(i)->messageId));
				statusList->DeleteRange(i, i + 1);
				messageList->DeleteRange(i, i + 1);
				--i;
				continue;
			}
		}
		if (uidStr != NULL && email_strlen(uidStr) != 0) {
			uidSet->Append(uidStr, -1);
			uidSet->Append(",", -1);
		}
	}

	if (uidSet->GetLength() > 0) {
		uidSet.Reset(uidSet->Substring(0, uidSet->GetLength() - 1));
		IbisScopedLock recvLock(g_env.m_receiveProtocolMutex);
		const char *folderPath = NULL;
		if (folder->folderPath != NULL)
			folderPath = folder->folderPath->GetString();
		IbisAutoPtr<ImapFetchInputStream> stream(
			g_env.m_receiveManager->UidFetch(accountId, folderPath,
							 uidSet->GetString(), "UID", &ret));
		if (ret != 0)
			return ret;
		if (stream.Get() == NULL)
			return static_cast<int>(0x80106A04u);

		IbisAutoPtr<IbisPointerVector<StringBase> > serverUids(new IbisPointerVector<StringBase>());
		for (;;) {
			IbisAutoPtr<ImapFetchResponse> resp(stream->ReadFetchResponse(&ret));
			if (ret != 0)
				return ret;
			if (resp.Get() == NULL)
				break;
			if (resp->uid != NULL && email_strlen(resp->uid->GetString()) != 0)
				serverUids->Add(new StringBase(resp->uid->GetString(), -1));
		}

		for (int i = 0; i < messageList->GetCount(); ++i) {
			StringBase *uidObj = messageList->GetAt(i)->uid;
			const char *uidStr = NULL;
			if (uidObj != NULL)
				uidStr = uidObj->GetString();
			if ((uidStr != NULL && email_strlen(uidStr) != 0) ||
			    messageList->GetAt(i)->sortOrder != 3) {
				bool found = false;
				for (int k = 0; k < serverUids->GetCount(); ++k) {
					if (email_strcmp(serverUids->GetAt(k)->GetString(), uidStr) == 0) {
						found = true;
						break;
					}
				}
				if (!found) {
					deletedIds->Add(new IbisInteger(messageList->GetAt(i)->messageId));
					statusList->DeleteRange(i, i + 1);
					messageList->DeleteRange(i, i + 1);
					--i;
				}
			}
		}
	}

	if (deletedIds->GetCount() > 0) {
		int removedIndex = -1;
		for (int i = 0; i < deletedIds->GetCount(); ++i) {
			IbisScopedLock bufLock(g_env.m_messageBufferMutex);
			g_env.m_worker->RemoveMessageStatus(accountId, folder->folderId,
							    deletedIds->GetAt(i)->value,
							    &removedIndex);
			if (removedIndex >= 0) {
				int version = ++g_env.m_worker->m_listVersion;
				EmailMessagePartInfo *info = new EmailMessagePartInfo();
				info->updateType = 3;
				info->index = removedIndex;
				int count = 0;
				if (g_env.m_worker->m_messages != NULL)
					count = g_env.m_worker->m_messages->GetCount();
				info->count = count;
				info->version = version;
				info->SetData(NULL);
				if (listener != NULL)
					listener->OnSuccess(m_eventRequest, eventId, info);
			}
		}

		IbisScopedLock loadLock(g_env.m_messageIdMutex);
		IbisAutoPtr<StringBase> idList(new StringBase());
		for (int i = 0; i < deletedIds->GetCount(); ++i) {
			if (!g_env.m_worker->IsLoadingMessageId(deletedIds->GetAt(i)->value)) {
				IbisAutoPtr<StringBase> val(
					StringBase::ValueOf(deletedIds->GetAt(i)->value));
				idList->Append(val.Get());
				idList->Append(",", -1);
			}
		}
		if (idList->GetLength() > 0) {
			idList.Reset(idList->Substring(0, idList->GetLength() - 1));
			if (!db->BeginTransaction())
				return db->GetLastError();
			ResetMessageListDownloadedFlag(db, accountId, folder->folderId, idList.Get());
			ResetMessagePartDownloadedFlag(db, accountId, folder->folderId, idList.Get());
			if (!db->CommitTransaction()) {
				ret = db->GetLastError();
				db->RollbackTransaction();
				return ret;
			}
		}
		ret = DeleteUnloadedMessages(db, accountId, folder->folderId, deletedIds.Get());
	}
	return ret;
}

int RequestMessageReceiveBase::GetFolderUnreadCount(SqliteDatabase *db, int accountId, int folderId,
						    IbisInteger **outUnreadCount)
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
		return static_cast<int>(0x80106A04u);
	}
	if (rs->Next(&ret)) {
		*outUnreadCount = rs->GetInt(5, &ret);
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

int RequestMessageReceiveBase::GetMessageList(SqliteDatabase *db, int accountId, int folderId,
					      int sortType, int offset, int limit,
					      IbisPointerVector<EmailMessageStatus> *statusList,
					      IbisPointerVector<EmailMessage> *messageList,
					      bool uidOnly)
{
	IbisAutoPtr<StringBase> sql(new StringBase(g_sqlSelectMessageListPaged, -1));
	switch (sortType) {
	case 0:
		sql.Reset(sql->Replace(":SortKey", "`SentDate` ASC"));
		break;
	case 2:
		sql.Reset(sql->Replace(":SortKey", "`From` ASC"));
		break;
	case 3:
		sql.Reset(sql->Replace(":SortKey", "`From` DESC"));
		break;
	case 4:
		sql.Reset(sql->Replace(":SortKey", "`Subject` ASC"));
		break;
	case 5:
		sql.Reset(sql->Replace(":SortKey", "`Subject` DESC"));
		break;
	default:
		sql.Reset(sql->Replace(":SortKey", "`SentDate` DESC"));
		break;
	}

	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":Limit", limit);
	stmt->BindInt(":Offset", offset);
	stmt->BindInt(":DownloadedFlag", -3);

	IbisAutoPtr<SqliteResultSet> rs;
	if (stmt->ExecuteQuery(rs.GetAddress()) != 0 || rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return static_cast<int>(0x80106A04u);
	}

	ret = 0;
	while (rs->Next(&ret) && ret >= 0) {
		IbisAutoPtr<IbisInteger> colAccountId(rs->GetInt(0, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<IbisInteger> colFolderId(rs->GetInt(1, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<IbisInteger> colMessageId(rs->GetInt(2, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<StringBase> colUid(rs->GetString(3, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<StringBase> colFrom(rs->GetString(4, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<StringBase> colTo(rs->GetString(5, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<StringBase> colCc(rs->GetString(6, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<StringBase> colBcc(rs->GetString(7, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<StringBase> colSubject(rs->GetString(8, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<StringBase> colSentDate(rs->GetString(9, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<IbisInteger> colAttachCount(rs->GetInt(10, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<StringBase> colPreviewBody(rs->GetString(11, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<IbisInteger> colFlag(rs->GetInt(12, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<IbisInteger> colDownloadedFlag(rs->GetInt(13, &ret));
		if (ret < 0)
			break;
		IbisAutoPtr<IbisInteger> colStatusFlag(rs->GetInt(14, &ret));
		if (ret < 0)
			break;

		EmailMessageStatus *status = new EmailMessageStatus();
		if (status == NULL) {
			ret = static_cast<int>(0x80106A04u);
			break;
		}
		EmailMessage *msg = new EmailMessage();
		if (msg == NULL) {
			ret = static_cast<int>(0x80106A04u);
			break;
		}

		status->accountId = colAccountId->value;
		status->folderId = colFolderId->value;
		status->messageId = colMessageId->value;
		int workerSort = g_env.m_worker->m_listSortType;
		if (workerSort == 2 || workerSort == 3) {
			StringBase *key = new StringBase(colFrom.Get());
			if (status->sortKey != NULL)
				delete status->sortKey;
			status->sortKey = key;
		} else if (workerSort == 4 || workerSort == 5) {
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
		statusList->Add(status);

		if (uidOnly) {
			msg->SetMessageId(colMessageId->value);
			msg->SetUid(colUid->GetString());
			msg->sortOrder = colStatusFlag->value;
		} else {
			msg->SetMessageId(colMessageId->value);
			msg->SetUid(colUid->GetString());
			msg->accountId = colAccountId->value;
			msg->folderId = colFolderId->value;
			msg->SetFromAddress(colFrom->GetString());
			msg->SetToAddress(colTo->GetString());
			msg->SetCcAddress(colCc->GetString());
			msg->SetBccAddress(colBcc->GetString());
			if (msg->subject != NULL) {
				delete msg->subject;
				msg->subject = NULL;
			}
			msg->subject = new StringBase(colSubject->GetString(), -1);
			msg->SetReceivedDate(colSentDate->GetString());
			msg->attachCount = colAttachCount->value;
			msg->SetCharset(colPreviewBody->GetString());
			msg->flags = colFlag->value;
			msg->sortOrder = colStatusFlag->value;
			switch (colDownloadedFlag->value) {
			case 1:
				msg->receiveStatus = 1;
				break;
			case -1:
				msg->receiveStatus = -1;
				break;
			case -3:
				msg->receiveStatus = -3;
				break;
			default:
				break;
			}
			ret = RequestMessageList::LoadMessageExtra(db, colMessageId->value, msg);
			if (ret < 0)
				break;
		}
		messageList->Add(msg);
	}

	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestMessageReceiveBase::GetMessageStatusAndMessage(SqliteDatabase *db, int messageId,
							  EmailMessageStatus *status,
							  EmailMessage *message)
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
		return static_cast<int>(0x80106A04u);
	}

	ret = 0;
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

		status->accountId = colAccountId->value;
		status->folderId = colFolderId->value;
		status->messageId = colMessageId->value;
		int workerSort = g_env.m_worker->m_listSortType;
		if (workerSort == 2 || workerSort == 3) {
			StringBase *key = new StringBase(colFrom.Get());
			if (status->sortKey != NULL)
				delete status->sortKey;
			status->sortKey = key;
		} else if (workerSort == 4 || workerSort == 5) {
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
