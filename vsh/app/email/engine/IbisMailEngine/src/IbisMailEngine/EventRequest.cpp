#include "EventRequest.h"
#include "EmailConsoleInfo.h"
#include "EventResultBase.h"
#include "WorkerThread.h"
#include "TaskThread.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Mutex.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Date.h"
#include "../Utility/DeviceSpace.h"
#include "../Utility/File.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <ces/libces_ucs.h>
#include <libkernel/libkernel.h>
#include <stddef.h>

EventRequest::EventRequest(int sequenceId, int startEventId, int eventId)
{
	m_eventRequest = this;
	m_sequenceId = sequenceId;
	m_startEventId = startEventId;
	m_eventId = eventId;
	m_aborted = false;
	m_canceled = false;
	m_mutex = NULL;
	m_active = true;
	m_consoleInfo = NULL;
}

EventRequest::~EventRequest()
{
}

int EventRequest::GetSequenceId() const
{
	return m_sequenceId;
}

int EventRequest::GetStartEventId() const
{
	return m_startEventId;
}

int EventRequest::GetEventId() const
{
	return m_eventId;
}

void EventRequest::Cancel()
{
	m_canceled = true;
	OnCancel();
}

bool EventRequest::IsCanceled(bool ignoreLock)
{
	IbisScopedLock lock(m_mutex);
	if (!ignoreLock && g_env.m_receiveLocked)
		return false;
	return m_canceled || m_aborted;
}

void EventRequest::Abort()
{
	m_aborted = true;
}

bool EventRequest::IsAborted()
{
	IbisScopedLock lock(m_mutex);
	return m_aborted;
}

bool EventRequest::HasConsoleInfo() const
{
	return m_consoleInfo != NULL && m_consoleInfo->pending;
}

void EventRequest::AddConsoleCounter(int count)
{
	if (m_consoleInfo == NULL)
		m_consoleInfo = new EmailConsoleInfo();
	m_consoleInfo->pending = true;
	m_consoleInfo->AddCounter(count);
}

void EventRequest::AddConsoleMessageCounters(int first, int second, int third)
{
	if (m_consoleInfo == NULL)
		m_consoleInfo = new EmailConsoleInfo();
	m_consoleInfo->pending = true;
	m_consoleInfo->AddMessageCounters(first, second, third);
}

void EventRequest::SetConsoleAutoFetch(int setting)
{
	if (m_consoleInfo == NULL)
		m_consoleInfo = new EmailConsoleInfo();
	m_consoleInfo->pending = true;
	m_consoleInfo->SetAutoFetch(setting);
}

int EventRequest::DeleteMessageData(SqliteDatabase *db, int accountId, int folderId, int messageId)
{
	int ret = DeleteMessagePartFiles(db, accountId, folderId, messageId);
	if (ret != 0)
		return ret;
	ret = DeleteMessagePart(db, accountId, folderId, messageId);
	if (ret != 0)
		return ret;
	return DeleteMessage(db, accountId, folderId, messageId);
}

int EventRequest::DeleteMessageRecord(SqliteDatabase *db, int accountId, int folderId, int messageId,
				      EventListener *listener, int eventId, EventResultBase *result)
{
	int ret = 0;
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		if (m_active && listener) {
			ret = RemoveMessageStatus(accountId, folderId, messageId, listener, eventId, result);
			if (ret != 0)
				return ret;
		}
	}
	bool isImap = IsImapAccount(db, accountId, &ret);
	if (ret != 0)
		return ret;
	if (!isImap) {
		ret = DeleteReceivedUid(db, accountId, folderId, messageId);
		if (ret != 0)
			return ret;
		ret = DecrementPop3UnreadCount(db, accountId, folderId, messageId);
		if (ret != 0)
			return ret;
	}
	ret = DeleteMessageData(db, accountId, folderId, messageId);
	if (ret != 0)
		return ret;
	return 0;
}

