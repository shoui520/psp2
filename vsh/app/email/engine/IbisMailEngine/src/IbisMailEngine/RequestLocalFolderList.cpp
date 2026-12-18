#include "RequestLocalFolderList.h"
#include "../Data/Folder.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/Hashtable.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestLocalFolderList.cpp")

RequestLocalFolderList::RequestLocalFolderList(int sequenceId)
	: EventRequest(sequenceId, 410, 410)
{
	m_accountId = 0;
}

void RequestLocalFolderList::ClearParameter()
{
}

RequestLocalFolderList::~RequestLocalFolderList()
{
}

int RequestLocalFolderList::GetLocalFolders(SqliteDatabase *db, IbisPointerVector<EmailFolder> *folders, int accountId)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolders(4));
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
		folders->Add(new EmailFolder());
		stmt->Close();
		db->Unlock();
		return 0;
	}
	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> id(rs->GetInt(0, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> uid(rs->GetString(1, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> name(rs->GetString(2, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> parentId(rs->GetInt(3, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> path(rs->GetString(4, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> flags(rs->GetInt(7, &ret));
		if (ret != 0)
			break;
		EmailFolder *folder = new EmailFolder();
		folder->accountId = accountId;
		folder->folderId = id->value;
		folder->SetFolderUid(uid->GetString(), uid->GetLength());
		folder->SetFolderName(name->GetString(), name->GetLength());
		folder->parentId = parentId->value;
		folder->SetFolderPath(path->GetString(), path->GetLength());
		folder->unreadCount = unreadCount->value;
		folder->flags = flags->value;
		folders->Add(folder);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

bool RequestLocalFolderList::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL, REQUEST_SOURCE, 65);
		return false;
	}
	IbisAutoPtr<IbisPointerVector<EmailFolder> > folders(new IbisPointerVector<EmailFolder>(false, true));
	int ret = GetLocalFolders(db.operator->(), folders.Get(), m_accountId);
	if (ret != 0) {
		if (listener)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  ret, 0, NULL, REQUEST_SOURCE, 74);
		return false;
	}
	if (folders->GetCount() == 0) {
		if (listener)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	} else {
		if (listener)
			listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), new IbisList(reinterpret_cast<IbisVector *>(folders.Release())));
	}
	return true;
}

bool RequestLocalFolderList::CheckParameter(EventListener *listener)
{
	return false;
}
