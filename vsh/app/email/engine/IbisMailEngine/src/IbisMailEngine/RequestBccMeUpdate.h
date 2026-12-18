#pragma once

#include "EventRequest.h"

class SqliteDatabase;

class RequestBccMeUpdate : public EventRequest {
public:
	explicit RequestBccMeUpdate(int sequenceId);
	virtual ~RequestBccMeUpdate();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_bccMe;

private:
	int UpdateBccMe(SqliteDatabase *db);
};