int EventRequest::DeleteMessageRecords(SqliteDatabase *db, int accountId, int folderId,
				       StringBase *messageIds, EventListener *listener,
				       int eventId, EventResultBase *result)
{
	int ret = 0;
	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		if (m_active && listener != NULL) {
			ret = RemoveMessageStatuses(accountId, folderId, messageIds, listener,
						    eventId, result);
			if (ret != 0)
				return ret;
		}
	}
	ret = DeleteMessagePartFiles(db, accountId, folderId, messageIds);
	if (ret != 0)
		return ret;
	ret = 0;
	ret = DeleteMessagePart(db, accountId, folderId, messageIds);
	if (ret != 0)
		return ret;
	ret = 0;
	ret = DeleteMessage(db, accountId, folderId, messageIds);
	if (ret != 0)
		return ret;
	ret = 0;
	bool isImap = IsImapAccount(db, accountId, &ret);
	if (ret != 0)
		return ret;
	if (!isImap)
		return DeleteReceivedUid(db, accountId, folderId, messageIds);
	return 0;
}

int EventRequest::ResetMessageListDownloadedFlag(SqliteDatabase *db, int accountId, int folderId, int messageId)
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
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int EventRequest::ResetMessageListDownloadedFlag(SqliteDatabase *db, int accountId, int folderId,
						 StringBase *messageIds)
{
	db->Lock();
	IbisAutoPtr<StringBase> sql;
	{
		IbisAutoPtr<StringBase> tmpl(new StringBase(SqlQuery::UpdateMessageListDownloadedFlag(4), -1));
		sql.Reset(tmpl->Replace(":MessageID", messageIds->GetString()));
	}
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql->GetString());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":DownloadedFlag", -3);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count == 0)
		return static_cast<int>(0x80106A95u);
	if (count < 0)
		return count;
	return 0;
}

int EventRequest::ResetMessagePartDownloadedFlag(SqliteDatabase *db, int accountId, int folderId, int messageId)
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
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count < 0)
		return count;
	return 0;
}

int EventRequest::ResetMessagePartDownloadedFlag(SqliteDatabase *db, int accountId, int folderId,
						 StringBase *messageIds)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessagePartDownloadedFlag(4));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindText(":MessageID", messageIds->GetString());
	stmt->BindInt(":DownloadedFlag", -3);
	int count = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (count == 0)
		return static_cast<int>(0x80106A95u);
	if (count < 0)
		return count;
	return 0;
}

int EventRequest::GetOverflowPopMessage(SqliteDatabase *db, int accountId, int excludeMessageId,
					int *outFolderId, int *outMessageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectOverflowPopMessage());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":ExcludeMessageID", excludeMessageId);
	int maxCount = g_env.m_maxMessageCount;
	if (excludeMessageId > 0)
		maxCount++;
	stmt->BindInt(":MaxMessageCount", maxCount);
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
		*outFolderId = folderId->value;
		*outMessageId = messageId->value;
	} else {
		ret = 0x80106A95;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int EventRequest::DeleteOverflowPopMessages(int accountId, int excludeMessageId, bool *outDeleted,
					    EventListener *listener, int eventId, EventResultBase *result,
					    bool repeat, SqliteDatabase *db)
{
	if (!g_env.m_workDirSet)
		return 0x80106A83;
	IbisAutoPtr<StringBase> path(new StringBase(g_env.m_workDir));
	path->Append("message/", -1);
	IbisAutoPtr<IbisFile> dir(new IbisFile(path->GetString(), false));
	if (!dir->Exists())
		return 0x80106A92;
	int ret = 0;
	bool deleted = false;
	*outDeleted = false;
	while (repeat || !deleted) {
		if (!db->BeginTransaction())
			return db->GetLastError();
		int folderId = -6;
		int messageId = -1;
		int err = GetOverflowPopMessage(db, accountId, excludeMessageId, &folderId, &messageId);
		if (err != 0 && err != (int)0x80106A95) {
			db->RollbackTransaction();
			return err;
		}
		if (err == (int)0x80106A95) {
			db->RollbackTransaction();
			return ret;
		}
		err = ResetMessagePartDownloadedFlag(db, accountId, folderId, messageId);
		if (err == 0)
			err = ResetMessageListDownloadedFlag(db, accountId, folderId, messageId);
		if (err != 0) {
			db->RollbackTransaction();
			return err;
		}
		if (!db->CommitTransaction()) {
			err = db->GetLastError();
			db->RollbackTransaction();
			return err;
		}
		if (!db->BeginTransaction())
			return db->GetLastError();
		err = DeleteMessageRecord(db, accountId, folderId, messageId, listener, eventId, result);
		if (err != 0) {
			db->RollbackTransaction();
			return err;
		}
		if (!db->CommitTransaction()) {
			err = db->GetLastError();
			db->RollbackTransaction();
			return err;
		}
		deleted = true;
		*outDeleted = true;
	}
	return ret;
}

int EventRequest::DeletePopOverflowMessages(int accountType, int accountId,
					    EventListener *listener, int eventId,
					    EventResultBase *result, SqliteDatabase *db)
{
	if (accountType == 1) {
		bool deleted = false;
		return DeleteOverflowPopMessages(accountId, -1, &deleted, listener, eventId, result, true,
						 db);
	}
	return 0;
}

int EventRequest::DeleteOverflowPopAccounts(int accountId, int excludeMessageId, bool *outDeleted,
					    EventListener *listener, int eventId,
					    EventResultBase *result, SqliteDatabase *db)
{
	IbisAutoPtr<IbisPointerVector<IbisInteger> > accountIds(new IbisPointerVector<IbisInteger>());
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), g_sqlSelectPopAccounts);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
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
		IbisInteger *id = rs->GetInt(0, &ret);
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			if (id != NULL)
				delete id;
			return ret;
		}
		accountIds->Add(id);
	}
	stmt->Close();
	db->Unlock();

	if (accountIds->GetCount() <= 0) {
		*outDeleted = false;
		return 0;
	}

	for (int i = 0; i < accountIds->GetCount(); ++i) {
		(void)accountIds->GetAt(i);
		ret = DeleteOverflowPopMessages(accountId, excludeMessageId, outDeleted,
						listener, eventId, result, false, db);
		if (ret < 0)
			return ret;
		if (*outDeleted)
			break;
	}
	return 0;
}

