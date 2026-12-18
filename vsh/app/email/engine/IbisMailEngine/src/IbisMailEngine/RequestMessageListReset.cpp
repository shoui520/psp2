#include "RequestMessageListReset.h"
#include "WorkerThread.h"
#include "../Utility/EngineEnvironment.h"

RequestMessageListReset::RequestMessageListReset(int sequenceId)
	: EventRequest(sequenceId, 1200, 1200)
	, m_worker(NULL)
{
}

void RequestMessageListReset::ClearParameter()
{
	m_worker = NULL;
}

RequestMessageListReset::~RequestMessageListReset()
{
	m_worker = NULL;
}

bool RequestMessageListReset::Execute(EventListener *listener)
{
	if (CheckParameter(listener))
		return false;

	{
		IbisScopedLock lock(g_env.m_messageBufferMutex);
		m_worker->ResetMessageList();
	}

	if (listener)
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), NULL);
	return true;
}

bool RequestMessageListReset::CheckParameter(EventListener *listener)
{
	return false;
}
