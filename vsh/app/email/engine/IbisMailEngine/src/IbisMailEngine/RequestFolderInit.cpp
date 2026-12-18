#include "RequestFolderInit.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestFolderInit.cpp")

RequestFolderInit::RequestFolderInit(int sequenceId)
	: EventRequest(sequenceId, 400, 400)
{
	for (int i = 4; i >= 0; i--)
		m_folderFlags[i] = false;
	m_accountId = 0;
}

void RequestFolderInit::ClearParameter()
{
}

RequestFolderInit::~RequestFolderInit()
{
}

bool RequestFolderInit::HasFolders(SqliteDatabase *db, int accountId, int *outError)
{
	if (db == NULL) {
		db = SqliteDatabase::GetInstance();
		if (db == NULL) {
			*outError = SqliteDatabase::GetInitializeError();
			return true;
		}
	}
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolderIds(0));
	if (ret < 0) {
		*outError = ret;
		db->Unlock();
		return true;
	}
	stmt->BindInt(":AccountID", accountId);
	IbisAutoPtr<SqliteResultSet> rs;
	if (stmt->ExecuteQuery(rs.GetAddress()) != 0) {
		stmt->Close();
		db->Unlock();
		*outError = 0x80106A04;
		return true;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		*outError = 0x80106A04;
		return true;
	}
	ret = 0;
	bool exists = false;
	if (rs->Next(&ret))
		exists = true;
	stmt->Close();
	if (ret != 0) {
		db->Unlock();
		*outError = ret;
		return exists;
	}
	db->Unlock();
	*outError = 0;
	return exists;
}

bool RequestFolderInit::Execute(EventListener *listener)
{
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
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 78);
		return false;
	}
	db.Get()->Lock();
	int ret;
	bool active = IsActiveAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		db.Get()->Unlock();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 88);
		return false;
	}
	if (!active) {
		db.Get()->Unlock();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A91, 0, NULL, REQUEST_SOURCE, 93);
		return false;
	}
	if (IsCanceled(false)) {
		db.Get()->Unlock();
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	bool exists = HasFolders(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		db.Get()->Unlock();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 107);
		return false;
	}
	if (exists) {
		db.Get()->Unlock();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  0x80106A93, 0, NULL, REQUEST_SOURCE, 112);
		return false;
	}
	if (IsCanceled(false)) {
		db.Get()->Unlock();
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	IsImapAccount(db.operator->(), m_accountId, &ret);
	if (ret != 0) {
		db.Get()->Unlock();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 126);
		return false;
	}
	if (IsCanceled(false)) {
		db.Get()->Unlock();
		if (listener)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	db.Get()->Unlock();
	if (!db.Get()->BeginTransaction()) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 139);
		return false;
	}
	int folderIds[6] = { 0, -1, -2, -3, -4, -5 };
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	for (int i = 0; i < 6; i++) {
		int err = db.Get()->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertDefaultFolder());
		if (err < 0) {
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  err, 0, NULL, REQUEST_SOURCE, 154);
			return false;
		}
		stmt->BindInt(":AccountID", m_accountId);
		stmt->BindInt(":FolderID", folderIds[i]);
		int count = stmt->ExecuteUpdate();
		if (count <= 0) {
			db.Get()->RollbackTransaction();
			if (listener)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  count, 0, NULL, REQUEST_SOURCE, 164);
			return false;
		}
		stmt->Close();
	}
	if (!db.Get()->CommitTransaction()) {
		ret = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 173);
		return false;
	}
	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestFolderInit::CheckParameter(EventListener *listener)
{
	return false;
}
