/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * EventManager (SceSessionInvitationDlgEventManager) main & sub-thread event bus.
 */
#include <stddef.h>
#include <scetypes.h>
#include <common/main_thread_call_list.h>
#include "si_common.h"

namespace si_dlg {

static const SceInt64 kTickIntervalUs = 1000000LL;

EventManager::EventManager()
	: paf::thread::Thread(0x10000102, 0x4000, "SceSessionInvitationDlgEventManager", NULL),
	  m_mainLock("NpSesInvDialogEventMain", 0),
	  m_subLock("NpSesInvDialogEventSub", 0),
	  m_subSema("SceSessionInvitationDlgEvent", 0, 0x7FFFFFFF, 0),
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

	m_running = true;
	m_lastTickUs = si_core::GetCurrentTickUs();

	if (!m_mainCbRegistered) {
		paf::common::MainThreadCallList::Register(MainThreadCallback, this);
		m_mainCbRegistered = true;
	}

	return paf::thread::Thread::Start();
}

void EventManager::Stop()
{
	if (!m_running)
		return;

	m_running = false;

	if (m_mainCbRegistered) {
		paf::common::MainThreadCallList::Unregister(MainThreadCallback, this);
		m_mainCbRegistered = false;
	}

	Cancel();
	m_subSema.Release();
	Join();

	m_mainLock.Lock();
	m_mainQueue.clear();
	m_mainListeners.clear();
	m_mainLock.Unlock();

	m_subLock.Lock();
	m_subQueue.clear();
	m_subListeners.clear();
	m_subLock.Unlock();
}

void EventManager::RegisterMainListener(EventListener *listener)
{
	if (listener == NULL)
		return;
	m_mainLock.Lock();
	for (paf::list<EventListener *>::iterator it = m_mainListeners.begin();
	     it != m_mainListeners.end(); ++it) {
		if (*it == listener) {
			m_mainLock.Unlock();
			return;
		}
	}
	m_mainListeners.push_back(listener);
	m_mainLock.Unlock();
}

void EventManager::UnregisterMainListener(EventListener *listener)
{
	if (listener == NULL)
		return;
	m_mainLock.Lock();
	for (paf::list<EventListener *>::iterator it = m_mainListeners.begin();
	     it != m_mainListeners.end(); ++it) {
		if (*it == listener) {
			m_mainListeners.erase(it);
			break;
		}
	}
	m_mainLock.Unlock();
}

void EventManager::RegisterSubListener(EventListener *listener)
{
	if (listener == NULL)
		return;
	m_subLock.Lock();
	for (paf::list<EventListener *>::iterator it = m_subListeners.begin();
	     it != m_subListeners.end(); ++it) {
		if (*it == listener) {
			m_subLock.Unlock();
			return;
		}
	}
	m_subListeners.push_back(listener);
	m_subLock.Unlock();
}

void EventManager::UnregisterSubListener(EventListener *listener)
{
	if (listener == NULL)
		return;
	m_subLock.Lock();
	for (paf::list<EventListener *>::iterator it = m_subListeners.begin();
	     it != m_subListeners.end(); ++it) {
		if (*it == listener) {
			m_subListeners.erase(it);
			break;
		}
	}
	m_subLock.Unlock();
}

void EventManager::PostMainEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
				 const IntrusivePtr<RefObj> &obj)
{
	if (!m_running)
		return;

	IntrusivePtr<DialogEvent> ev(new DialogEvent(id, valueA, valueB, obj));
	m_mainLock.Lock();
	m_mainQueue.push_back(ev);
	m_mainLock.Unlock();
}

void EventManager::PostSubEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
				const IntrusivePtr<RefObj> &obj)
{
	if (!m_running)
		return;

	IntrusivePtr<DialogEvent> ev(new DialogEvent(id, valueA, valueB, obj));
	m_subLock.Lock();
	m_subQueue.push_back(ev);
	m_subLock.Unlock();
	m_subSema.Release();
}

void EventManager::MainThreadCallback(void *userArg)
{
	EventManager *self = static_cast<EventManager *>(userArg);
	if (self != NULL)
		self->DispatchMainQueue();
}

void EventManager::DispatchToListeners(paf::list<EventListener *> &listeners,
				       const IntrusivePtr<DialogEvent> &ev)
{
	paf::vector<EventListener *> snapshot;
	snapshot.reserve(listeners.size());
	for (paf::list<EventListener *>::iterator it = listeners.begin();
	     it != listeners.end(); ++it) {
		snapshot.push_back(*it);
	}
	for (SceSize i = 0; i < snapshot.size(); ++i) {
		if (snapshot[i] != NULL)
			snapshot[i]->OnEvent(ev);
	}
}

void EventManager::DispatchMainQueue()
{
	if (!m_running)
		return;

	SceInt64 now = si_core::GetCurrentTickUs();
	if (now - m_lastTickUs >= kTickIntervalUs) {
		m_lastTickUs = now;
		PostMainEvent(EV_TIMER_TICK, now, 0);
	}

	paf::list<IntrusivePtr<DialogEvent> > batch;
	m_mainLock.Lock();
	while (m_mainQueue.size() > 0) {
		batch.push_back(m_mainQueue.front());
		m_mainQueue.pop_front();
	}
	m_mainLock.Unlock();

	for (paf::list<IntrusivePtr<DialogEvent> >::iterator it = batch.begin();
	     it != batch.end(); ++it) {
		if (it->Get() != NULL && !(*it)->IsCanceled())
			DispatchToListeners(m_mainListeners, *it);
	}
}

void EventManager::EntryFunction()
{
	while (m_running && !IsCanceled()) {
		m_subSema.Acquire();
		if (!m_running || IsCanceled())
			break;

		paf::list<IntrusivePtr<DialogEvent> > batch;
		m_subLock.Lock();
		while (m_subQueue.size() > 0) {
			batch.push_back(m_subQueue.front());
			m_subQueue.pop_front();
		}
		m_subLock.Unlock();

		for (paf::list<IntrusivePtr<DialogEvent> >::iterator it = batch.begin();
		     it != batch.end(); ++it) {
			if (it->Get() != NULL && !(*it)->IsCanceled())
				DispatchToListeners(m_subListeners, *it);
		}
	}
}

} /* namespace si_dlg */
