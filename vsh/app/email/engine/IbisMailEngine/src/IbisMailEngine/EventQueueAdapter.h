#pragma once

#include "../Utility/Hashtable.h"
#include "../Utility/Mutex.h"
#include "EventResultBase.h"

class EventQueueAdapter : public IbisObject {
public:
	EventQueueAdapter();
	virtual ~EventQueueAdapter();

	EventResultBase *Pop();
	void Push(EventResultBase *result);

private:
	IbisPointerVector<EventResultBase> m_results;
	IbisMutex m_mutex;
};
