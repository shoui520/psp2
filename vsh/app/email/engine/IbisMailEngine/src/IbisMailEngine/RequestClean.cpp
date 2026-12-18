#include "RequestClean.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestClean.cpp")

RequestClean::RequestClean(int sequenceId)
	: EventRequest(sequenceId, 1640, 1643)
{
}

void RequestClean::ClearParameter()
{
}

RequestClean::~RequestClean()
{
}

int RequestClean::DeleteAccountRecord(SqliteDatabase *db, int accountId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = 0;
	ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectPrimarySmtpId());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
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
	if (!db->CommitTransaction()) {
		ret = db->GetLastError();
		db->RollbackTransaction();
		return ret;
	}
	return 0;
}

int RequestClean::DeleteAccountFolders(SqliteDatabase *db, int accountId)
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

int RequestClean::CleanAccountMessages(EventListener *listener, SqliteDatabase *db, int accountId, int *progress,
				       bool deletedOnly)
{
	IbisAutoPtr<IbisPointerVector<IbisHashtable<StringBase, IbisInteger> > > messages(
		new IbisPointerVector<IbisHashtable<StringBase, IbisInteger> >(false, true));
	for (;;) {
		messages->DeleteAll();
		db->Lock();
		IbisAutoPtr<SqlitePreparedStatement> stmt;
		int ret = 0;
		if (deletedOnly) {
			ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageFoldersByDownloadedFlag());
			if (ret < 0) {
				db->Unlock();
				return ret;
			}
			stmt->BindInt(":AccountID", accountId);
			stmt->BindInt(":DownloadedFlag", -3);
		} else {
			ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageFoldersByAccount());
			if (ret < 0) {
				db->Unlock();
				return ret;
			}
			stmt->BindInt(":AccountID", accountId);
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
			if (IsCanceled(false))
				return 0;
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
			++*progress;
			if (listener)
				listener->OnSuccess(m_eventRequest, 1642, new IbisInteger(*progress));
		}
		if (messages->GetCount() <= 0)
			return 0;
	}
}

int RequestClean::DeleteAccountTasks(SqliteDatabase *db, int accountId)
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
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

int RequestClean::UpdateDefaultAccount(SqliteDatabase *db, int accountId)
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
	if (ret < 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

int RequestClean::CleanAccounts(EventListener *listener, SqliteDatabase *db)
{
	int progress = 0;
	if (db == NULL)
		return SqliteDatabase::GetInitializeError();

	IbisAutoPtr<IbisPointerVector<IbisInteger> > accountIds(new IbisPointerVector<IbisInteger>(false, true));
	int ret = GetAccountIdList(db, accountIds.Get());
	if (ret != 0)
		return ret;
	int total = 0;
	for (int i = 0; i < accountIds->GetCount(); ++i) {
		int accountId = accountIds->GetAt(i)->value;
		int count = 0;
		ret = GetMessageCount(db, accountId, &count, true);
		if (ret != 0)
			return ret;
		total += count;
	}

	IbisAutoPtr<IbisPointerVector<IbisInteger> > deletedIds(new IbisPointerVector<IbisInteger>(false, true));
	ret = GetDeletedAccountIdList(db, deletedIds.Get());
	if (ret != 0)
		return ret;
	for (int i = 0; i < deletedIds->GetCount(); ++i) {
		int accountId = deletedIds->GetAt(i)->value;
		int count = 0;
		if (!db->BeginTransaction())
			return db->GetLastError();
		ret = UpdateDefaultAccount(db, accountId);
		if (ret != 0) {
			db->RollbackTransaction();
			return ret;
		}
		ret = DeleteAccountTasks(db, accountId);
		if (ret != 0) {
			db->RollbackTransaction();
			return ret;
		}
		if (!db->CommitTransaction()) {
			ret = db->GetLastError();
			db->RollbackTransaction();
			return ret;
		}
		ret = GetMessageCount(db, accountId, &count, false);
		if (ret != 0)
			return ret;
		total += count;
	}

	if (listener)
		listener->OnSuccess(m_eventRequest, 1641, new IbisInteger(total));
	if (IsCanceled(false))
		return 0;

	for (int i = 0; i < accountIds->GetCount(); ++i) {
		ret = CleanAccountMessages(listener, db, accountIds->GetAt(i)->value, &progress, true);
		if (ret != 0)
			return ret;
		if (IsCanceled(false))
			return 0;
	}
	for (int i = 0; i < deletedIds->GetCount(); ++i) {
		ret = CleanAccountMessages(listener, db, deletedIds->GetAt(i)->value, &progress, false);
		if (ret != 0)
			return ret;
		if (IsCanceled(false))
			return 0;
	}
	for (int i = 0; i < deletedIds->GetCount(); ++i) {
		int accountId = deletedIds->GetAt(i)->value;
		ret = DeleteReceivedUids(db, accountId);
		if (ret != 0)
			return ret;
		ret = DeleteAccountFolders(db, accountId);
		if (ret != 0)
			return ret;
		ret = DeleteAccountRecord(db, accountId);
		if (ret != 0)
			return ret;
	}
	return 0;
}

bool RequestClean::Execute(EventListener *listener)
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 67);
		return false;
	}
	int ret = CleanAccounts(listener, db.operator->());
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 72);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestClean::CheckParameter(EventListener *listener)
{
	return false;
}
