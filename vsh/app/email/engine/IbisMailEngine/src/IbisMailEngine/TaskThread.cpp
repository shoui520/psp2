#include "TaskThread.h"
#include "EventResultBase.h"
#include "PRXMain.h"
#include "WorkerThread.h"
#include "../Data/Folder.h"
#include "../Data/Message.h"
#include "../Data/MessagePart.h"
#include "../Data/MessageStatus.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/MailReceiveManager.h"
#include "../Protocol/SmtpPart.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define TASK_THREAD_FILE EMAIL_ENGINE_SOURCE("TaskThread.cpp")

TaskThread::TaskThread(WorkerThread *worker)
	: IbisThread(g_env.m_taskThread.name->GetString(), g_env.m_taskThread.stackSize,
		     g_env.m_taskThread.priority, g_env.m_taskThread.cpuMask)
	, RequestBase()
	, m_worker(worker)
	, m_sequenceId(0)
{
}

TaskThread::~TaskThread()
{
	Stop();
	Join();
}

bool TaskThread::IsCanceled(bool)
{
	return false;
}

int TaskThread::RequeueTask(SqliteDatabase *db, const TaskRecord *task)
{
	TaskRecord *merged = NULL;
	TaskRecord *existing = new TaskRecord();
	int messageId = IbisInteger::ParseInt(task->params[6]->GetString(), -1);
	int ret = GetTask(db, messageId, existing, true);
	if (ret < 0) {
		if (existing)
			delete existing;
		return ret;
	}
	if (existing->taskId <= 0) {
		ret = InsertTask(db, task);
		if (ret < 0) {
			if (existing)
				delete existing;
			return ret;
		}
	} else {
		merged = MergeTask(const_cast<TaskRecord *>(task), existing);
		if (merged != NULL) {
			ret = InsertTask(db, merged);
			if (ret < 0) {
				if (existing)
					delete existing;
				if (merged)
					delete merged;
				return ret;
			}
		}
	}
	if (existing)
		delete existing;
	if (merged)
		delete merged;
	return 0;
}

int TaskThread::DeleteLocalMessage(SqliteDatabase *db, int accountId, int folderId, int messageId, int eventId)
{
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		EventResultBase *result = new EventResultBase(m_sequenceId, eventId, 0, 0, NULL,
							      TASK_THREAD_FILE, 2561);
		RemoveMessageStatus(accountId, folderId, messageId, NULL, 0, result);
	}
	int ret = DeleteMessagePartFiles(db, accountId, folderId, messageId);
	if (ret < 0)
		return ret;
	ret = DeleteMessagePart(db, accountId, folderId, messageId);
	if (ret < 0)
		return ret;
	ret = DeleteMessage(db, accountId, folderId, messageId);
	if (ret < 0)
		return ret;
	return 0;
}

