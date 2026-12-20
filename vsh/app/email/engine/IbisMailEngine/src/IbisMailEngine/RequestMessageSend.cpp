#include "RequestMessageSend.h"
#include "../Data/Account.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessagePart.h"
#include "../Data/MessagePartInfo.h"
#include "../Data/MessageStatus.h"
#include "../Data/ServerCheckResult.h"
#include "../Data/SmtpInfo.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/Pop3Protocol.h"
#include "../Protocol/SmtpPart.h"
#include "../Protocol/SmtpProtocol.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Integer.h"
#include "../Utility/Hashtable.h"
#include "../Utility/List.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include "PRXMain.h"
#include "TaskThread.h"
#include "WorkerThread.h"

#define SEND_FILE EMAIL_ENGINE_SOURCE("RequestMessageSend.cpp")

template <>
__attribute__((noinline)) int IbisPointerVector<ParsedAddress>::GetCount() const
{
	IbisScopedLock lock(m_mutex);
	return m_count;
}

template <>
__attribute__((noinline)) int IbisPointerVector<EmailMessagePart>::GetCount() const
{
	IbisScopedLock lock(m_mutex);
	return m_count;
}

RequestMessageSend::RequestMessageSend(int sequenceId)
	: RequestMessageReceiveBase(sequenceId, 1630, 1639)
	, m_sequenceId(sequenceId)
	, m_accountId(0)
	, m_receiveProtocol(NULL)
	, m_smtpProtocol(NULL)
	, m_listener(NULL)
{
}

void RequestMessageSend::ClearParameter()
{
	if (m_receiveProtocol != NULL) {
		delete m_receiveProtocol;
		m_receiveProtocol = NULL;
	}
	if (m_smtpProtocol != NULL) {
		delete m_smtpProtocol;
		m_smtpProtocol = NULL;
	}
}

RequestMessageSend::~RequestMessageSend()
{
	if (m_receiveProtocol != NULL) {
		delete m_receiveProtocol;
		m_receiveProtocol = NULL;
	}
	if (m_smtpProtocol != NULL) {
		delete m_smtpProtocol;
		m_smtpProtocol = NULL;
	}
}

bool RequestMessageSend::CheckParameter(EventListener *listener)
{
	(void)listener;
	return false;
}

void RequestMessageSend::OnCancel()
{
	if (m_smtpProtocol != NULL)
		m_smtpProtocol->Cancel();
	if (m_receiveProtocol != NULL)
		m_receiveProtocol->Cancel();
}

void RequestMessageSend::OnSocketEvent(int state)
{
	switch (state) {
	case 0:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1631, NULL);
		break;
	case 1:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1632, NULL);
		break;
	case 2:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1633, NULL);
		break;
	case 3:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1634, NULL);
		break;
	default:
		break;
	}
}

int RequestMessageSend::QueueSentFolderMoveTask(SqliteDatabase *db, int accountId,
						EmailFolder *outboxFolder,
						EmailFolder *sentFolder, EmailMessage *message)
{
	IbisAutoPtr<StringBase> outboxFolderId(StringBase::ValueOf(outboxFolder->folderId));
	IbisAutoPtr<StringBase> outboxUid(
		new StringBase(outboxFolder->folderUid ? outboxFolder->folderUid->GetString() : NULL, -1));
	IbisAutoPtr<StringBase> outboxPath(
		new StringBase(outboxFolder->folderPath ? outboxFolder->folderPath->GetString() : NULL, -1));
	IbisAutoPtr<StringBase> sentFolderId(StringBase::ValueOf(sentFolder->folderId));
	IbisAutoPtr<StringBase> sentUid(
		new StringBase(sentFolder->folderUid ? sentFolder->folderUid->GetString() : NULL, -1));
	IbisAutoPtr<StringBase> sentPath(
		new StringBase(sentFolder->folderPath ? sentFolder->folderPath->GetString() : NULL, -1));
	IbisAutoPtr<TaskRecord> task(new TaskRecord());

	int err = GetTask(db, message->messageId, task.Get(), true);
	if (err != 0)
		return err;

	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertTask(1));
	if (err < 0) {
		db->Unlock();
		return err;
	}

	if (task->taskId > 0) {
		stmt->BindInt(":AccountID", task->accountId);
		stmt->BindInt(":SequenceID", m_sequenceId);
		stmt->BindInt(":Type", task->type != 0 ? task->type : 5);
		stmt->BindInt(":Process", 0);
		stmt->BindText(":Prameter1", task->params[0]->GetString());
		stmt->BindText(":Prameter2", task->params[1]->GetString());
		stmt->BindText(":Prameter3", task->params[2]->GetString());
		stmt->BindText(":Prameter4", sentFolderId->GetString());
		stmt->BindText(":Prameter5", sentPath->GetString());
		stmt->BindText(":Prameter6", sentUid->GetString());
		stmt->BindText(":Prameter7", task->params[6]->GetString());
		stmt->BindText(":Prameter8", task->params[7]->GetString());
		stmt->BindText(":Prameter9", task->params[8]->GetString());
		stmt->BindText(":Prameter10", task->params[9]->GetString());
	} else {
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":SequenceID", m_sequenceId);
		stmt->BindInt(":Type", 5);
		stmt->BindInt(":Process", 0);
		stmt->BindText(":Prameter1", outboxFolderId->GetString());
		stmt->BindText(":Prameter2", outboxPath->GetString());
		stmt->BindText(":Prameter3", outboxUid->GetString());
		stmt->BindText(":Prameter4", sentFolderId->GetString());
		stmt->BindText(":Prameter5", sentPath->GetString());
		stmt->BindText(":Prameter6", sentUid->GetString());
		IbisAutoPtr<StringBase> msgIdStr(StringBase::ValueOf(message->messageId));
		stmt->BindText(":Prameter7", msgIdStr->GetString());
		stmt->BindText(":Prameter8", message->uid ? message->uid->GetString() : NULL);
		IbisAutoPtr<StringBase> flagStr(StringBase::ValueOf(message->flags));
		stmt->BindText(":Prameter9", flagStr->GetString());
		stmt->BindText(":Prameter10", flagStr->GetString());
	}

	err = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return err >= 0 ? 0 : err;
}

int RequestMessageSend::InsertSentMessageStatus(EmailMessageStatus *status,
						EmailMessage *message)
{
	IbisScopedLock lock(g_env.m_messageBufferMutex);
	int accountId = status->accountId;
	int folderId = status->folderId;
	int insertPos = g_env.m_worker->FindInsertPosition(status);
	if (insertPos < 0) {
		delete status;
		delete message;
		return 0;
	}
	if (g_env.m_worker->InsertMessageStatus(status, insertPos) != 0)
		return -1;

	int updateSeq = ++g_env.m_worker->m_listVersion;
	EmailMessagePartInfo *info = new EmailMessagePartInfo();
	info->index = insertPos;
	info->updateType = 2;
	info->count = g_env.m_worker->GetMessageCount();
	info->version = updateSeq;
	info->SetData(message);
	if (m_listener != NULL)
		m_listener->OnSuccess(m_eventRequest, 1636, info);

	if (g_env.m_maxListMessageCount < g_env.m_worker->GetMessageCount()) {
		int removedPos = g_env.m_worker->RemoveLastMessageStatus(accountId, folderId);
		if (removedPos < 0)
			return 0;
		updateSeq = ++g_env.m_worker->m_listVersion;
		EmailMessagePartInfo *rmInfo = new EmailMessagePartInfo();
		rmInfo->index = removedPos;
		rmInfo->updateType = 3;
		rmInfo->count = g_env.m_worker->GetMessageCount();
		rmInfo->version = updateSeq;
		rmInfo->SetData(NULL);
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1636, rmInfo);
	}
	return 0;
}