int EventRequest::SelectOldestMessageForEviction(SqliteDatabase *db, int *outAccountId,
						 int *outFolderId, int *outMessageId,
						 StringBase *outSentDate, int mode)
{
	const char *sql = NULL;
	switch (mode) {
	case 1:
		sql = SqlQuery::SelectOldestTrashMessage(true);
		break;
	case 2:
		sql = SqlQuery::SelectOldestCustomFolderMessage();
		break;
	case 3:
		sql = SqlQuery::SelectOldestSentFolderMessage();
		break;
	case 4:
		sql = SqlQuery::SelectOldestDraftFolderMessage();
		break;
	case 5:
		sql = SqlQuery::SelectOldestInboxOrPopMessage();
		break;
	case 6:
		sql = SqlQuery::SelectOldestTrashMessage(false);
		break;
	default:
		return static_cast<int>(0x80106A03u);
	}

	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), sql);
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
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
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		IbisAutoPtr<IbisInteger> accountId(rs->GetInt(0, &ret));
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(1, &ret));
		IbisAutoPtr<IbisInteger> messageId(rs->GetInt(2, &ret));
		IbisAutoPtr<StringBase> sentDate(rs->GetString(3, &ret));
		*outAccountId = accountId->value;
		*outFolderId = folderId->value;
		*outMessageId = messageId->value;
		outSentDate->Append(sentDate->GetString(), -1);
	} else {
		ret = static_cast<int>(0x80106A95u);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int EventRequest::EvictOldestMessage(SqliteDatabase *db, IbisFile *messageDir, int mode,
				     bool *outDeleted, bool *outReachedCurrent,
				     int curAccountId, int curFolderId, int curMessageId,
				     const char *curSentDate, EventListener *listener,
				     int eventId, EventResultBase *result)
{
	(void)messageDir;
	*outDeleted = false;
	*outReachedCurrent = false;
	if (!db->BeginTransaction())
		return db->GetLastError();

	int accountId = 0;
	int folderId = -6;
	int messageId = -1;
	IbisAutoPtr<StringBase> sentDate(new StringBase());
	int ret = SelectOldestMessageForEviction(db, &accountId, &folderId, &messageId,
						 sentDate.Get(), mode);
	if (ret < 0) {
		db->RollbackTransaction();
		*outDeleted = false;
		*outReachedCurrent = false;
		return ret;
	}
	if (curMessageId == messageId) {
		db->RollbackTransaction();
		*outDeleted = false;
		*outReachedCurrent = true;
		return 0;
	}
	if (accountId == curAccountId && folderId == curFolderId &&
	    sentDate.Get() != NULL && sentDate->GetLength() > 0) {
		if (curSentDate == NULL || email_strlen(curSentDate) == 0 ||
		    email_strcmp(sentDate->GetString(), curSentDate) >= 0) {
			db->RollbackTransaction();
			*outDeleted = false;
			*outReachedCurrent = true;
			return 0;
		}
	}

	ret = ResetMessagePartDownloadedFlag(db, accountId, folderId, messageId);
	if (ret == 0)
		ret = ResetMessageListDownloadedFlag(db, accountId, folderId, messageId);
	if (ret != 0) {
		db->RollbackTransaction();
		return ret;
	}
	if (!db->CommitTransaction()) {
		int err = db->GetLastError();
		db->RollbackTransaction();
		return err;
	}

	if (!db->BeginTransaction())
		return db->GetLastError();
	ret = DeleteMessageRecord(db, accountId, folderId, messageId, listener, eventId, result);
	if (ret != 0) {
		db->RollbackTransaction();
		return ret;
	}
	if (!db->CommitTransaction()) {
		int err = db->GetLastError();
		db->RollbackTransaction();
		return err;
	}
	*outDeleted = true;
	*outReachedCurrent = false;
	return 0;
}

int EventRequest::FreeDiskSpaceForReceive(bool *outReachedCurrent, int curAccountId,
					  int curFolderId, int curMessageId,
					  const char *curSentDate, EventListener *listener,
					  int eventId, EventResultBase *result,
					  SqliteDatabase *db)
{
	if (!g_env.m_workDirSet)
		return static_cast<int>(0x80106A83u);
	IbisAutoPtr<StringBase> path(new StringBase(g_env.m_workDir));
	path->Append("message/", -1);
	IbisAutoPtr<IbisFile> dir(new IbisFile(path->GetString(), false));
	if (!dir->Exists())
		return static_cast<int>(0x80106A92u);

	bool deleted = false;
	*outReachedCurrent = false;
	int ret = EvictOldestMessage(db, dir.Get(), 1, &deleted, outReachedCurrent,
				     curAccountId, curFolderId, curMessageId, curSentDate,
				     listener, eventId, result);
	if (ret != 0 && ret != static_cast<int>(0x80106A95u))
		return ret;
	if (deleted || *outReachedCurrent)
		return 0;

	ret = EvictOldestMessage(db, dir.Get(), 2, &deleted, outReachedCurrent,
				 curAccountId, curFolderId, curMessageId, curSentDate,
				 listener, eventId, result);
	if (ret != 0 && ret != static_cast<int>(0x80106A95u))
		return ret;
	if (deleted || *outReachedCurrent)
		return 0;

	ret = EvictOldestMessage(db, dir.Get(), 3, &deleted, outReachedCurrent,
				 curAccountId, curFolderId, curMessageId, curSentDate,
				 listener, eventId, result);
	if (ret != 0 && ret != static_cast<int>(0x80106A95u))
		return ret;
	if (deleted || *outReachedCurrent)
		return 0;

	ret = EvictOldestMessage(db, dir.Get(), 4, &deleted, outReachedCurrent,
				 curAccountId, curFolderId, curMessageId, curSentDate,
				 listener, eventId, result);
	if (ret != 0 && ret != static_cast<int>(0x80106A95u))
		return ret;
	if (deleted || *outReachedCurrent)
		return 0;

	ret = DeleteOverflowPopAccounts(curAccountId, curMessageId, &deleted,
					listener, eventId, result, db);
	if (ret != 0 && ret != static_cast<int>(0x80106A95u))
		return ret;
	if (deleted || *outReachedCurrent)
		return 0;

	ret = EvictOldestMessage(db, dir.Get(), 5, &deleted, outReachedCurrent,
				 curAccountId, curFolderId, curMessageId, curSentDate,
				 listener, eventId, result);
	if (ret != 0 && ret != static_cast<int>(0x80106A95u))
		return ret;
	if (deleted || *outReachedCurrent)
		return 0;

	ret = EvictOldestMessage(db, dir.Get(), 6, &deleted, outReachedCurrent,
				 curAccountId, curFolderId, curMessageId, curSentDate,
				 listener, eventId, result);
	if (ret != 0 && ret != static_cast<int>(0x80106A95u))
		return ret;
	if (deleted || *outReachedCurrent)
		return 0;

	return static_cast<int>(0x80106AB4u);
}

SceUInt64 EventRequest::GetDeviceFreeSpace()
{
	SceUInt64 maxSize = 0;
	SceUInt64 freeSize = 0;
	if (emailGetFreeSpace("ux0:", &maxSize, &freeSize) != 0 || freeSize > maxSize)
		return 0;
	return maxSize - freeSize;
}

StringBase *EventRequest::GetCurrentDateString()
{
	IbisDate *date = new IbisDate();
	StringBase *text = NULL;
	char buf[20];
	sceClibSnprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d", date->m_year,
			date->m_month, date->m_day, date->m_hour, date->m_minute, date->m_second);
	text = new StringBase(buf, -1);
	delete date;
	return text;
}

