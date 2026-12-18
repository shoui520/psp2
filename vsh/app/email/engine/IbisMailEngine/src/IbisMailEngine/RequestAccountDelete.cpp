#include "RequestAccountDelete.h"
#include "TaskThread.h"
#include "WorkerThread.h"
#include "../Protocol/MailReceiveManager.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestAccountDelete.cpp")

RequestAccountDelete::RequestAccountDelete(int sequenceId)
	: EventRequest(sequenceId, 300, 303)
{
	m_accountId = 0;
	m_worker = NULL;
}

void RequestAccountDelete::ClearParameter()
{
}

RequestAccountDelete::~RequestAccountDelete()
{
}

int RequestAccountDelete::DeleteAccountRecord(SqliteDatabase *db, int accountId)
{
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	db->Lock();
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectPrimarySmtpId());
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
		return 0x80106A04;
	}
	int smtpId = 0;
	if (rs->Next(&ret)) {
		ret = 0;
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		smtpId = id->value;
	}
	stmt->Close();
	db->Unlock();

	if (smtpId > 0) {
		if (!db->BeginTransaction())
			return db->GetLastError();
		ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteSmtp());
		if (ret < 0) {
			db->RollbackTransaction();
			return ret;
		}
		stmt->BindInt(":SmtpID", smtpId);
		ret = stmt->ExecuteUpdate();
		if (ret < 0) {
			stmt->Close();
			db->RollbackTransaction();
			return ret;
		}
		if (!db->CommitTransaction()) {
			ret = db->GetLastError();
			db->RollbackTransaction();
			return ret;
		}
	}

	if (!db->BeginTransaction())
		return db->GetLastError();
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteAccount());
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = stmt->ExecuteUpdate();
	if (ret < 0) {
		stmt->Close();
		db->RollbackTransaction();
		return ret;
	}
	stmt->Close();
	if (!db->CommitTransaction()) {
		ret = db->GetLastError();
		db->RollbackTransaction();
		return ret;
	}
	return 0;
}

int RequestAccountDelete::DeleteAccountFolders(SqliteDatabase *db, int accountId)
{
	if (!db->BeginTransaction())
		return db->GetLastError();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteFolder(0));
	if (ret < 0) {
		db->RollbackTransaction();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = stmt->ExecuteUpdate();
	if (ret < 0) {
		stmt->Close();
		db->RollbackTransaction();
		return ret;
	}
	stmt->Close();
	if (!db->CommitTransaction()) {
		ret = db->GetLastError();
		db->RollbackTransaction();
		return ret;
	}
	return 0;
}

int RequestAccountDelete::DeleteAccountMessages(EventListener *listener, SqliteDatabase *db, int accountId)
{
	IbisAutoPtr<IbisPointerVector<IbisHashtable<StringBase, IbisInteger> > > messages(
		new IbisPointerVector<IbisHashtable<StringBase, IbisInteger> >(false, true));
	int ret = 0;
	int progress = 0;
	do {
		messages->DeleteAll();
		IbisAutoPtr<SqlitePreparedStatement> stmt;
		db->Lock();
		ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageFoldersByDownloadedFlag());
		if (ret < 0) {
			db->Unlock();
			return ret;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":DownloadedFlag", -3);
		IbisAutoPtr<SqliteResultSet> rs;
		ret = 0;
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
			if (messages->GetCount() >= 100)
				break;
			ret = 0;
			IbisInteger *folderId = rs->GetInt(0, &ret);
			if (ret != 0) {
				stmt->Close();
				db->Unlock();
				return ret;
			}
			IbisInteger *messageId = rs->GetInt(1, &ret);
			if (ret != 0) {
				stmt->Close();
				db->Unlock();
				return ret;
			}
			IbisHashtable<StringBase, IbisInteger> *message = new IbisHashtable<StringBase, IbisInteger>();
			message->Put("folderID", folderId);
			message->Put("messageID", messageId);
			messages->Add(message);
		}
		stmt->Close();
		db->Unlock();

		for (int i = 0; i < messages->GetCount(); ++i) {
			if (!db->BeginTransaction())
				return db->GetLastError();
			int folderId = messages->GetAt(i)->Get("folderID")->value;
			int messageId = messages->GetAt(i)->Get("messageID")->value;
			ret = DeleteMessageRecord(db, accountId, folderId, messageId, NULL, 0, NULL);
			if (ret != 0) {
				db->RollbackTransaction();
				return ret;
			}
			if (!db->CommitTransaction()) {
				ret = db->GetLastError();
				db->RollbackTransaction();
				return ret;
			}
			++progress;
			if (listener)
				listener->OnSuccess(m_eventRequest, 302, new IbisInteger(progress));
		}
	} while (messages->GetCount() > 0);

	if (!db->BeginTransaction())
		return db->GetLastError();
	ret = DeleteReceivedUids(db, accountId);
	if (ret != 0) {
		db->RollbackTransaction();
		return ret;
	}
	if (!db->CommitTransaction()) {
		ret = db->GetLastError();
		db->RollbackTransaction();
		return ret;
	}
	return 0;
}