int RequestMessageSend::RecalcFolderUnreadCounts(SqliteDatabase *db, int accountId,
						 int srcFolderId, int dstFolderId)
{
	IbisAutoPtr<IbisPointerVector<IbisInteger> > folders(
		new IbisPointerVector<IbisInteger>(false, true));
	folders->Add(new IbisInteger(srcFolderId));
	folders->Add(new IbisInteger(dstFolderId));

	db->Lock();
	for (int i = 0; i < folders->GetCount(); i++) {
		int folderId = folders->GetAt(i)->value;
		IbisAutoPtr<SqlitePreparedStatement> stmt;
		int err = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectUnreadMessageCount);
		if (err < 0) {
			db->Unlock();
			return err;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":FolderID", folderId);
		IbisAutoPtr<SqliteResultSet> rs;
		err = stmt->ExecuteQuery(rs.GetAddress());
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		if (rs.Get() == NULL) {
			stmt->Close();
			db->Unlock();
			return 0x80106A04;
		}
		int unreadCount = 0;
		if (rs->Next(&err)) {
			IbisAutoPtr<IbisInteger> countVal(rs->GetInt(0, &err));
			if (err < 0) {
				stmt->Close();
				db->Unlock();
				return err;
			}
			unreadCount = countVal->value;
		} else {
			err = 0x80106A92;
		}
		stmt->Close();
		err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateFolderUnreadCount(0));
		if (err < 0) {
			db->Unlock();
			return err;
		}
		stmt->BindInt(":UnreadCount", unreadCount);
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":FolderID", folderId);
		err = stmt->ExecuteUpdate();
		if (err < 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		stmt->Close();
	}
	db->Unlock();
	return 0;
}

int RequestMessageSend::UpdateFolderUnreadCounts(SqliteDatabase *db, int accountId,
						 int srcFolderId, int dstFolderId,
						 bool incrementDst)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderById());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", srcFolderId);
	IbisAutoPtr<SqliteResultSet> rs;
	err = 0;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	int srcUnread = -1;
	if (rs->Next(&err)) {
		IbisAutoPtr<IbisInteger> countVal(rs->GetInt(5, &err));
		if (err < 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		srcUnread = countVal->value - 1;
	} else {
		err = 0x80106A92;
	}
	stmt->Close();

	err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateFolderUnreadCount(0));
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":UnreadCount", srcUnread);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", srcFolderId);
	err = stmt->ExecuteUpdate();
	if (err < 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (!incrementDst) {
		stmt->Close();
		db->Unlock();
		return 0;
	}

	err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderById());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", dstFolderId);
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	int dstUnread = 1;
	if (rs->Next(&err)) {
		IbisAutoPtr<IbisInteger> countVal(rs->GetInt(5, &err));
		if (err < 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		dstUnread = countVal->value + 1;
	} else {
		err = 0x80106A92;
	}
	stmt->Close();

	err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateFolderUnreadCount(0));
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":UnreadCount", dstUnread);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", dstFolderId);
	err = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return err >= 0 ? 0 : err;
}

int RequestMessageSend::MoveMessageFolder(SqliteDatabase *db, int accountId, int messageId,
					  int srcFolderId, int dstFolderId, bool setStatusFlag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(),
				       SqlQuery::UpdateMessageFolder(setStatusFlag, true));
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":srcFolderID", srcFolderId);
	stmt->BindInt(":destFolderID", dstFolderId);
	if (setStatusFlag)
		stmt->BindInt(":StatusFlag", 3);
	err = stmt->ExecuteUpdate();
	if (err < 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	stmt->Close();

	err = db->PrepareStatement(stmt.GetAddress(),
				   SqlQuery::UpdateMessagePartFolder(setStatusFlag, true));
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":srcFolderID", srcFolderId);
	stmt->BindInt(":destFolderID", dstFolderId);
	if (setStatusFlag)
		stmt->BindInt(":StatusFlag", 3);
	err = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return err >= 0 ? 0 : err;
}

int RequestMessageSend::RemoveOutboxMessageStatus(int accountId, int folderId, int messageId)
{
	IbisScopedLock lock(g_env.m_messageBufferMutex);
	int removedPos = -1;
	g_env.m_worker->RemoveMessageStatus(accountId, folderId, messageId, &removedPos);
	if (removedPos >= 0) {
		int updateSeq = ++g_env.m_worker->m_listVersion;
		EmailMessagePartInfo *rmInfo = new EmailMessagePartInfo();
		rmInfo->updateType = 3;
		rmInfo->index = removedPos;
		rmInfo->count = g_env.m_worker->GetMessageCount();
		rmInfo->version = updateSeq;
		rmInfo->SetData(NULL);
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 1636, rmInfo);
	}
	return 0;
}

int RequestMessageSend::GetFolderById(SqliteDatabase *db, int accountId, int folderId,
				      EmailFolder *folder)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderById());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	IbisAutoPtr<SqliteResultSet> rs;
	err = 0;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (!rs->Next(&err)) {
		stmt->Close();
		db->Unlock();
		return 0x80106A92;
	}

	IbisAutoPtr<IbisInteger> colFolderId(rs->GetInt(0, &err));
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	IbisAutoPtr<StringBase> colFolderUid(rs->GetString(1, &err));
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	IbisAutoPtr<StringBase> colFolderName(rs->GetString(2, &err));
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	IbisAutoPtr<IbisInteger> colParentId(rs->GetInt(3, &err));
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	IbisAutoPtr<StringBase> colFolderPath(rs->GetString(4, &err));
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	IbisAutoPtr<IbisInteger> colUnreadCount(rs->GetInt(5, &err));
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	IbisAutoPtr<IbisInteger> colUnreadDisplay(rs->GetInt(6, &err));
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	IbisAutoPtr<IbisInteger> colFlags(rs->GetInt(7, &err));
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}

	folder->accountId = accountId;
	folder->folderId = colFolderId->value;
	folder->SetFolderUid(colFolderUid->GetString(), colFolderUid->GetLength());
	folder->SetFolderName(colFolderName->GetString(), colFolderName->GetLength());
	folder->parentId = colParentId->value;
	folder->SetFolderPath(colFolderPath->GetString(), colFolderPath->GetLength());
	folder->unreadCount = colUnreadCount->value;
	folder->unreadCountDisplayFlag = colUnreadDisplay->value;
	folder->flags = colFlags->value;

	stmt->Close();
	db->Unlock();
	return err;
}