bool EventRequest::IsValidUtf8String(StringBase *str)
{
	if (str == NULL)
		return false;
	const char *text = str->GetString();
	int length = str->GetLength();
	uint32_t codeSize = 0;
	for (int pos = 0; pos < length; pos += codeSize) {
		if (sceCesUtf8CheckCode(reinterpret_cast<const uint8_t *>(text + pos), length - pos,
					&codeSize) != 0)
			return false;
	}
	return true;
}

bool EventRequest::IsPrintableAsciiString(StringBase *str)
{
	if (str == NULL)
		return false;
	const signed char *text = reinterpret_cast<const signed char *>(str->GetString());
	int length = str->GetLength();
	for (int pos = 0; length < 0 || pos < length; pos++, text++) {
		if (*text == 0)
			break;
		if (*text < 0x20)
			return false;
		if (*text > 0x7E)
			return false;
	}
	return true;
}

bool EventRequest::IsAccountRegistered(SqliteDatabase *db, StringBase *hostName, StringBase *userId,
				       int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectDecryptedUserId());
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return true;
	}
	stmt->BindText(":hostName", hostName->GetString());
	stmt->BindText(":userID", userId->GetString());
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		*outError = ret;
		return true;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		*outError = 0x80106A04;
		return true;
	}
	ret = 0;
	bool found = rs->Next(&ret);
	*outError = ret;
	stmt->Close();
	db->Unlock();
	return found;
}

