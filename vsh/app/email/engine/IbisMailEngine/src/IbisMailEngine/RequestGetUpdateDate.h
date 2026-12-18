#pragma once

#include "EventRequest.h"

class SqliteDatabase;
class StringBase;

class RequestGetUpdateDate : public EventRequest {
public:
	explicit RequestGetUpdateDate(int sequenceId);
	virtual ~RequestGetUpdateDate();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	int m_folderId;

private:
	int GetSettingUpdateDate(SqliteDatabase *db, StringBase **outUpdateDate);
	int GetAccountUpdateDate(SqliteDatabase *db, StringBase **outUpdateDate);
	int GetFolderUpdateDate(SqliteDatabase *db, StringBase **outUpdateDate);
};