int RequestMessageSend::MoveMessageToSent(SqliteDatabase *db, EmailAccount *account,
					  EmailSmtpInfo *smtpInfo, EmailMessage *message)
{
	if (db == NULL)
		return SqliteDatabase::GetInitializeError();

	IbisAutoPtr<EmailFolder> sentFolder(new EmailFolder());
	int err = GetFolderById(db, account->accountId, -2, sentFolder.Get());
	if (err < 0)
		return err;
	if (sentFolder->folderId == -6)
		return 0x80106A92;

	IbisAutoPtr<EmailFolder> outboxFolder(new EmailFolder());
	err = GetFolderById(db, account->accountId, -3, outboxFolder.Get());
	if (err < 0)
		return err;
	if (outboxFolder->folderId == -6)
		return 0x80106A92;

	RemoveOutboxMessageStatus(message->accountId, -3, message->messageId);
	if (!db->BeginTransaction())
		return db->GetLastError();

	bool setStatusFlag = (account->type == 0 && sentFolder->folderPath != NULL &&
			      !sentFolder->folderPath->IsEmpty());
	bool needUpload = IsCustomSentFolder(account, smtpInfo, sentFolder.Get());
	bool moveToSent = (account->type != 0 || sentFolder->folderPath == NULL ||
			   sentFolder->folderPath->IsEmpty() || needUpload);

	if (moveToSent)
		err = MoveMessageFolder(db, message->accountId, message->messageId, -3, -2,
					setStatusFlag);
	else
		err = DeleteMessageRecord(db, message->accountId, -3, message->messageId, NULL, 0,
					  NULL);
	if (err < 0) {
		db->RollbackTransaction();
		return err;
	}

	if ((message->flags & 1) == 0) {
		if (account->type != 0)
			err = RecalcFolderUnreadCounts(db, message->accountId, -3, -2);
		else
			err = UpdateFolderUnreadCounts(db, message->accountId, -3, -2, moveToSent);
		if (err < 0) {
			db->RollbackTransaction();
			return err;
		}
	}

	if (moveToSent) {
		IbisAutoPtr<EmailMessageStatus> status(new EmailMessageStatus());
		IbisAutoPtr<EmailMessage> sentMsg(new EmailMessage());
		err = GetMessageStatusAndMessage(db, message->messageId, status.Get(),
						 sentMsg.Get());
		if (err < 0) {
			db->RollbackTransaction();
			return err;
		}
		err = InsertSentMessageStatus(status.Release(), sentMsg.Release());
		if (err < 0) {
			db->RollbackTransaction();
			return err;
		}
	}

	if (!db->CommitTransaction()) {
		err = db->GetLastError();
		db->RollbackTransaction();
		return err;
	}

	if (needUpload) {
		if (!db->BeginTransaction())
			return db->GetLastError();
		err = QueueSentFolderMoveTask(db, account->accountId, outboxFolder.Get(),
					      sentFolder.Get(), message);
		if (err != 0) {
			db->RollbackTransaction();
			return err;
		}
		if (!db->CommitTransaction()) {
			err = db->GetLastError();
			db->RollbackTransaction();
			return err;
		}
		g_env.m_worker->GetTaskThread()->SetSequenceId(GetSequenceId());
		g_env.m_worker->GetTaskThread()->Start();
	}

	message->folderId = -2;
	return 0;
}

int RequestMessageSend::RefreshMessageStatus(SqliteDatabase *db, int messageId)
{
	IbisScopedLock lock(g_env.m_messageBufferMutex);
	IbisAutoPtr<EmailMessageStatus> status(new EmailMessageStatus());
	IbisAutoPtr<EmailMessage> msg(new EmailMessage());
	int err = GetMessageStatusAndMessage(db, messageId, status.Get(), msg.Get());
	if (err != 0)
		return err;
	UpdateMessageStatus(status.Release(), msg.Release(), m_listener, 1636, false, false);
	return 0;
}

int RequestMessageSend::UpdateMessageFlag(SqliteDatabase *db, int messageId, int flag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessageFlag());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":Flag", flag);
	err = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return err;
}

