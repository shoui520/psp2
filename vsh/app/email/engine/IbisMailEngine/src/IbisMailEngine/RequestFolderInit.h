#pragma once

#include "EventRequest.h"

class SqliteDatabase;

class RequestFolderInit : public EventRequest {
public:
	explicit RequestFolderInit(int sequenceId);
	virtual ~RequestFolderInit();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	bool m_folderFlags[5];

private:
	bool HasFolders(SqliteDatabase *db, int accountId, int *outError);
};
