#pragma once

#include "EventRequest.h"

class WorkerThread;

class RequestMessageListReset : public EventRequest {
public:
	explicit RequestMessageListReset(int sequenceId);
	virtual ~RequestMessageListReset();
	virtual bool Execute(EventListener *listener);
	virtual bool CheckParameter(EventListener *listener);
	virtual void OnCancel() {}
	virtual void ClearParameter();

	WorkerThread *m_worker;
};