bool EventRequest::IsActiveAccount(SqliteDatabase *db, int accountId, int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectActiveAccount());
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return true;
	}
	stmt->BindInt(":AccountID", accountId);
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		*outError = ret;
		return true;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		*outError = 0x80106A04;
		return true;
	}
	bool found = rs->Next(&ret);
	*outError = ret;
	stmt->Close();
	db->Unlock();
	return found;
}

bool EventRequest::IsEnabledAccount(SqliteDatabase *db, int accountId, int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectEnabledAccount());
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return true;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		*outError = ret;
		return true;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		*outError = 0x80106A04;
		return true;
	}
	bool found = rs->Next(&ret);
	*outError = ret;
	stmt->Close();
	db->Unlock();
	return found;
}

bool EventRequest::IsSmtpExists(SqliteDatabase *db, int smtpId, int *outError)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectSmtpExists());
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return true;
	}
	stmt->BindInt(":SmtpID", smtpId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		*outError = ret;
		return true;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		*outError = 0x80106A04;
		return true;
	}
	bool found = rs->Next(&ret);
	*outError = ret;
	stmt->Close();
	db->Unlock();
	return found;
}

int EventRequest::CheckFolderExists(SqliteDatabase *db, int accountId, int folderId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderIds(1));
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
	if (rs->Next(&ret))
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
	else
		ret = 0x80106A92;
	stmt->Close();
	db->Unlock();
	return ret;
}

int EventRequest::CheckMessageExists(SqliteDatabase *db, int accountId, int folderId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageIdExists());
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
	if (rs->Next(&ret))
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
	else
		ret = 0x80106A95;
	stmt->Close();
	db->Unlock();
	return ret;
}

int EventRequest::GetAccountIdList(SqliteDatabase *db, IbisPointerVector<IbisInteger> *accountIds)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountList(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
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
		IbisInteger *accountId = rs->GetInt(0, &ret);
		if (ret != 0) {
			delete accountId;
			break;
		}
		accountIds->Add(accountId);
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

int EventRequest::GetDeletedAccountIdList(SqliteDatabase *db, IbisPointerVector<IbisInteger> *accountIds)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectDeletedAccounts());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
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
		IbisInteger *accountId = rs->GetInt(0, &ret);
		if (ret != 0) {
			delete accountId;
			break;
		}
		accountIds->Add(accountId);
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

