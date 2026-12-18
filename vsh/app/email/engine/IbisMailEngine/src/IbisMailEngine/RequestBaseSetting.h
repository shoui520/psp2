#pragma once

#include "EventRequest.h"

class EmailBaseSetting;
class SqliteDatabase;

class RequestBaseSetting : public EventRequest {
public:
	explicit RequestBaseSetting(int sequenceId);
	virtual ~RequestBaseSetting();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_autoFetchInterval;
	int m_bccMe;
	int m_viewOrder;
	int m_unreadCountDisplay;

private:
	int GetBaseSetting(SqliteDatabase *db, EmailBaseSetting *setting);
};