int RequestAccountDelete::ResetUndownloadedMessages(SqliteDatabase *db, int accountId)
{
	int ret = 0;
	for (;;) {
		if (!db->BeginTransaction())
			return db->GetLastError();
		IbisAutoPtr<IbisPointerVector<IbisInteger> > messageIds(new IbisPointerVector<IbisInteger>(false, true));
		IbisAutoPtr<SqlitePreparedStatement> stmt;
		ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectUndownloadedPartMessageIds());
		if (ret < 0) {
			db->RollbackTransaction();
			return ret;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":DownloadedFlag", -3);
		stmt->BindInt(":Limit", 100);
		IbisAutoPtr<SqliteResultSet> rs;
		ret = stmt->ExecuteQuery(rs.GetAddress());
		if (ret != 0) {
			stmt->Close();
			db->RollbackTransaction();
			return ret;
		}
		if (rs.Get() == NULL) {
			stmt->Close();
			db->RollbackTransaction();
			return 0x80106A04;
		}
		while (rs->Next(&ret)) {
			if (ret < 0) {
				stmt->Close();
				db->RollbackTransaction();
				return ret;
			}
			IbisInteger *messageId = rs->GetInt(0, &ret);
			if (ret < 0) {
				stmt->Close();
				db->RollbackTransaction();
				delete messageId;
				return ret;
			}
			messageIds->Add(messageId);
		}
		stmt->Close();

		if (messageIds->GetCount() <= 0) {
			IbisAutoPtr<SqlitePreparedStatement> messageStmt;
			ret = db->PrepareStatement(messageStmt.GetAddress(), SqlQuery::SelectUndownloadedMessageIds());
			if (ret < 0) {
				db->RollbackTransaction();
				return ret;
			}
			messageStmt->BindInt(":AccountID", accountId);
			messageStmt->BindInt(":DownloadedFlag", -3);
			messageStmt->BindInt(":Limit", 100);
			IbisAutoPtr<SqliteResultSet> messageRs;
			ret = messageStmt->ExecuteQuery(messageRs.GetAddress());
			if (ret != 0) {
				messageStmt->Close();
				db->RollbackTransaction();
				return ret;
			}
			if (messageRs.Get() == NULL) {
				messageStmt->Close();
				db->RollbackTransaction();
				return 0x80106A04;
			}
			while (messageRs->Next(&ret)) {
				if (ret < 0) {
					messageStmt->Close();
					db->RollbackTransaction();
					return ret;
				}
				IbisInteger *messageId = messageRs->GetInt(0, &ret);
				if (ret < 0) {
					messageStmt->Close();
					db->RollbackTransaction();
					delete messageId;
					return ret;
				}
				messageIds->Add(messageId);
			}
			messageStmt->Close();
			if (messageIds->GetCount() <= 0) {
				messageStmt->Close();
				db->RollbackTransaction();
				return 0;
			}
		}

		IbisAutoPtr<StringBase> idList(new StringBase());
		for (int i = 0; i < messageIds->GetCount(); ++i) {
			StringBase *idString = StringBase::ValueOf(messageIds->GetAt(i)->value);
			idList->Append(idString);
			if (i + 1 < messageIds->GetCount())
				idList->Append(",", -1);
			delete idString;
		}

		StringBase *query = new StringBase(SqlQuery::UpdateMessagePartDownloadedFlag(7), -1);
		IbisAutoPtr<StringBase> partQuery(query->Replace(":MessageIDList", idList->GetString()));
		delete query;
		ret = db->PrepareStatement(stmt.GetAddress(), partQuery->GetString());
		if (ret < 0) {
			db->RollbackTransaction();
			return ret;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":DownloadedFlag", -3);
		ret = stmt->ExecuteUpdate();
		if (ret < 0) {
			stmt->Close();
			db->RollbackTransaction();
			return ret;
		}
		stmt->Close();

		query = new StringBase(SqlQuery::UpdateMessageListDownloadedFlag(7), -1);
		IbisAutoPtr<StringBase> listQuery(query->Replace(":MessageIDList", idList->GetString()));
		delete query;
		ret = db->PrepareStatement(stmt.GetAddress(), listQuery->GetString());
		if (ret < 0) {
			db->RollbackTransaction();
			return ret;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":DownloadedFlag", -3);
		ret = stmt->ExecuteUpdate();
		if (ret < 0) {
			stmt->Close();
			db->RollbackTransaction();
			return ret;
		}
		if (!db->CommitTransaction()) {
			ret = db->GetLastError();
			db->RollbackTransaction();
			return ret;
		}
	}
}

