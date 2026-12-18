#include "RequestCheckClean.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/File.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestCheckClean.cpp")

RequestCheckClean::RequestCheckClean(int sequenceId)
	: EventRequest(sequenceId, 1650, 1650)
{
}

RequestCheckClean::~RequestCheckClean()
{
}

__attribute__((noinline)) int RequestCheckClean::DeleteTemporaryAppendMessageFile()
{
	StringBase *path = new StringBase(g_env.m_workDir->GetString(), -1);
	path->Append("message/TemporaryAppendMessageFile.dat", -1);
	IbisFile *file = new IbisFile(path->GetString(), false);
	file->Delete();
	delete file;
	delete path;
	return 0;
}

int RequestCheckClean::CleanAccountMessages(SqliteDatabase *db, int accountId, bool *outFound)
{
	IbisAutoPtr<IbisPointerVector<IbisHashtable<StringBase, IbisInteger> > > messages(
		new IbisPointerVector<IbisHashtable<StringBase, IbisInteger> >(false, true));
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageFoldersByDownloadedFlag());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":DownloadedFlag", -3);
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
	if (rs->Next(&ret)) {
		messages->DeleteAll();
		*outFound = true;
	}
	stmt->Close();
	db->Unlock();
	for (int i = 0; i < messages->GetCount(); ++i) {
		if (!db->BeginTransaction())
			return db->GetLastError();
		int folderId = messages->GetAt(i)->Get("folderID")->value;
		int messageId = messages->GetAt(i)->Get("messageID")->value;
		{
			IbisScopedLock lock(g_env.m_messageBufferMutex);
			ret = RemoveMessageStatus(accountId, folderId, messageId, NULL, 0, NULL);
			if (ret != 0) {
				db->RollbackTransaction();
				return ret;
			}
		}
		ret = DeleteMessagePartFiles(db, accountId, folderId, messageId);
		if (ret != 0) {
			db->RollbackTransaction();
			return ret;
		}
		ret = DeleteMessagePart(db, accountId, folderId, messageId);
		if (ret != 0) {
			db->RollbackTransaction();
			return ret;
		}
		ret = DeleteMessage(db, accountId, folderId, messageId);
		if (ret != 0) {
			db->RollbackTransaction();
			return ret;
		}
		ret = DeleteReceivedUid(db, accountId, folderId, messageId);
		if (ret != 0) {
			db->RollbackTransaction();
			return ret;
		}
		if (!db->CommitTransaction()) {
			ret = db->GetLastError();
			db->RollbackTransaction();
			return ret;
		}
	}
	return 0;
}

int RequestCheckClean::CleanAllAccounts(SqliteDatabase *db, bool *outFound)
{
	IbisPointerVector<IbisInteger> *accountIds = new IbisPointerVector<IbisInteger>(false, true);
	int ret = GetAccountIdList(db, accountIds);
	if (ret == 0) {
		bool found = false;
		for (int i = 0; i < accountIds->GetCount(); ++i) {
			bool accountFound = false;
			ret = CleanAccountMessages(db, accountIds->GetAt(i)->value, &accountFound);
			if (ret != 0) {
				delete accountIds;
				return ret;
			}
			if (accountFound)
				found = true;
		}
		IbisAutoPtr<IbisPointerVector<IbisInteger> > deletedIds(new IbisPointerVector<IbisInteger>(false, true));
		ret = GetDeletedAccountIdList(db, deletedIds.Get());
		if (ret == 0 && (deletedIds->GetCount() > 0 || found))
			*outFound = true;
	}
	delete accountIds;
	return ret;
}

bool RequestCheckClean::Execute(EventListener *listener)
{
	bool found = false;
	if (CheckParameter(listener))
		return false;
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 62);
		return false;
	}
	int ret = CleanAllAccounts(db.operator->(), &found);
	if (ret < 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 67);
		return false;
	}
	DeleteTemporaryAppendMessageFile();
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), new IbisInteger(found ? 1 : 0));
	return true;
}

bool RequestCheckClean::CheckParameter(EventListener *listener)
{
	return false;
}
