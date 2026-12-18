#pragma once

#include "../Utility/Thread.h"

class EventListener;
class EventRequest;
class IbisMutex;

class RequestThread : public IbisThread {
public:
	RequestThread(EventListener *listener, EventRequest *request, IbisMutex *mutex);
	virtual ~RequestThread();
	virtual void Run();

	void Abort();
	int GetSequenceId();
	void Cancel();
	bool IsFinished() const { return m_stopped == 1; }

private:
	EventListener *m_listener;
	EventRequest *m_request;
	IbisMutex *m_mutex;
};
