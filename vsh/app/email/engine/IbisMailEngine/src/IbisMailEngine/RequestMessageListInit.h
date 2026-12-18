#pragma once

#include "EventRequest.h"

class WorkerThread;

class RequestMessageListInit : public EventRequest {
public:
	explicit RequestMessageListInit(int sequenceId);
	virtual ~RequestMessageListInit();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_accountId;
	int m_folderId;
	int m_sortType;
	WorkerThread *m_worker;

private:
	int LoadMessageList(SqliteDatabase *db);
};