int EventRequest::GetMessageCount(SqliteDatabase *db, int accountId, int *outCount, bool deletedOnly)
{
	int count = 0;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = 0;
	if (deletedOnly) {
		ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageFoldersByDownloadedFlag());
		if (ret < 0) {
			db->Unlock();
			return db->GetLastError();
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":DownloadedFlag", -3);
	} else {
		ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageFoldersByAccount());
		if (ret < 0) {
			db->Unlock();
			return db->GetLastError();
		}
		stmt->BindInt(":AccountID", accountId);
	}
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret == 0) {
		if (rs.Get() != NULL) {
			while (rs->Next(&ret))
				++count;
			stmt->Close();
			db->Unlock();
			*outCount = count;
			return ret;
		}
		ret = 0x80106A04;
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int EventRequest::DeleteMessagesBeyondOffset(SqliteDatabase *db, int accountId, int folderId,
					     int offset)
{
	int ret;
	IbisPointerVector<IbisInteger> messageIds(false, true);
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessagesBeyondOffset());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":DownloadedFlag", -3);
	stmt->BindInt(":Offset", offset);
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
		IbisInteger *messageId = rs->GetInt(0, &ret);
		if (ret != 0) {
			delete messageId;
			break;
		}
		messageIds.Add(messageId);
	}
	stmt->Close();
	db->Unlock();
	for (int i = 0; i < messageIds.GetCount(); i++) {
		if (!g_env.m_worker->IsLoadingMessageId(messageIds.GetAt(i)->value)) {
			db->Lock();
			ret = DeleteMessageRecord(db, accountId, folderId, messageIds.GetAt(i)->value, NULL,
						  0, NULL);
			db->Unlock();
			if (ret != 0)
				return ret;
		}
	}
	return ret;
}

int EventRequest::UpdateConsoleAccountCounts(SqliteDatabase *db)
{
	int ret = 0;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountCountByTypeAndHost());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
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
	int pop3Count = 0;
	int yahooCount = 0;
	int gmailCount = 0;
	int imapCount = 0;
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> type(rs->GetInt(0, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> hostName(rs->GetString(1, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> count(rs->GetInt(2, &ret));
		if (ret != 0)
			break;
		int accountType = type->value;
		int accountCount = count->value;
		if (accountType == 1)
			pop3Count += accountCount;
		if (accountType == 0)
			imapCount += accountCount;
		if (hostName->IndexOf(".gmail.com", 0) >= 0)
			gmailCount += accountCount;
		if (hostName->IndexOf(".mail.yahoo.", 0) >= 0)
			yahooCount += accountCount;
	}
	if (m_consoleInfo == NULL)
		m_consoleInfo = new EmailConsoleInfo();
	m_consoleInfo->pending = true;
	m_consoleInfo->AddAccountCounts(pop3Count, imapCount, gmailCount, yahooCount);
	stmt->Close();
	db->Unlock();
	return ret;
}

int EventRequest::AcquireReceiveConnection(SqliteDatabase *db, int accountId, EventListener *listener,
					   SocketEventListener *socketListener)
{
	int ret = RequestBase::AcquireReceiveConnection(db, accountId, m_eventId, listener,
							socketListener);
	if (ret == 0)
		g_env.m_worker->GetTaskThread()->Start();
	return ret;
}

int EventRequest::MarkMessageListDeleted(SqliteDatabase *db, int accountId, int folderId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessageListDownloadedFlag(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":DownloadedFlag", -3);
	int updated = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (updated == 0)
		return 0x80106A95;
	if (updated < 0)
		return updated;
	return 0;
}

int EventRequest::MarkMessagePartDeleted(SqliteDatabase *db, int accountId, int folderId, int messageId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateMessagePartDownloadedFlag(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	stmt->BindInt(":MessageID", messageId);
	stmt->BindInt(":DownloadedFlag", -3);
	int updated = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (updated == 0)
		return 0x80106A95;
	if (updated < 0)
		return updated;
	return 0;
}
