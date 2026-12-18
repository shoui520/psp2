#include "EventQueueAdapter.h"
#include <stddef.h>

EventQueueAdapter::EventQueueAdapter()
	: m_results(false, true)
	, m_mutex("SceEmailEngineEventQueueAdapter")
{
}

EventQueueAdapter::~EventQueueAdapter()
{
}

EventResultBase *EventQueueAdapter::Pop()
{
	IbisScopedLock lock(&m_mutex);
	if (m_results.GetCount() == 0)
		return NULL;
	EventResultBase *result = m_results.GetAt(0);
	m_results.RemoveRange(0, 1);
	return result;
}

void EventQueueAdapter::Push(EventResultBase *result)
{
	IbisScopedLock lock(&m_mutex);
	if (result)
		m_results.Add(result);
}