int RequestAccountDelete::DeleteAccountTasks(SqliteDatabase *db, int accountId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteTasksByAccount(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAccountDelete::UpdateDefaultAccount(SqliteDatabase *db, int accountId)
{
	int defaultAccountId = -1;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMinOtherAccount());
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
		return 0x80106A04;
	}
	if (rs->Next(&ret)) {
		ret = 0;
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		if (ret < 0) {
			stmt->Close();
			db->Unlock();
			return ret;
		}
		if (id.Get() != NULL && id->value > 0)
			defaultAccountId = id->value;
	}
	stmt->Close();

	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateDefaultAccountId(1));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":DefaultAccountID1", defaultAccountId);
	stmt->BindInt(":DefaultAccountID2", accountId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret < 0)
		return ret;
	return 0;
}

int RequestAccountDelete::DisableAccount(SqliteDatabase *db, int accountId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateAccountEnable());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":Enable", -1);
	stmt->BindInt(":AccountID", accountId);
	ret = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	if (ret == 0)
		return 0x80106A91;
	if (ret < 0)
		return ret;
	return 0;
}

bool RequestAccountDelete::Execute(EventListener *listener)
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 72);
		return false;
	}
	int ret;
	bool active = IsActiveAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 79);
		return false;
	}
	if (!active) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, REQUEST_SOURCE, 84);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	g_env.m_worker->AbortAll(GetSequenceId());
	g_env.m_worker->GetTaskThread()->Stop();
	g_env.m_worker->GetTaskThread()->Join();
	if (g_env.m_receiveManager && g_env.m_receiveManager->GetAccountId() == m_accountId)
		g_env.m_receiveManager->Disconnect();
	if (!db.Get()->BeginTransaction()) {
		ret = db.Get()->GetLastError();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 107);
		return ret;
	}
	ret = DisableAccount(db.operator->(), m_accountId);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 115);
		return false;
	}
	ret = UpdateDefaultAccount(db.operator->(), m_accountId);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 123);
		return false;
	}
	ret = DeleteAccountTasks(db.operator->(), m_accountId);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 131);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 139);
		return false;
	}
	ret = ResetUndownloadedMessages(db.operator->(), m_accountId);
	if (ret != 0) {
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 147);
		return false;
	}
	int count = 0;
	ret = GetMessageCount(db.operator->(), m_accountId, &count, false);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 154);
		return false;
	}
	if (listener)
		listener->OnSuccess(m_eventRequest, 301, new IbisInteger(count));
	ret = DeleteAccountMessages(listener, db.operator->(), m_accountId);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 163);
		return false;
	}
	ret = DeleteAccountFolders(db.operator->(), m_accountId);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 171);
		return false;
	}
	ret = DeleteAccountRecord(db.operator->(), m_accountId);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 178);
		return false;
	}
	UpdateConsoleAccountCounts(db.operator->());
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestAccountDelete::CheckParameter(EventListener *listener)
{
	return false;
}
