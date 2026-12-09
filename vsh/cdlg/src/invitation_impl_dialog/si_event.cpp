/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Dual-queue EventManager (main thread + background dispatch thread).
 */
#include <stddef.h>
#include <scetypes.h>
#include <common/main_thread_call_list.h>
#include "si_common.h"

namespace si_dlg {

EventManager::EventManager()
	: paf::thread::Thread(0x10000102, 0x4000, "SceSessionInvitationDlgEventManager", NULL),
	  m_lastTickUs(0),
	  m_started(false)
{
	m_mainMutex.Create("NpSesInvDialogEventMain");
	m_subSema.Create("NpSesInvDialogEventSub", 0, 256);
	m_subMutex.Create("NpSesInvDialogEventSub");
	m_listenerMutex.Create("SceSessionInvitationDlgEvent");
}

EventManager::~EventManager()
{
	m_listenerMutex.Destroy();
}

SceInt32 EventManager::Start()
{
	SceInt32 ret = paf::thread::Thread::Start();
	if (ret == 0) {
		paf::common::MainThreadCallList::Register(MainThreadCallback, this);
		m_started = true;
		return 0;
	}
	return ret;
}

SceInt32 EventManager::Stop()
{
	if (m_started) {
		paf::common::MainThreadCallList::Unregister(MainThreadCallback, this);
		Cancel();
		m_subSema.Unlock();
		Join();
	}
	return 0;
}

void EventManager::AddListener(EventListener *listener)
{
	si_core::ScopedLock lock(&m_listenerMutex);
	m_listeners.push_back(IntrusivePtr<EventListener>(listener));
}

void EventManager::RemoveListener(EventListener *listener)
{
	si_core::ScopedLock lock(&m_listenerMutex);
	IntrusivePtr<EventListener> keep(listener);
	for (paf::list<IntrusivePtr<EventListener> >::iterator it = m_listeners.begin();
	     it != m_listeners.end(); ) {
		if (it->Get() == listener)
			it = m_listeners.erase(it);
		else
			++it;
	}
}

void EventManager::ClearListeners()
{
	si_core::ScopedLock lock(&m_listenerMutex);
	m_listeners.clear();
}

void EventManager::PostSub(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
			   IntrusivePtr<RefObj> obj)
{
	IntrusivePtr<DialogEvent> ev(new DialogEvent(id, valueA, valueB, obj));
	if (ev.Get() != NULL) {
		si_core::ScopedLock lock(&m_subMutex);
		ev->m_flags &= ~0x10000000u;
		m_subQueue.push_back(ev);
		m_subSema.Unlock();
	}
}

void EventManager::PostMain(const IntrusivePtr<DialogEvent> &ev)
{
	if (ev.Get() == NULL)
		return;
	si_core::ScopedLock lock(&m_mainMutex);
	ev->m_flags |= 0x10000000u;
	m_mainQueue.push_back(ev);
}

void EventManager::PostMain(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
			    IntrusivePtr<RefObj> obj)
{
	IntrusivePtr<DialogEvent> ev(new DialogEvent(id, valueA, valueB, obj));
	if (ev.Get() != NULL) {
		si_core::ScopedLock lock(&m_mainMutex);
		ev->m_flags |= 0x10000000u;
		m_mainQueue.push_back(ev);
	}
}

void EventManager::DispatchEvent(IntrusivePtr<DialogEvent> ev)
{
	if (ev.Get() == NULL)
		return;

	si_core::ScopedLock lock(&m_listenerMutex);
	for (paf::list<IntrusivePtr<EventListener> >::iterator it = m_listeners.begin();
	     it != m_listeners.end(); ++it) {
		if ((*it)->OnEvent(ev) == 1)
			break;
	}
}

void EventManager::ProcessMainQueue()
{
	SceInt64 now = si_core::GetCurrentTickUs();
	if (static_cast<SceUInt64>(now - m_lastTickUs) > 1000000ULL) {
		m_lastTickUs = now;
		PostMain(EV_TIMER_TICK);
	}

	while (m_mainQueue.size() != 0) {
		IntrusivePtr<DialogEvent> ev;
		{
			si_core::ScopedLock lock(&m_mainMutex);
			if (m_mainQueue.size() == 0)
				break;
			ev = m_mainQueue.front();
			m_mainQueue.pop_front();
		}
		if (ev.Get() != NULL)
			DispatchEvent(ev);
	}
}

void EventManager::MainThreadCallback(void *userData)
{
	EventManager *self = static_cast<EventManager *>(userData);
	self->ProcessMainQueue();
}

static __attribute__((noinline)) IntrusivePtr<DialogEvent> PopEventFromQueue(
	paf::list<IntrusivePtr<DialogEvent> > &queue, si_core::LwMutex &mutex)
{
	si_core::ScopedLock lock(&mutex);
	if (queue.size() != 0) {
		IntrusivePtr<DialogEvent> ev = queue.front();
		queue.pop_front();
		return ev;
	}
	return IntrusivePtr<DialogEvent>();
}

void EventManager::EntryFunction()
{
	for (;;) {
		m_subSema.Lock(NULL);
		if (IsCanceled())
			break;

		IntrusivePtr<DialogEvent> ev = PopEventFromQueue(m_subQueue, m_subMutex);
		if (ev.Get() != NULL)
			DispatchEvent(ev);
	}

	si_core::ScopedLock lock(&m_subMutex);
	for (paf::list<IntrusivePtr<DialogEvent> >::iterator it = m_subQueue.begin();
	     it != m_subQueue.end(); ++it) {
		(*it)->Cancel();
	}
	m_subQueue.clear();
}

} /* namespace si_dlg */
