#pragma once

#include "EventRequest.h"

class SqliteDatabase;

class RequestSettingInit : public EventRequest {
public:
	RequestSettingInit(int sequenceId, int initMode);
	virtual ~RequestSettingInit();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_initMode;
	int m_autoFetch;

private:
	int InitSetting(SqliteDatabase *db, int initMode);
};
