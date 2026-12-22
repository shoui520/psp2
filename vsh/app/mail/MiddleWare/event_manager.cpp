#include "event_manager.h"

namespace msgmw {

EventManager::EventManager(UserSession *session) :
	paf::thread::Thread(0x10000114, 0x8000, "SceMsgMwEventManager", NULL), m_session(session)
{
	m_queueMutex.Create("SceMsgMwEventManager");
	m_queueSemaphore.Create("SceMsgMwEventManager", 0, 0x7FFFFFFF);
	m_listenerMutex.Create("SceMsgMwEventManager");
}

EventManager::~EventManager()
{
}

int EventManager::Init()
{
	Start();
	return 0;
}

void EventManager::Term()
{
	Cancel();
	m_queueSemaphore.Signal();
	Join();
}

void EventManager::Enqueue(IntrusivePtr<Event> event)
{
	ScopedLock lock(&m_queueMutex);

	m_queue.push_back(event);
	m_queueSemaphore.Signal();
}

void EventManager::AddListener(IntrusivePtr<EventListener> listener)
{
	ScopedLock lock(&m_listenerMutex);

	m_listeners.push_back(listener);
}

void EventManager::ClearListeners()
{
	ScopedLock lock(&m_listenerMutex);

	m_listeners.clear();
}

void EventManager::EntryFunction()
{
	for (;;) {
		m_queueSemaphore.Wait(NULL);
		if (IsCanceled())
			break;

		IntrusivePtr<Event> event;

		{
			ScopedLock lock(&m_queueMutex);

			if (m_queue.size() == 0)
				continue;
			event = m_queue.front();
			m_queue.pop_front();
		}

		if (event.Get() != NULL) {
			ScopedLock lock(&m_listenerMutex);

			for (paf::list<IntrusivePtr<EventListener> >::iterator it =
				     m_listeners.begin();
			     it != m_listeners.end(); ++it) {
				if ((*it)->OnEvent(event) == 1)
					break;
			}
		}
	}
}

}
