/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * EventManager (SceGameCustomDataDlgEventManager) dual-queue main/sub event bus.
 */
#include <stddef.h>
#include <scetypes.h>
#include <common/main_thread_call_list.h>
#include "gcd_common.h"

namespace gcd_dlg {

static const SceInt64 kTimerTickIntervalUs = 1000000LL; /* 0xF4240 */

EventManager::EventManager()
	: paf::thread::Thread(0x10000102, 0x4000, "SceGameCustomDataDlgEventManager", NULL),
	  m_lastTickUs(0),
	  m_running(false),
	  m_mainCbRegistered(false)
{
}

EventManager::~EventManager()
{
	Stop();
}

SceInt32 EventManager::Start()
{
	if (m_running)
		return SCE_OK;

	m_listenerLock.Create("SceGameCustomDataDlgEvent");
	m_mainQueueLock.Create("SceNpGameCustomDataDialogEventMain");
	m_subQueueLock.Create("SceNpGameCustomDataDialogEventSub");
	m_subSema.Create("SceNpGameCustomDataDialogEventSub", 0, 0x7FFFFFFF);

	m_lastTickUs = gcd_core::GetCurrentTickUs();
	m_running = true;

	paf::common::MainThreadCallList::Register(MainThreadCallback, this);
	m_mainCbRegistered = true;

	return paf::thread::Thread::Start();
}

void EventManager::Stop()
{
	if (!m_running)
		return;

	m_running = false;
	Cancel();
	m_subSema.Unlock();
	Join();

	if (m_mainCbRegistered) {
		paf::common::MainThreadCallList::Unregister(MainThreadCallback, this);
		m_mainCbRegistered = false;
	}

	{
		gcd_core::ScopedLock lock(&m_mainQueueLock);
		m_mainQueue.clear();
	}
	{
		gcd_core::ScopedLock lock(&m_subQueueLock);
		m_subQueue.clear();
	}
	{
		gcd_core::ScopedLock lock(&m_listenerLock);
		m_mainListeners.clear();
		m_subListeners.clear();
	}

	m_subSema.Destroy();
	m_subQueueLock.Destroy();
	m_mainQueueLock.Destroy();
	m_listenerLock.Destroy();
}

void EventManager::RegisterMainListener(EventListener *listener)
{
	if (listener == NULL)
		return;
	gcd_core::ScopedLock lock(&m_listenerLock);
	for (paf::list<EventListener *>::iterator it = m_mainListeners.begin();
	     it != m_mainListeners.end(); ++it) {
		if (*it == listener)
			return;
	}
	m_mainListeners.push_back(listener);
}

void EventManager::UnregisterMainListener(EventListener *listener)
{
	if (listener == NULL)
		return;
	gcd_core::ScopedLock lock(&m_listenerLock);
	for (paf::list<EventListener *>::iterator it = m_mainListeners.begin();
	     it != m_mainListeners.end(); ++it) {
		if (*it == listener) {
			m_mainListeners.erase(it);
			return;
		}
	}
}

void EventManager::RegisterSubListener(EventListener *listener)
{
	if (listener == NULL)
		return;
	gcd_core::ScopedLock lock(&m_listenerLock);
	for (paf::list<EventListener *>::iterator it = m_subListeners.begin();
	     it != m_subListeners.end(); ++it) {
		if (*it == listener)
			return;
	}
	m_subListeners.push_back(listener);
}

void EventManager::UnregisterSubListener(EventListener *listener)
{
	if (listener == NULL)
		return;
	gcd_core::ScopedLock lock(&m_listenerLock);
	for (paf::list<EventListener *>::iterator it = m_subListeners.begin();
	     it != m_subListeners.end(); ++it) {
		if (*it == listener) {
			m_subListeners.erase(it);
			return;
		}
	}
}

void EventManager::PostMainEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
				 const IntrusivePtr<RefObj> &obj)
{
	if (!m_running)
		return;

	IntrusivePtr<DialogEvent> ev(new DialogEvent(id, valueA, valueB, obj));
	ev->m_flags |= 0x10000000u;

	gcd_core::ScopedLock lock(&m_mainQueueLock);
	m_mainQueue.push_back(ev);
}

void EventManager::PostSubEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
				const IntrusivePtr<RefObj> &obj)
{
	if (!m_running)
		return;

	IntrusivePtr<DialogEvent> ev(new DialogEvent(id, valueA, valueB, obj));

	{
		gcd_core::ScopedLock lock(&m_subQueueLock);
		m_subQueue.push_back(ev);
	}
	m_subSema.Unlock();
}

void EventManager::DispatchToListeners(paf::list<EventListener *> &listeners,
				       const IntrusivePtr<DialogEvent> &ev)
{
	if (ev.Get() == NULL || ev->IsCanceled())
		return;

	paf::vector<EventListener *> snapshot;
	{
		gcd_core::ScopedLock lock(&m_listenerLock);
		for (paf::list<EventListener *>::iterator it = listeners.begin();
		     it != listeners.end(); ++it) {
			snapshot.push_back(*it);
		}
	}

	for (SceSize i = 0; i < snapshot.size(); ++i) {
		if (ev->IsCanceled())
			break;
		if (snapshot[i] != NULL)
			snapshot[i]->OnEvent(ev);
	}
}

void EventManager::MainThreadCallback(void *userData)
{
	EventManager *mgr = static_cast<EventManager *>(userData);
	if (mgr != NULL)
		mgr->DispatchMainQueue();
}

void EventManager::DispatchMainQueue()
{
	if (!m_running)
		return;

	SceInt64 nowUs = gcd_core::GetCurrentTickUs();
	if (nowUs - m_lastTickUs >= kTimerTickIntervalUs) {
		m_lastTickUs = nowUs;
		PostMainEvent(EV_TIMER_TICK);
	}

	paf::list<IntrusivePtr<DialogEvent> > batch;
	{
		gcd_core::ScopedLock lock(&m_mainQueueLock);
		batch.swap(m_mainQueue);
	}

	for (paf::list<IntrusivePtr<DialogEvent> >::iterator it = batch.begin();
	     it != batch.end(); ++it) {
		if (!m_running)
			break;
		DispatchToListeners(m_mainListeners, *it);
	}
}

void EventManager::EntryFunction()
{
	while (m_running && !IsCanceled()) {
		m_subSema.Lock(NULL);
		if (!m_running || IsCanceled())
			break;

		paf::list<IntrusivePtr<DialogEvent> > batch;
		{
			gcd_core::ScopedLock lock(&m_subQueueLock);
			batch.swap(m_subQueue);
		}

		for (paf::list<IntrusivePtr<DialogEvent> >::iterator it = batch.begin();
		     it != batch.end(); ++it) {
			if (!m_running || IsCanceled())
				break;
			DispatchToListeners(m_subListeners, *it);
		}
	}
}

} /* namespace gcd_dlg */