static __attribute__((always_inline)) int ReadMessageRow(SqliteResultSet *rs, EmailMessage *message, int *outErr)
{
	int err = 0;
	IbisAutoPtr<IbisInteger> colAccountId(rs->GetInt(0, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<IbisInteger> colFolderId(rs->GetInt(1, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<IbisInteger> colMessageId(rs->GetInt(2, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colUid(rs->GetString(3, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colMsgIdHdr(rs->GetString(4, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colFrom(rs->GetString(5, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colOrigFrom(rs->GetString(6, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colTo(rs->GetString(7, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colOrigTo(rs->GetString(8, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colCc(rs->GetString(9, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colOrigCc(rs->GetString(10, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colBcc(rs->GetString(11, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colOrigBcc(rs->GetString(12, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colReplyTo(rs->GetString(13, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colOrigReplyTo(rs->GetString(14, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colInReplyTo(rs->GetString(15, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colReferences(rs->GetString(16, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colSubject(rs->GetString(17, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colOrigSubject(rs->GetString(18, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colSentDate(rs->GetString(19, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colReceiveDate(rs->GetString(20, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colPriority(rs->GetString(21, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<StringBase> colPreviewBody(rs->GetString(22, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<IbisInteger> colAttachCount(rs->GetInt(23, &err));
	if (err != 0)
		return err;
	IbisAutoPtr<IbisInteger> colFlag(rs->GetInt(24, &err));
	if (err != 0)
		return err;

	message->accountId = colAccountId->value;
	message->folderId = colFolderId->value;
	message->SetMessageId(colMessageId->value);
	message->SetUid(colUid->GetString());
	delete message->messageIdHeader;
	message->messageIdHeader = new StringBase(colMsgIdHdr->GetString(), -1);
	message->SetFromAddress(colFrom->GetString());
	delete message->fromName;
	message->fromName = new StringBase(colOrigFrom->GetString(), -1);
	message->SetToAddress(colTo->GetString());
	delete message->toName;
	message->toName = new StringBase(colOrigTo->GetString(), -1);
	message->SetCcAddress(colCc->GetString());
	delete message->ccName;
	message->ccName = new StringBase(colOrigCc->GetString(), -1);
	message->SetBccAddress(colBcc->GetString());
	delete message->bccName;
	message->bccName = new StringBase(colOrigBcc->GetString(), -1);
	delete message->replyToAddress;
	message->replyToAddress = new StringBase(colReplyTo->GetString(), -1);
	delete message->replyToName;
	message->replyToName = new StringBase(colOrigReplyTo->GetString(), -1);
	delete message->subject;
	message->subject = new StringBase(colInReplyTo->GetString(), -1);
	delete message->dateHeader;
	message->dateHeader = new StringBase(colReferences->GetString(), -1);
	message->SetReceivedDate(colSubject->GetString());
	delete message->inReplyTo;
	message->inReplyTo = new StringBase(colOrigSubject->GetString(), -1);
	message->SetReferences(colSentDate->GetString());
	delete message->preview;
	message->preview = new StringBase(colReceiveDate->GetString(), -1);
	message->size = IbisInteger::ParseInt(colPriority->GetString(), -1);
	message->SetCharset(colPreviewBody->GetString());
	message->attachCount = colAttachCount->value;
	message->flags = colFlag->value;
	*outErr = 0;
	return 0;
}

int RequestMessageSend::GetForwardSourceMessage(SqliteDatabase *db, int messageId,
						EmailMessage *message)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectForwardSourceMessage());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":MessageID", messageId);
	IbisAutoPtr<SqliteResultSet> rs;
	err = 0;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs->Next(&err))
		err = ReadMessageRow(rs.Get(), message, &err);
	else
		err = 0;
	stmt->Close();
	db->Unlock();
	return err;
}

int RequestMessageSend::UpdateForwardSourceFlag(SqliteDatabase *db, EmailAccount *account,
						EmailMessage *message)
{
	(void)account;
	IbisAutoPtr<EmailMessage> srcMsg(new EmailMessage());
	int err = GetForwardSourceMessage(db, message->messageId, srcMsg.Get());
	if (err < 0)
		return err;
	if (srcMsg->messageId <= 0)
		return 0;
	err = UpdateMessageFlag(db, srcMsg->messageId, srcMsg->flags | 4);
	if (err < 0)
		return err;
	return RefreshMessageStatus(db, srcMsg->messageId);
}

int RequestMessageSend::QueueReplyFlagTask(SqliteDatabase *db, int accountId, EmailFolder *folder,
					   EmailMessage *message)
{
	IbisAutoPtr<StringBase> folderIdStr(StringBase::ValueOf(folder->folderId));
	IbisAutoPtr<StringBase> folderUid(
		new StringBase(folder->folderUid ? folder->folderUid->GetString() : NULL, -1));
	IbisAutoPtr<StringBase> folderPath(
		new StringBase(folder->folderPath ? folder->folderPath->GetString() : NULL, -1));
	IbisAutoPtr<TaskRecord> task(new TaskRecord());
	task->taskId = -1;

	int err = GetTaskByMessageId(db, task.Get(), accountId, message->messageId);
	if (err != 0)
		return err;

	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertTask(1));
	if (err < 0) {
		db->Unlock();
		return err;
	}

	int existingMsgId = -1;
	if (task->params[6] != NULL && task->params[6]->GetLength() > 0)
		existingMsgId = IbisInteger::ParseInt(task->params[6]->GetString(), -1);

	if (message->messageId == existingMsgId) {
		err = DeleteTask(db, task->params[6]);
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		int oldFlags = IbisInteger::ParseInt(task->params[8]->GetString(), -1);
		IbisAutoPtr<StringBase> newFlagsStr(StringBase::ValueOf(oldFlags | 2));
		if (email_strcasecmp(task->params[0]->GetString(), task->params[3]->GetString()) == 0 &&
		    email_strcasecmp(task->params[1]->GetString(), task->params[4]->GetString()) == 0 &&
		    email_strcasecmp(task->params[2]->GetString(), task->params[5]->GetString()) == 0 &&
		    email_strcasecmp(task->params[8]->GetString(), newFlagsStr->GetString()) == 0) {
			stmt->Close();
			db->Unlock();
			return 0;
		}
		stmt->BindInt(":AccountID", task->accountId);
		stmt->BindInt(":SequenceID", m_sequenceId);
		stmt->BindInt(":Type", task->type);
		stmt->BindInt(":Process", 0);
		stmt->BindText(":Prameter1", task->params[0]->GetString());
		stmt->BindText(":Prameter2", task->params[1]->GetString());
		stmt->BindText(":Prameter3", task->params[2]->GetString());
		stmt->BindText(":Prameter4", task->params[3]->GetString());
		stmt->BindText(":Prameter5", task->params[4]->GetString());
		stmt->BindText(":Prameter6", task->params[5]->GetString());
		stmt->BindText(":Prameter7", task->params[6]->GetString());
		stmt->BindText(":Prameter8", task->params[7]->GetString());
		stmt->BindText(":Prameter9", task->params[8]->GetString());
		stmt->BindText(":Prameter10", newFlagsStr->GetString());
		err = stmt->ExecuteUpdate();
	} else if (message->uid != NULL && message->uid->GetString() != NULL &&
		   email_strlen(message->uid->GetString()) != 0) {
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":SequenceID", m_sequenceId);
		stmt->BindInt(":Type", 0);
		stmt->BindInt(":Process", 0);
		stmt->BindText(":Prameter1", folderIdStr->GetString());
		stmt->BindText(":Prameter2", folderPath->GetString());
		stmt->BindText(":Prameter3", folderUid->GetString());
		stmt->BindText(":Prameter4", "");
		stmt->BindText(":Prameter5", "");
		stmt->BindText(":Prameter6", "");
		IbisAutoPtr<StringBase> msgIdStr(StringBase::ValueOf(message->messageId));
		stmt->BindText(":Prameter7", msgIdStr->GetString());
		stmt->BindText(":Prameter8", message->uid ? message->uid->GetString() : NULL);
		IbisAutoPtr<StringBase> oldFlagsStr(StringBase::ValueOf(message->flags));
		IbisAutoPtr<StringBase> newFlagsStr(StringBase::ValueOf(message->flags | 2));
		stmt->BindText(":Prameter9", oldFlagsStr->GetString());
		stmt->BindText(":Prameter10", newFlagsStr->GetString());
		err = stmt->ExecuteUpdate();
	}
	stmt->Close();
	db->Unlock();
	return err >= 0 ? 0 : err;
}

int RequestMessageSend::GetReplySourceMessage(SqliteDatabase *db, int messageId,
					      EmailMessage *message)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectReplySourceMessage());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":MessageID", messageId);
	IbisAutoPtr<SqliteResultSet> rs;
	err = 0;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs->Next(&err))
		err = ReadMessageRow(rs.Get(), message, &err);
	else
		err = 0;
	stmt->Close();
	db->Unlock();
	return err;
}

int RequestMessageSend::UpdateReplySourceFlag(SqliteDatabase *db, EmailAccount *account,
					      EmailMessage *message)
{
	IbisAutoPtr<EmailMessage> srcMsg(new EmailMessage());
	int err = GetReplySourceMessage(db, message->messageId, srcMsg.Get());
	if (err < 0)
		return err;
	if (srcMsg->messageId <= 0)
		return 0;
	err = UpdateMessageFlag(db, srcMsg->messageId, srcMsg->flags | 0x82);
	if (err < 0)
		return err;
	IbisAutoPtr<EmailFolder> folder(new EmailFolder());
	err = GetFolderById(db, srcMsg->accountId, srcMsg->folderId, folder.Get());
	if (err < 0)
		return err;
	if (folder->folderId == -6)
		return 0x80106A92;
	if (account->type == 0 && folder->folderPath != NULL && !folder->folderPath->IsEmpty()) {
		err = QueueReplyFlagTask(db, srcMsg->accountId, folder.Get(), srcMsg.Get());
		if (err < 0)
			return err;
	}
	return RefreshMessageStatus(db, srcMsg->messageId);
}

int RequestMessageSend::UpdateMessageBoundarySizeStatus(SqliteDatabase *db, int messageId,
							StringBase *boundary, int messageSize,
							int statusFlag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(),
				       SqlQuery::UpdateMessageBoundarySizeStatus());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindText(":Boundary", boundary->GetString());
	stmt->BindInt(":MessageSize", messageSize);
	stmt->BindInt(":StatusFlag", statusFlag);
	stmt->BindInt(":MessageID", messageId);
	err = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return err >= 0 ? 0 : err;
}

int RequestMessageSend::UpdateMessageSentDate(SqliteDatabase *db, int messageId,
					      StringBase *sentDate)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), g_sqlUpdateMessageSentDate);
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindText(":SentDate", sentDate->GetString());
	stmt->BindInt(":MessageID", messageId);
	err = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	return err >= 0 ? 0 : err;
}

int RequestMessageSend::ConnectSmtp(EmailSmtpInfo *smtpInfo)
{
	SmtpProtocol *smtp = new SmtpProtocol(smtpInfo->hostName->GetString(), smtpInfo->port,
					      smtpInfo->userId->GetString(),
					      smtpInfo->password->GetString());
	m_smtpProtocol = smtp;
	if (smtp == NULL)
		return 0x80106A04;
	switch (smtpInfo->useSSL) {
	case 0:
		smtp->m_securityType = 0;
		break;
	case 1:
		smtp->m_securityType = 2;
		break;
	case 2:
		smtp->m_securityType = 1;
		break;
	default:
		break;
	}

	switch (smtpInfo->authType) {
	case 0:
		smtp->m_authType = 0;
		break;
	case 1:
		smtp->m_authType = 1;
		break;
	case 2:
		smtp->m_authType = 2;
		break;
	case 3:
		smtp->m_authType = 3;
		break;
	case 5:
		smtp->m_authType = 5;
		break;
	default:
		break;
	}

	int err = smtp->Connect(this, 300000000, 30000000, 0, 0);
	if (err < 0) {
		m_smtpProtocol->GetServerMessage();
		return err;
	}
	return 0;
}

bool RequestMessageSend::AuthenticateSmtp(EventListener *listener, EmailSmtpInfo *smtpInfo)
{
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	int err = ConnectSmtp(smtpInfo);
	if (err != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, SEND_FILE, 384);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	int authResult = 0;
	if (m_smtpProtocol == NULL) {
		err = 0x80106A04;
	} else {
		OnSocketEvent(3);
		err = m_smtpProtocol->Authenticate(&authResult);
		if (err >= 0) {
			if (IsCanceled(false)) {
				if (listener != NULL)
					listener->OnCancel(m_eventRequest,
							   m_eventRequest->GetEventId());
				return false;
			}
			return true;
		}
		if (authResult < 0 || authResult > 1) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 407);
			return false;
		}
	}
	if (err == (int)0x80106A18) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A18, 0, m_smtpProtocol->GetServerMessage(),
					  SEND_FILE, 401);
	} else if (listener != NULL) {
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0, NULL,
				  SEND_FILE, 403);
	}
	return false;
}

int RequestMessageSend::GetMessageParts(SqliteDatabase *db, int accountId, int folderId,
					int messageId, IbisPointerVector<EmailMessagePart> *parts)
{
	int err = 0;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageParts(1));
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	IbisAutoPtr<SqliteResultSet> rs;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0;
	}
	while (rs->Next(&err)) {
		IbisAutoPtr<IbisInteger> colAccountId(rs->GetInt(0, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<IbisInteger> colFolderId(rs->GetInt(1, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<IbisInteger> colMessageId(rs->GetInt(2, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<IbisInteger> colPartId(rs->GetInt(3, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<IbisInteger> colType(rs->GetInt(4, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<StringBase> colContentType(rs->GetString(6, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<StringBase> colCharset(rs->GetString(7, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<StringBase> colEncoding(rs->GetString(8, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<StringBase> colFileName(rs->GetString(9, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<StringBase> colCid(rs->GetString(10, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<StringBase> colSection(rs->GetString(11, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<StringBase> colFilePath(rs->GetString(12, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}
		IbisAutoPtr<IbisInteger> colDownloadStatus(rs->GetInt(13, &err));
		if (err != 0) {
			stmt->Close();
			db->Unlock();
			return err;
		}

		EmailMessagePart *part = new EmailMessagePart();
		part->accountId = colAccountId->value;
		part->folderId = colFolderId->value;
		part->messageId = colMessageId->value;
		part->partId = colPartId->value;
		part->type = colType->value;
		part->SetContentType(colContentType->GetString());
		part->SetCharset(colCharset->GetString());
		part->SetEncoding(colEncoding->GetString());
		{
			IbisAutoPtr<StringBase> encodedName(new StringBase());
			if (colFileName->GetLength() > 0) {
				IbisAutoPtr<StringBase> encWord(
					EncodeMimeHeaderWord(colFileName->GetString(), 0, &err));
				encodedName->Append(encWord.Get());
				if (err != 0) {
					stmt->Close();
					db->Unlock();
					return err;
				}
			}
			part->SetFileName(encodedName->GetString());
		}
		part->SetContentId(colCid->GetString());
		part->SetFilePath(colFilePath->GetString());
		switch (colDownloadStatus->value) {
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
	return err;
}

int RequestMessageSend::ConnectPop3(EmailAccount *account)
{
	if (m_receiveProtocol != NULL) {
		m_receiveProtocol->Quit();
		m_receiveProtocol->Disconnect();
		if (m_receiveProtocol != NULL) {
			delete m_receiveProtocol;
			m_receiveProtocol = NULL;
		}
	}
	Pop3Protocol *pop3 = new Pop3Protocol(account->hostName->GetString(), account->port,
					      account->userId->GetString(),
					      account->password->GetString());
	m_receiveProtocol = pop3;
	if (pop3 == NULL)
		return 0x80106A04;
	switch (account->useSSL) {
	case 0:
		pop3->m_securityType = 0;
		break;
	case 1:
		pop3->m_securityType = 2;
		break;
	case 2:
		pop3->m_securityType = 1;
		break;
	default:
		break;
	}

	switch (account->authType) {
	case 2:
		pop3->m_authType = 2;
		break;
	case 3:
		pop3->m_authType = 3;
		break;
	case 4:
		pop3->m_authType = 4;
		break;
	case 6:
		pop3->m_authType = 6;
		break;
	default:
		break;
	}

	int err = pop3->Connect(this, 300000000, 30000000, 0, 0);
	if (err < 0)
		return err;
	return 0;
}

bool RequestMessageSend::AuthenticatePop3(EventListener *listener, EmailAccount *account)
{
	int err = ConnectPop3(account);
	if (err != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, SEND_FILE, 289);
		if (m_receiveProtocol != NULL) {
			m_receiveProtocol->Quit();
			m_receiveProtocol->Disconnect();
			delete m_receiveProtocol;
			m_receiveProtocol = NULL;
		}
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		if (m_receiveProtocol != NULL) {
			m_receiveProtocol->Quit();
			m_receiveProtocol->Disconnect();
			delete m_receiveProtocol;
			m_receiveProtocol = NULL;
		}
		return false;
	}
	int authResult = 0;
	if (m_receiveProtocol == NULL) {
		err = 0x80106A04;
	} else {
		OnSocketEvent(3);
		err = m_receiveProtocol->Authenticate(&authResult);
		if (err >= 0) {
			if (IsCanceled(false)) {
				if (listener != NULL)
					listener->OnCancel(m_eventRequest,
							   m_eventRequest->GetEventId());
				if (m_receiveProtocol != NULL) {
					m_receiveProtocol->Quit();
					m_receiveProtocol->Disconnect();
					delete m_receiveProtocol;
					m_receiveProtocol = NULL;
				}
				return false;
			}
			if (m_receiveProtocol != NULL) {
				m_receiveProtocol->Quit();
				m_receiveProtocol->Disconnect();
				delete m_receiveProtocol;
				m_receiveProtocol = NULL;
			}
			if (IsCanceled(false)) {
				if (listener != NULL)
					listener->OnCancel(m_eventRequest,
							   m_eventRequest->GetEventId());
				return false;
			}
			return true;
		}
		if (authResult < 0 || authResult > 1) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 326);
			if (m_receiveProtocol != NULL) {
				m_receiveProtocol->Quit();
				m_receiveProtocol->Disconnect();
				delete m_receiveProtocol;
				m_receiveProtocol = NULL;
			}
			return false;
		}
	}
	if (err == (int)0x80106A18) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A18, 0, m_receiveProtocol->GetServerMessage(),
					  SEND_FILE, 320);
	} else if (listener != NULL) {
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0, NULL,
				  SEND_FILE, 322);
	}
	if (m_receiveProtocol != NULL) {
		m_receiveProtocol->Quit();
		m_receiveProtocol->Disconnect();
		if (m_receiveProtocol != NULL) {
			delete m_receiveProtocol;
			m_receiveProtocol = NULL;
		}
	}
	return false;
}

int RequestMessageSend::ConnectImap(EmailAccount *account)
{
	if (m_receiveProtocol != NULL) {
		m_receiveProtocol->Quit();
		m_receiveProtocol->Disconnect();
		if (m_receiveProtocol != NULL) {
			delete m_receiveProtocol;
			m_receiveProtocol = NULL;
		}
	}
	ImapProtocol *imap = new ImapProtocol(account->hostName->GetString(), account->port,
					      account->userId->GetString(),
					      account->password->GetString(),
					      account->address->GetString());
	m_receiveProtocol = imap;
	if (imap == NULL)
		return 0x80106A04;
	switch (account->useSSL) {
	case 0:
		imap->m_securityType = 0;
		break;
	case 1:
		imap->m_securityType = 2;
		break;
	case 2:
		imap->m_securityType = 1;
		break;
	default:
		break;
	}

	switch (account->authType) {
	case 1:
		imap->m_authType = 1;
		break;
	case 2:
		imap->m_authType = 2;
		break;
	case 3:
		imap->m_authType = 3;
		break;
	case 5:
		imap->m_authType = 5;
		break;
	default:
		break;
	}

	int err = imap->Connect(this, 300000000, 30000000, 0, 0);
	if (err < 0)
		return err;
	return 0;
}

bool RequestMessageSend::AuthenticateImap(EventListener *listener, EmailAccount *account)
{
	int err = ConnectImap(account);
	if (err != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, SEND_FILE, 191);
		if (m_receiveProtocol != NULL) {
			m_receiveProtocol->Quit();
			m_receiveProtocol->Disconnect();
			delete m_receiveProtocol;
			m_receiveProtocol = NULL;
		}
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		if (m_receiveProtocol != NULL) {
			m_receiveProtocol->Quit();
			m_receiveProtocol->Disconnect();
			delete m_receiveProtocol;
			m_receiveProtocol = NULL;
		}
		return false;
	}
	int authResult = 0;
	if (m_receiveProtocol == NULL) {
		err = 0x80106A04;
	} else {
		OnSocketEvent(3);
		err = m_receiveProtocol->Authenticate(&authResult);
		if (err >= 0) {
			if (IsCanceled(false)) {
				if (listener != NULL)
					listener->OnCancel(m_eventRequest,
							   m_eventRequest->GetEventId());
				if (m_receiveProtocol != NULL) {
					m_receiveProtocol->Quit();
					m_receiveProtocol->Disconnect();
					delete m_receiveProtocol;
					m_receiveProtocol = NULL;
				}
				return false;
			}
			if (m_receiveProtocol != NULL) {
				m_receiveProtocol->Quit();
				m_receiveProtocol->Disconnect();
				delete m_receiveProtocol;
				m_receiveProtocol = NULL;
			}
			if (IsCanceled(false)) {
				if (listener != NULL)
					listener->OnCancel(m_eventRequest,
							   m_eventRequest->GetEventId());
				return false;
			}
			return true;
		}
		if (authResult < 0 || authResult > 1) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 231);
			if (m_receiveProtocol != NULL) {
				m_receiveProtocol->Quit();
				m_receiveProtocol->Disconnect();
				delete m_receiveProtocol;
				m_receiveProtocol = NULL;
			}
			return false;
		}
	}
	if (err == (int)0x80106A18) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A18, 0, m_receiveProtocol->GetServerMessage(),
					  SEND_FILE, 225);
	} else if (listener != NULL) {
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0, NULL,
				  SEND_FILE, 227);
	}
	if (m_receiveProtocol != NULL) {
		m_receiveProtocol->Quit();
		m_receiveProtocol->Disconnect();
		if (m_receiveProtocol != NULL) {
			delete m_receiveProtocol;
			m_receiveProtocol = NULL;
		}
	}
	return false;
}

int RequestMessageSend::GetOutboxMessages(SqliteDatabase *db, int accountId,
					  IbisPointerVector<EmailMessage> *messages)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessagesByStatusFlag());
	if (err < 0) {
		db->Unlock();
		return err;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", -3);
	stmt->BindInt(":StatusFlag", -3);
	IbisAutoPtr<SqliteResultSet> rs;
	err = 0;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		return err;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0;
	}
	while (rs->Next(&err)) {
		EmailMessage *msg = new EmailMessage();
		err = ReadMessageRow(rs.Get(), msg, &err);
		if (err != 0) {
			delete msg;
			stmt->Close();
			db->Unlock();
			return err;
		}
		messages->Add(msg);
	}
	stmt->Close();
	db->Unlock();
	return err;
}

int RequestMessageSend::SendMessages(EventListener *listener, SqliteDatabase *db,
				     EmailAccount *account, EmailSmtpInfo *smtpInfo)
{
	IbisAutoPtr<IbisPointerVector<EmailMessage> > messages(
		new IbisPointerVector<EmailMessage>(false, true));
	int err = GetOutboxMessages(db, account->accountId, messages.Get());
	if (err != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, SEND_FILE, 494);
		return -1;
	}
	if (messages->GetCount() == 0)
		return 0;
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	bool authOk = false;
	if (smtpInfo->authType == 0) {
		if (account->type == 0)
			authOk = AuthenticateImap(listener, account);
		if (account->type == 1)
			authOk = AuthenticatePop3(listener, account);
		if (!authOk)
			return -1;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return -1;
	}

	int totalCount = messages->GetCount();
	if (!AuthenticateSmtp(listener, smtpInfo)) {
		if (m_smtpProtocol != NULL) {
			m_smtpProtocol->Quit();
			m_smtpProtocol->Disconnect();
			delete m_smtpProtocol;
			m_smtpProtocol = NULL;
		}
		return -1;
	}

	for (int i = 0; i < messages->GetCount(); i++) {
		if (IsCanceled(false)) {
			if (listener != NULL)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		EmailMessage *msg = messages->GetAt(i);
		IbisAutoPtr<IbisPointerVector<EmailMessagePart> > parts(
			new IbisPointerVector<EmailMessagePart>(false, true));
		err = GetMessageParts(db, msg->accountId, msg->folderId, msg->messageId,
				      parts.Get());
		if (err < 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 568);
			return err;
		}
		if (IsCanceled(false)) {
			if (listener != NULL)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		IbisAutoPtr<IbisPointerVector<StringBase> > toList(
			new IbisPointerVector<StringBase>(false, true));
		if (msg->GetToAddress() != NULL &&
		    email_strlen(msg->GetToAddress()) != 0) {
			IbisAutoPtr<StringBase> toCopy(
				new StringBase(msg->toAddress->GetString(), -1));
			IbisAutoPtr<IbisPointerVector<ParsedAddress> > parsed(
				ParseAddressList(toCopy.Get()));
			for (int j = 0; j < parsed->GetCount(); j++) {
				ParsedAddress *entry = parsed->GetAt(j);
				IbisAutoPtr<StringBase> addr(new StringBase("<", -1));
				addr->Append(entry->address->GetString(), -1);
				addr->Append(">", -1);
				toList->Add(addr.Release());
			}
		}

		IbisAutoPtr<IbisPointerVector<StringBase> > ccList(
			new IbisPointerVector<StringBase>(false, true));
		if (msg->ccAddress != NULL && msg->ccAddress->GetString() != NULL &&
		    email_strlen(msg->ccAddress->GetString()) != 0) {
			IbisAutoPtr<StringBase> ccCopy(
				new StringBase(msg->ccAddress->GetString(), -1));
			IbisAutoPtr<IbisPointerVector<ParsedAddress> > parsed(
				ParseAddressList(ccCopy.Get()));
			for (int j = 0; j < parsed->GetCount(); j++) {
				ParsedAddress *entry = parsed->GetAt(j);
				IbisAutoPtr<StringBase> addr(new StringBase("<", -1));
				addr->Append(entry->address->GetString(), -1);
				addr->Append(">", -1);
				ccList->Add(addr.Release());
			}
		}

		IbisAutoPtr<IbisPointerVector<StringBase> > bccList(
			new IbisPointerVector<StringBase>(false, true));
		if (msg->bccAddress != NULL && msg->bccAddress->GetString() != NULL &&
		    email_strlen(msg->bccAddress->GetString()) != 0) {
			IbisAutoPtr<StringBase> bccCopy(
				new StringBase(msg->bccAddress->GetString(), -1));
			IbisAutoPtr<IbisPointerVector<ParsedAddress> > parsed(
				ParseAddressList(bccCopy.Get()));
			for (int j = 0; j < parsed->GetCount(); j++) {
				ParsedAddress *entry = parsed->GetAt(j);
				IbisAutoPtr<StringBase> addr(new StringBase("<", -1));
				addr->Append(entry->address->GetString(), -1);
				addr->Append(">", -1);
				bccList->Add(addr.Release());
			}
		}

		if (IsCanceled(false)) {
			if (listener != NULL)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		IbisAutoPtr<StringBase> headerStr(new StringBase("", -1));
		IbisAutoPtr<IbisPointerVector<StringBase> > partHeaders(
			new IbisPointerVector<StringBase>(false, true));
		IbisAutoPtr<StringBase> utcDate(new StringBase("", -1));
		err = BuildMimeHeaders(db, msg, parts.Get(), headerStr.Get(), partHeaders.Get(),
				       utcDate.Get(), true);
		if (err < 0) {
			if (m_smtpProtocol != NULL) {
				m_smtpProtocol->Quit();
				m_smtpProtocol->Disconnect();
			}
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 639);
			return err;
		}
		if (IsCanceled(false)) {
			if (listener != NULL)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		IbisAutoPtr<IbisPointerVector<SmtpPart> > smtpParts(
			new IbisPointerVector<SmtpPart>(false, true));
		for (int n = 0; n < parts->GetCount(); n++) {
			EmailMessagePart *part = parts->GetAt(n);
			SmtpPart *smtpPart = new SmtpPart();
			if (n < reinterpret_cast<IbisVector *>(partHeaders.Get())->GetCount()) {
				StringBase *ph = static_cast<StringBase *>(
					reinterpret_cast<IbisVector *>(partHeaders.Get())->GetAt(n));
				smtpPart->SetHeader(ph->GetString(), -1);
			}
			smtpPart->SetContentType(part->contentType->GetString(), -1);
			smtpPart->SetCharset(part->charset->GetString(), -1);
			smtpPart->SetFileName(part->fileName->GetString(), -1);
			smtpPart->SetFilePath(part->filePath->GetString(), -1);
			delete smtpPart->encoding;
			smtpPart->encoding = new StringBase(part->encoding->GetString(), -1);
			smtpPart->partType = part->type;
			smtpParts->Add(smtpPart);
		}

		if (IsCanceled(false)) {
			if (listener != NULL)
				listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
			return -1;
		}

		IbisAutoPtr<StringBase> boundary(new StringBase());
		int messageSize = 0;
		IbisAutoPtr<StringBase> fromCopy(
			new StringBase(msg->fromAddress ? msg->fromAddress->GetString() : NULL, -1));
		IbisAutoPtr<IbisPointerVector<ParsedAddress> > parsedFrom(
			ParseAddressList(fromCopy.Get()));
		IbisAutoPtr<StringBase> mailFrom(new StringBase("", -1));
		if (parsedFrom->GetCount() > 0) {
			ParsedAddress *entry = parsedFrom->GetAt(0);
			mailFrom->Append("<", -1);
			mailFrom->Append(entry->address->GetString(), -1);
			mailFrom->Append(">", -1);
		}

		err = m_smtpProtocol->SendMail(mailFrom->GetString(),
					       reinterpret_cast<IbisVector *>(toList.Get()),
					       reinterpret_cast<IbisVector *>(ccList.Get()),
					       reinterpret_cast<IbisVector *>(bccList.Get()),
					       headerStr->GetString(),
					       reinterpret_cast<IbisVector *>(smtpParts.Get()),
					       boundary.Get());
		if (err < 0) {
			if (err == (int)0x80106A11) {
				if (i == messages->GetCount() - 1) {
					if (m_smtpProtocol != NULL) {
						m_smtpProtocol->Quit();
						m_smtpProtocol->Disconnect();
					}
					if (listener != NULL)
						listener->OnError(m_eventRequest,
								  m_eventRequest->GetEventId(),
								  0x80106A11, 0,
								  m_smtpProtocol->GetServerMessage(),
								  SEND_FILE, 698);
					return err;
				}
				EmailServerCheckResult *progress = new EmailServerCheckResult();
				progress->sslType = i + 1;
				progress->authType = totalCount;
				if (listener != NULL)
					listener->OnSuccess(m_eventRequest, 1635, progress);
				if (m_smtpProtocol != NULL) {
					m_smtpProtocol->Quit();
					m_smtpProtocol->Disconnect();
					delete m_smtpProtocol;
					m_smtpProtocol = NULL;
				}
				if (!AuthenticateSmtp(listener, smtpInfo)) {
					if (m_smtpProtocol != NULL) {
						err = m_smtpProtocol->m_lastError;
						if (listener != NULL)
							listener->OnError(
								m_eventRequest,
								m_eventRequest->GetEventId(), err,
								0,
								m_smtpProtocol->GetServerMessage(),
								SEND_FILE, 718);
						m_smtpProtocol->Quit();
						m_smtpProtocol->Disconnect();
						delete m_smtpProtocol;
						m_smtpProtocol = NULL;
					} else {
						err = 0x80106A01;
						if (listener != NULL)
							listener->OnError(
								m_eventRequest,
								m_eventRequest->GetEventId(),
								0x80106A01, 0, NULL, SEND_FILE,
								725);
					}
					return err;
				}
				continue;
			}
			if (m_smtpProtocol != NULL) {
				m_smtpProtocol->Quit();
				m_smtpProtocol->Disconnect();
			}
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 737);
			return err;
		}

		if (!db->BeginTransaction()) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  db->GetLastError(), 0, NULL, SEND_FILE, 748);
			return -1;
		}
		err = UpdateMessageSentDate(db, msg->messageId, utcDate.Get());
		if (err < 0) {
			db->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 755);
			return err;
		}
		err = UpdateMessageBoundarySizeStatus(db, msg->messageId, boundary.Get(),
						      messageSize, 2);
		if (err < 0) {
			db->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 763);
			return err;
		}
		err = UpdateMessagePartStatusFlag(db, msg->messageId, 2);
		if (err < 0) {
			db->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 772);
			return err;
		}
		if (!db->CommitTransaction()) {
			err = db->GetLastError();
			db->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 780);
			return -1;
		}

		if (!db->BeginTransaction()) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  db->GetLastError(), 0, NULL, SEND_FILE, 786);
			return -1;
		}
		err = UpdateReplySourceFlag(db, account, msg);
		if (err < 0) {
			db->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 794);
			return err;
		}
		err = UpdateForwardSourceFlag(db, account, msg);
		if (err < 0) {
			db->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 802);
			return err;
		}
		if (!db->CommitTransaction()) {
			err = db->GetLastError();
			db->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 810);
			return -1;
		}

		err = MoveMessageToSent(db, account, smtpInfo, msg);
		if (err < 0) {
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, SEND_FILE, 817);
			return err;
		}

		EmailServerCheckResult *progress = new EmailServerCheckResult();
		progress->sslType = i + 1;
		progress->authType = totalCount;
		if (listener != NULL)
			listener->OnSuccess(m_eventRequest, 1635, progress);
		AddConsoleCounter(1);
	}

	if (m_smtpProtocol != NULL) {
		m_smtpProtocol->Quit();
		m_smtpProtocol->Disconnect();
		delete m_smtpProtocol;
		m_smtpProtocol = NULL;
	}
	return 0;
}

EmailSmtpInfo *RequestMessageSend::GetSmtpDetail(SqliteDatabase *db, int smtpId, int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int err = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectSmtpDetail());
	if (err < 0) {
		*outError = err;
		db->Unlock();
		return NULL;
	}
	stmt->BindInt(":SmtpID", smtpId);
	IbisAutoPtr<SqliteResultSet> rs;
	err = 0;
	err = stmt->ExecuteQuery(rs.GetAddress());
	if (err != 0) {
		stmt->Close();
		db->Unlock();
		*outError = err;
		return NULL;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		*outError = 0x80106A04;
		return NULL;
	}
	IbisAutoPtr<EmailSmtpInfo> info(new EmailSmtpInfo());
	if (!rs->Next(&err)) {
		stmt->Close();
		db->Unlock();
		*outError = 0x80106AB5;
		return NULL;
	}

	IbisAutoPtr<IbisInteger> colSmtpId(rs->GetInt(0, &err));
	if (err != 0) {
		*outError = err;
		stmt->Close();
		db->Unlock();
		return NULL;
	}
	IbisAutoPtr<StringBase> colHostName(rs->GetString(1, &err));
	if (err != 0) {
		*outError = err;
		stmt->Close();
		db->Unlock();
		return NULL;
	}
	IbisAutoPtr<IbisInteger> colPort(rs->GetInt(2, &err));
	if (err != 0) {
		*outError = err;
		stmt->Close();
		db->Unlock();
		return NULL;
	}
	IbisAutoPtr<StringBase> colUserId(rs->GetString(3, &err));
	if (err != 0) {
		*outError = err;
		stmt->Close();
		db->Unlock();
		return NULL;
	}
	IbisAutoPtr<StringBase> colPassword(rs->GetString(4, &err));
	if (err != 0) {
		*outError = err;
		stmt->Close();
		db->Unlock();
		return NULL;
	}
	IbisAutoPtr<IbisInteger> colUseSsl(rs->GetInt(5, &err));
	if (err != 0) {
		*outError = err;
		stmt->Close();
		db->Unlock();
		return NULL;
	}
	IbisAutoPtr<IbisInteger> colAuthType(rs->GetInt(6, &err));
	if (err != 0) {
		*outError = err;
		stmt->Close();
		db->Unlock();
		return NULL;
	}

	info->smtpId = colSmtpId->value;
	info->SetHostName(colHostName->GetString());
	info->port = colPort->value;
	info->SetUserId(colUserId->GetString());
	info->SetPassword(colPassword->GetString());
	int useSsl = colUseSsl->value;
	if (useSsl < 0 || useSsl > 2)
		useSsl = -1;
	info->useSSL = useSsl;
	int authType = colAuthType->value;
	switch (authType) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 5:
		break;
	default:
		authType = -1;
		break;
	}
	info->authType = authType;
	stmt->Close();
	db->Unlock();
	return info.Release();
}

bool RequestMessageSend::Execute(EventListener *listener)
{
	if (listener != NULL)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	m_listener = listener;
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, SEND_FILE, 91);
		return false;
	}

	int err;
	IbisAutoPtr<EmailAccount> account(GetAccountDetail(db.operator->(), m_accountId, &err));
	if (err < 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, SEND_FILE, 101);
		return false;
	}
	if (account.Get() == NULL || account->accountId == 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, SEND_FILE, 105);
		return false;
	}
	if (account->enable == -1) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, SEND_FILE, 109);
		return false;
	}

	bool inboxReady = false;
	err = IsInboxReady(db.operator->(), account.Get(), &inboxReady);
	if (err < 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, SEND_FILE, 117);
		return false;
	}
	if (!inboxReady) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106AB9, 0, NULL, SEND_FILE, 121);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	IbisAutoPtr<EmailSmtpInfo> smtpInfo(GetSmtpDetail(db.operator->(), account->primarySmtpId, &err));
	if (err < 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, SEND_FILE, 140);
		return false;
	}
	if (smtpInfo.Get() == NULL || smtpInfo->smtpId <= 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, SEND_FILE, 144);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	err = SendMessages(listener, db.operator->(), account.Get(), smtpInfo.Get());
	if (err < 0)
		return false;

	err = DeleteMessagesBeyondOffset(db.operator->(), account->accountId, -2,
					 g_env.m_maxMessageCount);
	if (err >= 0) {
		if (listener != NULL)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
		return true;
	}
	if (listener != NULL)
		listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0, NULL,
				  SEND_FILE, 163);
	return err != 0;
}
