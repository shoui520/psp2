#pragma once

#include "EventRequest.h"

class WorkerThread;

class RequestMessageBufferIDList : public EventRequest {
public:
	explicit RequestMessageBufferIDList(int sequenceId);
	virtual ~RequestMessageBufferIDList();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	int m_listId;
	WorkerThread *m_worker;
};
