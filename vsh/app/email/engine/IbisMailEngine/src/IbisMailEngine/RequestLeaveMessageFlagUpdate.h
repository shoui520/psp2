#pragma once

#include "EventRequest.h"

class SqliteDatabase;

class RequestLeaveMessageFlagUpdate : public EventRequest {
public:
	explicit RequestLeaveMessageFlagUpdate(int sequenceId);
	virtual ~RequestLeaveMessageFlagUpdate();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	int m_leaveMessageFlag;

private:
	int UpdateLeaveMessageFlag(SqliteDatabase *db);
};