int TaskThread::LoadMessage(SqliteDatabase *db, int messageId, EmailMessage *message, StringBase *outBoundary)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageList(5));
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
		return static_cast<int>(0x80106A04u);
	}
	if (!rs->Next(&ret)) {
		stmt->Close();
		db->Unlock();
		return static_cast<int>(0x80106A95u);
	}

	{
		IbisAutoPtr<IbisInteger> accountId(rs->GetInt(0, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(1, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> msgId(rs->GetInt(2, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> msgUid(rs->GetString(3, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> msgIdHdr(rs->GetString(4, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> from(rs->GetString(5, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> origFrom(rs->GetString(6, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> to(rs->GetString(7, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> origTo(rs->GetString(8, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> cc(rs->GetString(9, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> origCc(rs->GetString(10, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> bcc(rs->GetString(11, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> origBcc(rs->GetString(12, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> replyTo(rs->GetString(13, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> origReplyTo(rs->GetString(14, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> inReplyTo(rs->GetString(15, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> refs(rs->GetString(16, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> subject(rs->GetString(17, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> origSubject(rs->GetString(18, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> sentDate(rs->GetString(19, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> recvDate(rs->GetString(20, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> priority(rs->GetString(21, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> preview(rs->GetString(22, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> attachCount(rs->GetInt(23, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> flag(rs->GetInt(24, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> boundary(rs->GetString(27, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }

		message->accountId = accountId->value;
		message->folderId = folderId->value;
		message->SetMessageId(msgId->value);
		message->SetUid(msgUid->GetString());
		if (message->messageIdHeader) {
			delete message->messageIdHeader;
			message->messageIdHeader = NULL;
		}
		message->messageIdHeader = new StringBase(msgIdHdr->GetString(), -1);
		message->SetFromAddress(from->GetString());
		if (message->fromName) {
			delete message->fromName;
			message->fromName = NULL;
		}
		message->fromName = new StringBase(origFrom->GetString(), -1);
		message->SetToAddress(to->GetString());
		if (message->toName) {
			delete message->toName;
			message->toName = NULL;
		}
		message->toName = new StringBase(origTo->GetString(), -1);
		message->SetCcAddress(cc->GetString());
		if (message->ccName) {
			delete message->ccName;
			message->ccName = NULL;
		}
		message->ccName = new StringBase(origCc->GetString(), -1);
		message->SetBccAddress(bcc->GetString());
		if (message->bccName) {
			delete message->bccName;
			message->bccName = NULL;
		}
		message->bccName = new StringBase(origBcc->GetString(), -1);
		if (message->replyToAddress) {
			delete message->replyToAddress;
			message->replyToAddress = NULL;
		}
		message->replyToAddress = new StringBase(replyTo->GetString(), -1);
		if (message->replyToName) {
			delete message->replyToName;
			message->replyToName = NULL;
		}
		message->replyToName = new StringBase(origReplyTo->GetString(), -1);
		if (message->subject) {
			delete message->subject;
			message->subject = NULL;
		}
		message->subject = new StringBase(inReplyTo->GetString(), -1);
		if (message->dateHeader) {
			delete message->dateHeader;
			message->dateHeader = NULL;
		}
		message->dateHeader = new StringBase(refs->GetString(), -1);
		message->SetReceivedDate(subject->GetString());
		if (message->inReplyTo) {
			delete message->inReplyTo;
			message->inReplyTo = NULL;
		}
		message->inReplyTo = new StringBase(origSubject->GetString(), -1);
		message->SetReferences(sentDate->GetString());
		if (message->preview) {
			delete message->preview;
			message->preview = NULL;
		}
		message->preview = new StringBase(recvDate->GetString(), -1);
		message->size = IbisInteger::ParseInt(priority->GetString(), -1);
		message->SetCharset(preview->GetString());
		message->attachCount = attachCount->value;
		message->flags = flag->value;
		if (outBoundary != NULL && outBoundary->GetLength() > 0) {
			outBoundary->Clear();
			outBoundary->Append(boundary->GetString(), -1);
		}
	}

	stmt->Close();
	db->Unlock();
	return ret;
}

int TaskThread::LoadMessageByUid(SqliteDatabase *db, const TaskRecord *task, StringBase *messageUid,
				 EmailMessage *message)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectMessageByUid);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", task->accountId);
	stmt->BindInt(":FolderID", IbisInteger::ParseInt(task->params[3]->GetString(), -1));
	stmt->BindText(":MessageUID", messageUid->GetString());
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
		IbisAutoPtr<IbisInteger> accountId(rs->GetInt(0, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(1, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> msgId(rs->GetInt(2, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> uid(rs->GetString(3, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> from(rs->GetString(4, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> to(rs->GetString(5, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> cc(rs->GetString(6, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> bcc(rs->GetString(7, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> subject(rs->GetString(8, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> sentDate(rs->GetString(9, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> attachCount(rs->GetInt(10, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> preview(rs->GetString(11, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> flag(rs->GetInt(12, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> downloadedFlag(rs->GetInt(13, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }

		message->accountId = accountId->value;
		message->folderId = folderId->value;
		message->SetMessageId(msgId->value);
		message->SetUid(uid->GetString());
		message->SetFromAddress(from->GetString());
		message->SetToAddress(to->GetString());
		message->SetCcAddress(cc->GetString());
		message->SetBccAddress(bcc->GetString());
		message->SetReceivedDate(subject->GetString());
		message->SetReferences(sentDate->GetString());
		message->attachCount = attachCount->value;
		message->SetCharset(preview->GetString());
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
		ret = static_cast<int>(0x80106A95u);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int TaskThread::ApplyRemoteUpdate(SqliteDatabase *db, MailReceiveManager *, const TaskRecord *task,
				  StringBase *messageUid, int eventId)
{
	int accountId = task->accountId;
	int messageId = IbisInteger::ParseInt(task->params[6]->GetString(), -1);
	TaskRecord *nextTask = new TaskRecord();
	int ret = GetTask(db, messageId, nextTask, true);
	if (ret < 0) {
		if (nextTask)
			delete nextTask;
		return ret;
	}

	if (messageUid == NULL) {
		EmailMessage *msg = new EmailMessage();
		ret = LoadMessage(db, messageId, msg, NULL);
		if (ret != static_cast<int>(0x80106A95u) && ret < 0) {
			if (msg)
				delete msg;
			if (nextTask)
				delete nextTask;
			return ret;
		}
		if (ret == static_cast<int>(0x80106A95u) || msg->receiveStatus == -3) {
			if (nextTask->taskId > 0 && nextTask->type == 4)
				ret = InsertTask(db, nextTask);
			if (msg)
				delete msg;
			if (nextTask)
				delete nextTask;
			return ret;
		}
		ret = DeleteLocalMessage(db, accountId, msg->folderId, messageId, eventId);
		if (msg)
			delete msg;
		if (nextTask)
			delete nextTask;
		if (ret < 0)
			return ret;
		return 0;
	}

	EmailMessage *existingByUid = new EmailMessage();
	ret = LoadMessageByUid(db, task, messageUid, existingByUid);
	if (ret == 0) {
		EmailMessage *msg = new EmailMessage();
		ret = LoadMessage(db, messageId, msg, NULL);
		if (ret < 0) {
			if (msg)
				delete msg;
			if (existingByUid)
				delete existingByUid;
			if (nextTask)
				delete nextTask;
			return ret;
		}
		ret = DeleteLocalMessage(db, accountId, msg->folderId, messageId, eventId);
		if (ret < 0) {
			if (msg)
				delete msg;
			if (existingByUid)
				delete existingByUid;
			if (nextTask)
				delete nextTask;
			return ret;
		}
		if ((msg->flags & 1) == 0) {
			ret = MoveFolderUnreadCount(db, accountId, msg->folderId, -6);
			if (ret < 0) {
				if (msg)
					delete msg;
				if (existingByUid)
					delete existingByUid;
				if (nextTask)
					delete nextTask;
				return ret;
			}
		}
		if ((msg->flags & 1) == 0) {
			ret = UpdateAccountUnreadCount(db, accountId, true);
			if (ret < 0) {
				if (msg)
					delete msg;
				if (existingByUid)
					delete existingByUid;
				if (nextTask)
					delete nextTask;
				return ret;
			}
		}
		if (msg)
			delete msg;
		if (existingByUid)
			delete existingByUid;
		if (nextTask)
			delete nextTask;
		return 0;
	}
	if (ret != static_cast<int>(0x80106A95u)) {
		if (existingByUid)
			delete existingByUid;
		if (nextTask)
			delete nextTask;
		return ret;
	}

	int destFolderId = IbisInteger::ParseInt(task->params[3]->GetString(), -1);
	ret = UpdateMessageUid(db, task->accountId, destFolderId, messageId, messageUid);
	if (ret < 0) {
		if (existingByUid)
			delete existingByUid;
		if (nextTask)
			delete nextTask;
		return ret;
	}
	if (nextTask->taskId > 0) {
		if (nextTask->params[7] != NULL) {
			nextTask->params[7]->Clear();
			nextTask->params[7]->Append(messageUid->GetString(), -1);
		} else {
			nextTask->params[7] = new StringBase(messageUid->GetString(), -1);
		}
		ret = InsertTask(db, nextTask);
		if (ret < 0) {
			if (existingByUid)
				delete existingByUid;
			if (nextTask)
				delete nextTask;
			return ret;
		}
	} else {
		ret = UpdateMessageStatusFlag(db, messageId, 0);
		if (ret < 0) {
			if (existingByUid)
				delete existingByUid;
			if (nextTask)
				delete nextTask;
			return ret;
		}
		ret = UpdateMessagePartStatusFlag(db, messageId, 0);
		if (ret < 0) {
			if (existingByUid)
				delete existingByUid;
			if (nextTask)
				delete nextTask;
			return ret;
		}
	}
	if (existingByUid)
		delete existingByUid;
	if (nextTask)
		delete nextTask;
	return 0;
}

int TaskThread::LoadMessageParts(SqliteDatabase *db, int accountId, int folderId, int messageId,
				 IbisPointerVector<EmailMessagePart> *outParts)
{
	db->Lock();
	int ret = 0;
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageParts(1));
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
		return static_cast<int>(0x80106A04u);
	}
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> acct(rs->GetInt(0, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> fld(rs->GetInt(1, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> msg(rs->GetInt(2, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> partIdx(rs->GetInt(3, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> type(rs->GetInt(4, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> mimeType(rs->GetString(6, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> charset(rs->GetString(7, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> encoding(rs->GetString(8, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> fileName(rs->GetString(9, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> cid(rs->GetString(10, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> section(rs->GetString(11, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> filePath(rs->GetString(12, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> downloadedFlag(rs->GetInt(13, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }

		EmailMessagePart *part = new EmailMessagePart();
		part->accountId = acct->value;
		part->folderId = fld->value;
		part->messageId = msg->value;
		part->partId = partIdx->value;
		part->type = type->value;
		part->SetContentType(mimeType->GetString());
		part->SetCharset(charset->GetString());
		part->SetEncoding(encoding->GetString());
		part->SetFileName(fileName->GetString());
		part->SetContentId(cid->GetString());
		part->SetFilePath(filePath->GetString());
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
		outParts->Add(part);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int TaskThread::AppendMessageToImap(SqliteDatabase *db, const TaskRecord *task, int,
				    StringBase *outAppendUid, int *outError)
{
	int accountId = task->accountId;
	int destFolderId = IbisInteger::ParseInt(task->params[3]->GetString(), -1);
	StringBase *destFolderPath = task->params[4];
	StringBase *destUidValidity = task->params[5];
	int messageId = IbisInteger::ParseInt(task->params[6]->GetString(), -1);
	MailReceiveManager *receiveManager = g_env.m_receiveManager;

	IbisAutoPtr<ImapStatusResult> status(
		receiveManager->GetImapFolderStatus(accountId, destFolderPath->GetString(), "UIDVALIDITY", outError));
	if (*outError == static_cast<int>(0x80106AABu))
		return 2;
	if (*outError != 0)
		return 1;
	if (status.Get() == NULL)
		return 1;
	if (status->uidValidity == NULL) {
		*outError = static_cast<int>(0x80106AABu);
		return 2;
	}
	if (email_strcasecmp(status->uidValidity->GetString(), destUidValidity->GetString()) != 0) {
		*outError = static_cast<int>(0x80106AACu);
		return 2;
	}

	int flags = IbisInteger::ParseInt(task->params[9]->GetString(), -1);
	bool isSeen = (flags & 1) != 0;
	bool isAnswered = (flags & 2) != 0;
	bool isDraft = IsNonGmailTrash(receiveManager->GetProtocolType(),
				       receiveManager->GetProtocol()->GetHost(), destFolderId);
	IbisAutoPtr<StringBase> flagStr(new StringBase("", -1));
	if (isSeen || isAnswered || isDraft) {
		if (isSeen)
			flagStr->Append("\\Seen", -1);
		if (isAnswered) {
			if (flagStr->GetLength() > 0)
				flagStr->Append(" ", -1);
			flagStr->Append("\\Answered", -1);
		}
		if (isDraft) {
			if (flagStr->GetLength() > 0)
				flagStr->Append(" ", -1);
			flagStr->Append("\\Draft", -1);
		}
	}

	EmailMessage *message = new EmailMessage();
	IbisAutoPtr<StringBase> boundary(new StringBase("", -1));
	int ret = LoadMessage(db, messageId, message, boundary.Get());
	if (ret < 0) {
		*outError = ret;
		if (message)
			delete message;
		return 2;
	}

	IbisAutoPtr<IbisPointerVector<EmailMessagePart> > parts(
		new IbisPointerVector<EmailMessagePart>(false, true));
	ret = LoadMessageParts(db, accountId, destFolderId, messageId, parts.Get());
	if (ret < 0) {
		*outError = ret;
		if (message)
			delete message;
		return 2;
	}
	if (parts->GetCount() == 0) {
		*outError = 0;
		if (message)
			delete message;
		return 0;
	}

	IbisAutoPtr<StringBase> headers(new StringBase());
	IbisAutoPtr<IbisPointerVector<StringBase> > partHeaders(
		new IbisPointerVector<StringBase>(false, true));
	ret = BuildMimeHeaders(db, message, parts.Get(), headers.Get(), partHeaders.Get(), NULL, false);
	if (ret < 0) {
		*outError = ret;
		if (message)
			delete message;
		return 2;
	}

	IbisAutoPtr<IbisPointerVector<IbisObject> > smtpParts(
		new IbisPointerVector<IbisObject>(false, true));
	for (int i = 0; i < parts->GetCount(); ++i) {
		EmailMessagePart *part = parts->GetAt(i);
		SmtpPart *smtpPart = new SmtpPart();
		if (i < partHeaders->GetCount()) {
			if (smtpPart->header) {
				delete smtpPart->header;
				smtpPart->header = NULL;
			}
			smtpPart->header = new StringBase(partHeaders->GetAt(i)->GetString(), -1);
		}
		if (smtpPart->contentType) {
			delete smtpPart->contentType;
			smtpPart->contentType = NULL;
		}
		smtpPart->contentType = new StringBase(part->contentType->GetString(), -1);
		if (smtpPart->charset) {
			delete smtpPart->charset;
			smtpPart->charset = NULL;
		}
		smtpPart->charset = new StringBase(part->charset->GetString(), -1);
		if (smtpPart->fileName) {
			delete smtpPart->fileName;
			smtpPart->fileName = NULL;
		}
		smtpPart->fileName = new StringBase(part->fileName->GetString(), -1);
		if (smtpPart->filePath) {
			delete smtpPart->filePath;
			smtpPart->filePath = NULL;
		}
		smtpPart->filePath = new StringBase(part->filePath->GetString(), -1);
		smtpPart->partType = part->type;
		smtpParts->Add(smtpPart);
	}

	ret = receiveManager->ImapAppend(accountId, destFolderPath->GetString(), flagStr->GetString(),
					 headers->GetString(), smtpParts.Get(), boundary.Get(), outAppendUid);
	if (message)
		delete message;
	if (ret != 0) {
		*outError = ret;
		return 2;
	}
	return 0;
}

int TaskThread::ExecuteAppendDraftTask(SqliteDatabase *db, const TaskRecord *task, int *outError)
{
	int ret = AcquireReceiveConnection(db, task->accountId, 1341, NULL, NULL);
	if (ret != 0) {
		*outError = ret;
		return 1;
	}
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (!db->BeginTransaction())
		return db->GetLastError();

	IbisAutoPtr<StringBase> appendUid(new StringBase());
	ret = AppendMessageToImap(db, task, 1341, appendUid.Get(), outError);
	if (ret != 0) {
		db->RollbackTransaction();
		return ret;
	}
	ret = ApplyRemoteUpdate(db, g_env.m_receiveManager, task, appendUid.Get(), 1276);
	if (ret < 0) {
		db->RollbackTransaction();
		*outError = ret;
		return 2;
	}
	if (!db->CommitTransaction()) {
		*outError = db->GetLastError();
		db->RollbackTransaction();
		return 2;
	}
	*outError = 0;
	return 0;
}

int TaskThread::DeleteReceivedUid(SqliteDatabase *db, int accountId, int, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteReceivedUidList(3));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":MessageID", messageId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	stmt.Reset(NULL);
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int TaskThread::DeletePop3MatchingMessage(SqliteDatabase *db, int accountId, int folderId, int messageId,
					  StringBase *messageUid, IbisPointerVector<Pop3UidlEntry> *uidlList)
{
	if (db == NULL || uidlList == NULL)
		return static_cast<int>(0x80106A04u);

	for (int i = 0; i < uidlList->GetCount(); ++i) {
		if (uidlList->GetAt(i)->uid != NULL && messageUid != NULL &&
		    email_strcasecmp(uidlList->GetAt(i)->uid->GetString(), messageUid->GetString()) == 0) {
			int ret = g_env.m_receiveManager->Pop3Dele(accountId, uidlList->GetAt(i)->msgNum);
			if (ret != 0)
				return ret;
			if (!db->BeginTransaction())
				return db->GetLastError();
			ret = DeleteMessagePartFiles(db, accountId, folderId, messageId);
			if (ret < 0)
				return ret;
			ret = DeleteMessagePart(db, accountId, folderId, messageId);
			if (ret < 0)
				return ret;
			ret = DeleteMessage(db, accountId, folderId, messageId);
			if (ret < 0)
				return ret;
			ret = DeleteReceivedUid(db, accountId, -5, messageId);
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
	}
	return 0;
}

int TaskThread::DeletePop3MessageByTop(SqliteDatabase *db, int accountId, int folderId, int messageId,
				       StringBase *messageUid, int msgCount)
{
	if (db == NULL)
		return static_cast<int>(0x80106A04u);

	IbisAutoPtr<IbisPointerVector<Pop3UidlEntry> > singleList(
		new IbisPointerVector<Pop3UidlEntry>(false, true));
	for (int i = 1; i <= msgCount; ++i) {
		StringBase *uid = NULL;
		int ret = g_env.m_receiveManager->Pop3GetMessageUid(accountId, db, i, &uid);
		if (ret != 0)
			return ret;
		IbisAutoPtr<Pop3UidlEntry> entry(new Pop3UidlEntry());
		entry->msgNum = i;
		entry->uid = uid;
		singleList->Add(entry.Get());
		ret = DeletePop3MatchingMessage(db, accountId, folderId, messageId, messageUid, singleList.Get());
		if (ret != 0)
			return ret;
	}
	return 0;
}

int TaskThread::DeletePop3Message(SqliteDatabase *db, int accountId, int folderId, int messageId,
				  StringBase *messageUid)
{
	if (db == NULL)
		return static_cast<int>(0x80106A04u);

	int msgCount = 0;
	int ret = g_env.m_receiveManager->GetPop3MessageCount(accountId, -5, &msgCount);
	if (ret != 0)
		return ret;
	if (msgCount <= 0)
		return 0;

	if (msgCount < 20000) {
		IbisAutoPtr<IbisPointerVector<Pop3UidlEntry> > uidlList(
			new IbisPointerVector<Pop3UidlEntry>(false, true));
		if (g_env.m_receiveManager->Pop3UidlList(accountId, uidlList.Get()) != 0) {
			ret = DeletePop3MessageByTop(db, accountId, messageId, folderId, messageUid, msgCount);
			if (ret != 0)
				return ret;
		} else {
			ret = DeletePop3MatchingMessage(db, accountId, folderId, messageId, messageUid, uidlList.Get());
			if (ret != 0)
				return ret;
		}
	} else {
		for (int i = 1; i <= msgCount; ++i) {
			IbisAutoPtr<IbisPointerVector<Pop3UidlEntry> > uidlList(
				new IbisPointerVector<Pop3UidlEntry>(false, true));
			if (g_env.m_receiveManager->Pop3UidlSingle(accountId, i, uidlList.Get()) != 0) {
				ret = DeletePop3MessageByTop(db, accountId, folderId, messageId, messageUid, msgCount);
				if (ret != 0)
					return ret;
				break;
			}
			ret = DeletePop3MatchingMessage(db, accountId, folderId, messageId, messageUid, uidlList.Get());
			if (ret != 0)
				return ret;
		}
	}
	return 0;
}

int TaskThread::DeleteImapMessage(SqliteDatabase *db, int accountId, int folderId, int messageId,
				  StringBase *messageUid, StringBase *folderPath)
{
	int err = 0;
	ImapSelectResult *selectResult = NULL;
	{
		const char *path = folderPath->GetString();
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		if (g_env.m_receiveManager != NULL) {
			err = 0;
			selectResult = g_env.m_receiveManager->SelectImapFolder(accountId, path, &err);
		} else {
			err = static_cast<int>(0x80106A1Du);
		}
	}
	IbisAutoPtr<ImapSelectResult> selectGuard(selectResult);
	if (err != 0)
		return err;
	if (selectGuard.Get() == NULL)
		return static_cast<int>(0x80106A92u);

	int storeErr = 0;
	{
		const char *path = folderPath->GetString();
		const char *uid = messageUid->GetString();
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		if (g_env.m_receiveManager != NULL) {
			storeErr = 0;
			err = g_env.m_receiveManager->ImapUidStore(accountId, path, uid, 2, &storeErr);
		} else {
			storeErr = static_cast<int>(0x80106A1Du);
			err = static_cast<int>(0x80106A1Du);
		}
	}
	if (err != 0)
		return err;

	bool closed = false;
	{
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		if (g_env.m_receiveManager != NULL) {
			storeErr = 0;
			closed = g_env.m_receiveManager->CloseImapMailbox(accountId, &storeErr);
		} else {
			storeErr = static_cast<int>(0x80106A1Du);
		}
	}
	if (!closed)
		return storeErr;

	err = DeleteMessagePartFiles(db, accountId, folderId, messageId);
	if (err < 0)
		return err;
	err = DeleteMessagePart(db, accountId, folderId, messageId);
	if (err < 0)
		return err;
	err = DeleteMessage(db, accountId, folderId, messageId);
	if (err < 0)
		return err;
	return 0;
}

int TaskThread::GetAccountType(SqliteDatabase *db, int accountId, int *outType)
{
	if (db == NULL)
		return static_cast<int>(0x80106A04u);

	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountTypeAndLeaveFlag());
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
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> type(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		*outType = type->value;
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

int TaskThread::ExecuteDeleteTask(SqliteDatabase *db, const TaskRecord *task, int *outError)
{
	int accountId = task->accountId;
	int folderId = IbisInteger::ParseInt(task->params[0]->GetString(), -1);
	int messageId = IbisInteger::ParseInt(task->params[6]->GetString(), -1);
	StringBase *folderPath = task->params[1];
	StringBase *messageUid = task->params[7];
	int accountType = -1;

	if (!db->BeginTransaction()) {
		*outError = db->GetLastError();
		return 1;
	}
	int ret = GetAccountType(db, accountId, &accountType);
	if (ret != 0) {
		db->RollbackTransaction();
		*outError = ret;
		return 2;
	}
	if (!db->CommitTransaction()) {
		int err = db->GetLastError();
		db->RollbackTransaction();
		*outError = err;
		return 1;
	}

	ret = AcquireReceiveConnection(db, accountId, 507, NULL, NULL);
	if (ret != 0) {
		*outError = ret;
		return 1;
	}

	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (accountType == 0) {
		ret = DeleteImapMessage(db, accountId, folderId, messageId, messageUid, folderPath);
	} else if (accountType == 1) {
		ret = DeletePop3Message(db, accountId, folderId, messageId, messageUid);
	} else {
		*outError = static_cast<int>(0x80106A14u);
		return 2;
	}

	if (ret != 0) {
		*outError = ret;
		if (ret == static_cast<int>(0x80106A14u) || ret == static_cast<int>(0x80106A11u) ||
		    ret == static_cast<int>(0x80106A17u) || ret == static_cast<int>(0x80106A10u))
			return 1;
		return 2;
	}
	*outError = 0;
	return 0;
}

int TaskThread::UpdateMessagePartFolder(SqliteDatabase *db, int accountId, int destFolderId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessagePartFolder(1, 2));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":destFolderID", destFolderId);
	stmt->BindInt(":StatusFlag", 0);
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":MessageID", messageId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int TaskThread::UpdateMessageFolderAndFlag(SqliteDatabase *db, int destFolderId, int messageId,
					   StringBase *messageUid, int flag)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlUpdateMessageFolderUidFlagStatus);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":destFolderID", destFolderId);
	stmt->BindText(":MessageUID", messageUid->GetString());
	stmt->BindInt(":Flag", flag);
	stmt->BindInt(":StatusFlag", 0);
	stmt->BindInt(":MessageID", messageId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int TaskThread::LoadFolder(SqliteDatabase *db, int accountId, int folderId, EmailFolder *folder)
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
		IbisAutoPtr<IbisInteger> fldId(rs->GetInt(0, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> fldUid(rs->GetString(1, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> fldName(rs->GetString(2, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> parentId(rs->GetInt(3, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<StringBase> fldPath(rs->GetString(4, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> displayFlag(rs->GetInt(6, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }
		IbisAutoPtr<IbisInteger> flag(rs->GetInt(7, &ret));
		if (ret != 0) { stmt->Close(); db->Unlock(); return ret; }

		folder->accountId = accountId;
		folder->folderId = fldId->value;
		folder->SetFolderUid(fldUid->GetString(), fldUid->GetLength());
		folder->SetFolderName(fldName->GetString(), fldName->GetLength());
		folder->parentId = parentId->value;
		folder->SetFolderPath(fldPath->GetString(), fldPath->GetLength());
		folder->unreadCount = unreadCount->value;
		folder->unreadCountDisplayFlag = displayFlag->value;
		folder->flags = flag->value;
	} else {
		ret = static_cast<int>(0x80106A92u);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int TaskThread::RevertFailedTask(SqliteDatabase *db, const TaskRecord *task, EventListener *, int eventId)
{
	int accountId = task->accountId;
	int messageId = IbisInteger::ParseInt(task->params[6]->GetString(), -1);
	IbisAutoPtr<StringBase> messageUid(new StringBase(task->params[7]->GetString(), -1));
	int origFolderId = IbisInteger::ParseInt(task->params[0]->GetString(), -1);
	int origFlag = IbisInteger::ParseInt(task->params[8]->GetString(), -1);
	int origSeen = origFlag & 1;

	IbisAutoPtr<TaskRecord> existingTask(new TaskRecord());
	if (GetTask(db, messageId, existingTask.Get(), true) < 0)
		return 0;

	EmailMessage *msg = new EmailMessage();
	int ret = LoadMessage(db, messageId, msg, NULL);
	if (ret != static_cast<int>(0x80106A95u) && ret < 0) {
		if (msg)
			delete msg;
		return ret;
	}
	if (ret == static_cast<int>(0x80106A95u) || msg->receiveStatus == -3) {
		if (existingTask->taskId > 0 && existingTask->type == 4)
			InsertTask(db, existingTask.Get());
		if (msg)
			delete msg;
		return 0;
	}

	IbisAutoPtr<EmailFolder> folder(new EmailFolder());
	ret = LoadFolder(db, accountId, origFolderId, folder.Get());
	if (ret != static_cast<int>(0x80106A92u) && ret < 0) {
		if (msg)
			delete msg;
		return ret;
	}
	if (ret == static_cast<int>(0x80106A92u)) {
		if (msg)
			delete msg;
		return static_cast<int>(0x80106A92u);
	}

	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		EventResultBase *result = new EventResultBase(m_sequenceId, eventId, 0, 0, NULL,
							      TASK_THREAD_FILE, 2243);
		RemoveMessageStatus(accountId, msg->folderId, messageId, NULL, 0, result);
	}

	if (msg->folderId != origFolderId) {
		ret = UpdateMessageFolderAndFlag(db, origFolderId, messageId, messageUid.Get(), origFlag);
		if (ret < 0) {
			if (msg)
				delete msg;
			return ret;
		}
		ret = UpdateMessagePartFolder(db, accountId, origFolderId, messageId);
		if (ret < 0) {
			if (msg)
				delete msg;
			return ret;
		}
	}

	int curSeen = msg->flags & 1;
	if (curSeen == 0 && origSeen == 0) {
		ret = MoveFolderUnreadCount(db, accountId, msg->folderId, origFolderId);
	} else if (curSeen != 0 && origSeen == 0) {
		ret = MoveFolderUnreadCount(db, accountId, -6, origFolderId);
	} else if (curSeen == 0 && origSeen == 1) {
		ret = MoveFolderUnreadCount(db, accountId, msg->folderId, -6);
	}
	if (ret < 0) {
		if (msg)
			delete msg;
		return ret;
	}

	if ((curSeen != 0 && origSeen == 0) || (curSeen == 0 && origSeen == 1)) {
		ret = UpdateAccountUnreadCount(db, accountId, origSeen != 0);
		if (ret != 0) {
			if (msg)
				delete msg;
			return ret;
		}
	}

	IbisAutoPtr<EmailMessageStatus> status(new EmailMessageStatus());
	EmailMessage *updatedMsg = new EmailMessage();
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		ret = GetMessageStatus(db, messageId, g_env.m_worker->m_listSortType, status.Get(), updatedMsg);
		if (ret != static_cast<int>(0x80106A95u) && ret != 0) {
			if (updatedMsg)
				delete updatedMsg;
			if (msg)
				delete msg;
			return ret;
		}
		if (ret != static_cast<int>(0x80106A95u)) {
			EventResultBase *result = new EventResultBase(m_sequenceId, eventId, 0, 0, NULL,
								      TASK_THREAD_FILE, 2303);
			EmailMessage *transferMsg = updatedMsg;
			updatedMsg = NULL;
			InsertMessageStatus(status.Release(), transferMsg, NULL, 0, result, false);
		}
	}
	if (updatedMsg)
		delete updatedMsg;
	if (msg)
		delete msg;
	return 0;
}

int TaskThread::ExecuteAppendMoveTask(SqliteDatabase *db, const TaskRecord *task, int *outError)
{
	int ret = AcquireReceiveConnection(db, task->accountId, 1277, NULL, NULL);
	if (ret != 0) {
		*outError = ret;
		return 1;
	}
	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	if (!db->BeginTransaction())
		return db->GetLastError();

	IbisAutoPtr<StringBase> appendUid(new StringBase());
	ret = AppendMessageToImap(db, task, 1277, appendUid.Get(), outError);
	if (ret != 0) {
		db->RollbackTransaction();
		return ret;
	}
	ret = ApplyRemoteUpdate(db, g_env.m_receiveManager, task, appendUid.Get(), 1276);
	if (ret < 0) {
		db->RollbackTransaction();
		*outError = ret;
		return 2;
	}
	if (!db->CommitTransaction()) {
		*outError = db->GetLastError();
		db->RollbackTransaction();
		return 2;
	}
	*outError = 0;
	return 0;
}

int TaskThread::ExecuteDeleteMovedTask(SqliteDatabase *db, const TaskRecord *task, int *outError)
{
	int accountId = task->accountId;
	StringBase *messageUid = task->params[7];
	StringBase *folderPath = task->params[1];
	int err = 0;
	int ret = AcquireReceiveConnection(db, accountId, 1277, NULL, NULL);
	if (ret != 0) {
		*outError = ret;
		return 1;
	}

	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	MailReceiveManager *receiveManager = g_env.m_receiveManager;
	IbisAutoPtr<ImapSelectResult> selectResult(
		receiveManager->SelectImapFolder(accountId, folderPath->GetString(), &err));
	if (err != 0) {
		*outError = err;
		return 1;
	}
	if (selectResult.Get() == NULL)
		return 1;

	err = receiveManager->ImapUidStore(accountId, folderPath->GetString(), messageUid->GetString(), 2, outError);
	if (err != 0)
		return 1;
	if (!receiveManager->CloseImapMailbox(accountId, outError))
		return 1;
	return 0;
}

int TaskThread::ExecuteFlagTask(SqliteDatabase *db, const TaskRecord *task, int *outError)
{
	int err = 0;
	int ret = AcquireReceiveConnection(db, task->accountId, 1302, NULL, NULL);
	if (ret != 0) {
		*outError = ret;
		return 1;
	}

	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	MailReceiveManager *receiveManager = g_env.m_receiveManager;
	IbisAutoPtr<ImapStatusResult> status(
		receiveManager->GetImapFolderStatus(task->accountId, task->params[1]->GetString(),
						    "UIDVALIDITY", outError));
	if (*outError == static_cast<int>(0x80106AABu))
		return 2;
	if (*outError != 0)
		return 1;
	if (status.Get() == NULL)
		return 1;
	if (status->uidValidity == NULL) {
		*outError = static_cast<int>(0x80106AABu);
		return 2;
	}
	if (email_strcasecmp(status->uidValidity->GetString(), task->params[2]->GetString()) != 0) {
		*outError = static_cast<int>(0x80106AACu);
		return 2;
	}

	IbisAutoPtr<ImapSelectResult> selectResult(
		receiveManager->SelectImapFolder(task->accountId, task->params[1]->GetString(), &err));
	if (err != 0) {
		*outError = err;
		if (err == static_cast<int>(0x80106A14u) || err == static_cast<int>(0x80106A11u) ||
		    err == static_cast<int>(0x80106A17u))
			return 1;
		return 2;
	}
	if (selectResult.Get() == NULL) {
		*outError = static_cast<int>(0x80106A92u);
		return 2;
	}

	int flags = IbisInteger::ParseInt(task->params[9]->GetString(), -1);
	err = receiveManager->ImapUidStore(task->accountId, task->params[1]->GetString(),
					   task->params[7]->GetString(), flags & 1, outError);
	if (err != 0) {
		*outError = err;
		if (err == static_cast<int>(0x80106A14u) || err == static_cast<int>(0x80106A11u) ||
		    err == static_cast<int>(0x80106A17u))
			return 1;
		return 2;
	}

	int answeredOp = (flags & 2) ? 4 : 3;
	err = receiveManager->ImapUidStore(task->accountId, task->params[1]->GetString(),
					   task->params[7]->GetString(), answeredOp, outError);
	if (err != 0) {
		*outError = err;
		if (err == static_cast<int>(0x80106A14u) || err == static_cast<int>(0x80106A11u) ||
		    err == static_cast<int>(0x80106A17u))
			return 1;
		return 2;
	}
	*outError = 0;
	return 0;
}

int TaskThread::ApplyImapCopyResult(SqliteDatabase *db, MailReceiveManager *receiveManager,
				    const TaskRecord *task,
				    IbisHashtable<IbisInteger, IbisInteger> *uidMap, int eventId)
{
	int destUid = -1;
	if (uidMap != NULL && uidMap->GetCount() > 0) {
		IbisHashtable<IbisInteger, IbisInteger>::Entry *entry = uidMap->FindFirstEntry();
		destUid = entry->value->value;
	}
	IbisAutoPtr<StringBase> destUidStr(StringBase::ValueOf(destUid));
	return ApplyRemoteUpdate(db, receiveManager, task, destUidStr.Get(), eventId);
}

int TaskThread::ExecuteMoveTask(SqliteDatabase *db, const TaskRecord *task, int *outError)
{
	int err = 0;
	int ret = AcquireReceiveConnection(db, task->accountId, 1277, NULL, NULL);
	if (ret != 0) {
		*outError = ret;
		return 1;
	}

	IbisScopedLock lock(g_env.m_receiveProtocolMutex);
	MailReceiveManager *receiveManager = g_env.m_receiveManager;
	IbisAutoPtr<ImapStatusResult> status(
		receiveManager->GetImapFolderStatus(task->accountId, task->params[1]->GetString(),
						    "UIDVALIDITY", outError));
	if (*outError == static_cast<int>(0x80106AABu))
		return 2;
	if (*outError != 0)
		return 1;
	if (status.Get() == NULL)
		return 1;
	if (status->uidValidity == NULL) {
		*outError = static_cast<int>(0x80106AABu);
		return 2;
	}
	if (email_strcasecmp(status->uidValidity->GetString(), task->params[2]->GetString()) != 0) {
		*outError = static_cast<int>(0x80106AACu);
		return 2;
	}

	IbisAutoPtr<ImapSelectResult> selectResult(
		receiveManager->SelectImapFolder(task->accountId, task->params[1]->GetString(), &err));
	if (err != 0) {
		*outError = err;
		return 2;
	}
	if (selectResult.Get() == NULL) {
		*outError = static_cast<int>(0x80106A92u);
		return 2;
	}

	int origFlag = IbisInteger::ParseInt(task->params[8]->GetString(), -1);
	int newFlag = IbisInteger::ParseInt(task->params[9]->GetString(), -1);
	if (((newFlag ^ origFlag) & 1) != 0) {
		err = receiveManager->ImapUidStore(task->accountId, task->params[1]->GetString(),
						   task->params[7]->GetString(), newFlag & 1, outError);
		if (err != 0) {
			*outError = err;
			if (err == static_cast<int>(0x80106A14u) || err == static_cast<int>(0x80106A11u) ||
			    err == static_cast<int>(0x80106A17u))
				return 1;
			return 2;
		}
	}

	IbisAutoPtr<IbisHashtable<IbisInteger, IbisInteger> > uidMap;
	err = receiveManager->ImapUidCopy(task->accountId, task->params[1]->GetString(),
					  task->params[7]->GetString(), task->params[4]->GetString(),
					  uidMap.GetAddress());
	if (err != 0) {
		*outError = err;
		return 2;
	}

	err = receiveManager->ImapUidStore(task->accountId, task->params[1]->GetString(),
					   task->params[7]->GetString(), 2, outError);
	if (err != 0) {
		*outError = err;
		return 2;
	}

	if (!receiveManager->CloseImapMailbox(task->accountId, outError))
		return 2;

	if (!db->BeginTransaction())
		return db->GetLastError();

	err = ApplyImapCopyResult(db, receiveManager, task, uidMap.Get(), 1276);
	if (err < 0) {
		db->RollbackTransaction();
		*outError = err;
		return 2;
	}
	if (!db->CommitTransaction()) {
		err = db->GetLastError();
		db->RollbackTransaction();
		return 2;
	}
	return 0;
}

bool TaskThread::IsAccountActive(SqliteDatabase *db, int accountId, int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectActiveAccount());
	if (ret < 0) {
		db->Unlock();
		*outError = ret;
		return false;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		*outError = ret;
		return false;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		*outError = static_cast<int>(0x80106A04u);
		return true;
	}
	bool active = false;
	if (rs->Next(&ret))
		active = true;
	*outError = (ret != 0) ? ret : 0;
	stmt->Close();
	db->Unlock();
	return active;
}

void TaskThread::Run()
{
	while (!m_isFinished) {
		m_worker->PushResult(new EventResultBase(m_sequenceId, 1500));

		SqliteDatabaseRef db;
		if (db.operator->() == NULL) {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1507,
								 SqliteDatabase::GetInitializeError(),
								 0, NULL, TASK_THREAD_FILE, 52));
			break;
		}
		if (!db.Get()->BeginTransaction()) {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1507,
								 db.Get()->GetLastError(),
								 0, NULL, TASK_THREAD_FILE, 60));
			break;
		}

		IbisAutoPtr<TaskRecord> task(new TaskRecord());
		int err = GetTask(db.operator->(), -1, task.Get(), true);
		if (err < 0) {
			db.Get()->RollbackTransaction();
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1507, err, 0, NULL,
								 TASK_THREAD_FILE, 74));
			break;
		}
		if (!db.Get()->CommitTransaction()) {
			err = db.Get()->GetLastError();
			db.Get()->RollbackTransaction();
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1507, err, 0, NULL,
								 TASK_THREAD_FILE, 84));
			break;
		}
		if (task->taskId <= 0) {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1507, err, 0, NULL,
								 TASK_THREAD_FILE, 92));
			break;
		}

		bool active = IsAccountActive(db.operator->(), task->accountId, &err);
		if (err < 0) {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1507, err, 0, NULL,
								 TASK_THREAD_FILE, 104));
			break;
		}
		if (!active) {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1507,
								 static_cast<int>(0x80106A91u),
								 0, NULL, TASK_THREAD_FILE, 112));
			break;
		}

		switch (task->type) {
		case 0: {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1505));
			int status = ExecuteFlagTask(db.operator->(), task.Get(), &err);
			int savedErr = err;
			if (err >= 0) {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1506));
			} else {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1506, err, 0, NULL,
									 TASK_THREAD_FILE, 187));
				if (db.Get()->BeginTransaction()) {
					if (status == 2) {
						err = RevertFailedTask(db.operator->(), task.Get(),
								       g_env.m_worker, 1301);
					} else {
						err = RequeueTask(db.operator->(), task.Get());
					}
					if (err < 0) {
						db.Get()->RollbackTransaction();
					} else if (!db.Get()->CommitTransaction()) {
						err = db.Get()->GetLastError();
						db.Get()->RollbackTransaction();
					} else {
						err = savedErr;
					}
				} else {
					err = db.Get()->GetLastError();
				}
			}
			break;
		}
		case 1: {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1501));
			int status = ExecuteMoveTask(db.operator->(), task.Get(), &err);
			int savedErr = err;
			if (err >= 0) {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1502));
			} else {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1502, err, 0, NULL,
									 TASK_THREAD_FILE, 137));
				if (db.Get()->BeginTransaction()) {
					if (status == 2) {
						err = RevertFailedTask(db.operator->(), task.Get(),
								       g_env.m_worker, 1276);
					} else {
						err = RequeueTask(db.operator->(), task.Get());
					}
					if (err < 0) {
						db.Get()->RollbackTransaction();
					} else if (!db.Get()->CommitTransaction()) {
						err = db.Get()->GetLastError();
						db.Get()->RollbackTransaction();
					} else {
						err = savedErr;
					}
				} else {
					err = db.Get()->GetLastError();
				}
			}
			break;
		}
		case 2: {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1501));
			int status = ExecuteDeleteMovedTask(db.operator->(), task.Get(), &err);
			int savedErr = err;
			if (err >= 0) {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1502));
			} else {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1502, err, 0, NULL,
									 TASK_THREAD_FILE, 238));
				if (db.Get()->BeginTransaction()) {
					if (status == 2) {
						err = RevertFailedTask(db.operator->(), task.Get(),
								       g_env.m_worker, 1276);
					} else {
						err = RequeueTask(db.operator->(), task.Get());
					}
					if (err < 0) {
						db.Get()->RollbackTransaction();
					} else if (!db.Get()->CommitTransaction()) {
						err = db.Get()->GetLastError();
						db.Get()->RollbackTransaction();
					} else {
						err = savedErr;
					}
				} else {
					err = db.Get()->GetLastError();
				}
			}
			break;
		}
		case 3: {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1501));
			int status = ExecuteAppendMoveTask(db.operator->(), task.Get(), &err);
			int savedErr = err;
			if (err >= 0) {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1502));
			} else {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1502, err, 0, NULL,
									 TASK_THREAD_FILE, 289));
				if (db.Get()->BeginTransaction()) {
					if (status == 2) {
						err = RevertFailedTask(db.operator->(), task.Get(),
								       g_env.m_worker, 1276);
					} else {
						err = RequeueTask(db.operator->(), task.Get());
					}
					if (err < 0) {
						db.Get()->RollbackTransaction();
					} else if (!db.Get()->CommitTransaction()) {
						err = db.Get()->GetLastError();
						db.Get()->RollbackTransaction();
					} else {
						err = savedErr;
					}
				} else {
					err = db.Get()->GetLastError();
				}
			}
			break;
		}
		case 4: {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1503));
			int status = ExecuteDeleteTask(db.operator->(), task.Get(), &err);
			int savedErr = err;
			if (err >= 0) {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1504));
			} else {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1504, err, 0, NULL,
									 TASK_THREAD_FILE, 338));
				if (db.Get()->BeginTransaction()) {
					if (status != 2) {
						err = RequeueTask(db.operator->(), task.Get());
					}
					if (err < 0) {
						db.Get()->RollbackTransaction();
					} else if (!db.Get()->CommitTransaction()) {
						err = db.Get()->GetLastError();
						db.Get()->RollbackTransaction();
					} else {
						err = savedErr;
					}
				} else {
					err = db.Get()->GetLastError();
				}
			}
			break;
		}
		case 5: {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1508));
			int status = ExecuteAppendDraftTask(db.operator->(), task.Get(), &err);
			int savedErr = err;
			if (err >= 0) {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1509));
			} else {
				m_worker->PushResult(new EventResultBase(m_sequenceId, 1509, err, 0, NULL,
									 TASK_THREAD_FILE, 378));
				if (db.Get()->BeginTransaction()) {
					if (status != 2) {
						err = RequeueTask(db.operator->(), task.Get());
					}
					if (err < 0) {
						db.Get()->RollbackTransaction();
					} else if (!db.Get()->CommitTransaction()) {
						err = db.Get()->GetLastError();
						db.Get()->RollbackTransaction();
					} else {
						err = savedErr;
					}
				} else {
					err = db.Get()->GetLastError();
				}
			}
			break;
		}
		default:
			break;
		}

		ReleaseReceiveConnection();
		if (err < 0) {
			m_worker->PushResult(new EventResultBase(m_sequenceId, 1507, err, 0, NULL,
								 TASK_THREAD_FILE, 415));
			break;
		}
		m_worker->PushResult(new EventResultBase(m_sequenceId, 1507));
	}
}
