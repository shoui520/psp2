#include "RequestThread.h"
#include "EventRequest.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/StringBase.h"
#include <stddef.h>

RequestThread::RequestThread(EventListener *listener, EventRequest *request, IbisMutex *mutex)
	: IbisThread(g_env.m_requestThread.name->GetString(), g_env.m_requestThread.stackSize,
		     g_env.m_requestThread.priority, g_env.m_workerThread.cpuMask)
	, m_listener(listener)
	, m_request(request)
	, m_mutex(mutex)
{
	if (request)
		request->m_thread = this;
}

void RequestThread::Abort()
{
	if (m_request)
		m_request->Abort();
}

RequestThread::~RequestThread()
{
	if (m_request)
		m_request->Abort();
	Join();
	if (m_request) {
		delete m_request;
		m_request = NULL;
	}
}

void RequestThread::Run()
{
	if (m_request && m_listener) {
		m_request->Execute(m_listener);
		m_request->ReleaseReceiveConnection();
	}
}

int RequestThread::GetSequenceId()
{
	return m_request->GetSequenceId();
}

void RequestThread::Cancel()
{
	if (m_request)
		m_request->Cancel();
}
