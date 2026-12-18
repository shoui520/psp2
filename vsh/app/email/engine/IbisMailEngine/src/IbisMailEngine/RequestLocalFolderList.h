#pragma once

#include "EventRequest.h"

#include "../Utility/Hashtable.h"

class EmailFolder;
class SqliteDatabase;

class RequestLocalFolderList : public EventRequest {
public:
	explicit RequestLocalFolderList(int sequenceId);
	virtual ~RequestLocalFolderList();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;

private:
	int GetLocalFolders(SqliteDatabase *db, IbisPointerVector<EmailFolder> *folders, int accountId);
};
