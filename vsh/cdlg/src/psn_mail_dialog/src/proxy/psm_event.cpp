/*
 * Dual-queue event bus (main thread + background dispatch thread)
 * for SceNpMessageDlgImplPlugin.
 */
#include <stddef.h>
#include <scetypes.h>
#include <common/main_thread_call_list.h>
#include "psm_proxy_common.h"

namespace paf {

template<>
__attribute__((noinline)) void
list<msg_api::IntrusivePtr<psm_proxy::EventListener>,
     allocator<msg_api::IntrusivePtr<psm_proxy::EventListener> > >::clear()
{
	if (head != NULL) {
		_Node *cur = head->next;
		while (cur != head) {
			_Node *next = cur->next;
			destroy(&cur->value);
			operator delete(cur);
			cur = next;
		}
		head->prev = head;
		head->next = head;
		count = 0;
	}
}

template<>
__attribute__((noinline)) void
list<msg_api::IntrusivePtr<psm_proxy::DialogEvent>,
     allocator<msg_api::IntrusivePtr<psm_proxy::DialogEvent> > >::clear()
{
	if (head != NULL) {
		_Node *cur = head->next;
		while (cur != head) {
			_Node *next = cur->next;
			destroy(&cur->value);
			operator delete(cur);
			cur = next;
		}
		head->prev = head;
		head->next = head;
		count = 0;
	}
}

} /* namespace paf */

namespace psm_proxy {

NpMessageDialogEvent::NpMessageDialogEvent()
	: paf::thread::Thread(0x10000102, 0x4000, "NpMessageDialogEvent", NULL)
{
	m_mainMutex.Create("NpMessageDialogEventMain");
	m_subSema.Create("NpMessageDialogEventSub", 0, 256);
	m_subMutex.Create("NpMessageDialogEventSub");
	m_listenerMutex.Create("NpMessageDialogEvent");
}

NpMessageDialogEvent::~NpMessageDialogEvent()
{
}

SceInt32 NpMessageDialogEvent::Start()
{
	SceInt32 ret = paf::thread::Thread::Start();
	paf::common::MainThreadCallList::Register(MainThreadCallback, this);
	return ret;
}

SceInt32 NpMessageDialogEvent::Stop()
{
	paf::common::MainThreadCallList::Unregister(MainThreadCallback, this);
	Cancel();
	m_subSema.Signal();
	Join();
	return 0;
}

void NpMessageDialogEvent::AddListener(EventListener *listener)
{
	msg_api::ScopedLock lock(&m_listenerMutex);
	m_listeners.push_back(msg_api::IntrusivePtr<EventListener>(listener));
}

void NpMessageDialogEvent::RemoveListener(EventListener *listener)
{
	msg_api::ScopedLock lock(&m_listenerMutex);
	msg_api::IntrusivePtr<EventListener> keep(listener);
	for (paf::list<msg_api::IntrusivePtr<EventListener> >::iterator it = m_listeners.begin();
	     it != m_listeners.end(); ) {
		if (it->Get() == listener)
			it = m_listeners.erase(it);
		else
			++it;
	}
}

void NpMessageDialogEvent::ClearListeners()
{
	msg_api::ScopedLock lock(&m_listenerMutex);
	m_listeners.clear();
}

void NpMessageDialogEvent::PostSub(const msg_api::IntrusivePtr<DialogEvent> &ev)
{
	if (!ev)
		return;
	msg_api::ScopedLock lock(&m_subMutex);
	ev->m_flags &= ~0x10000000u;
	m_subQueue.push_back(ev);
	m_subSema.Signal();
}

void NpMessageDialogEvent::PostSub(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
				   msg_api::IntrusivePtr<msg_api::RefObj> obj)
{
	msg_api::IntrusivePtr<DialogEvent> ev(new DialogEvent(id, valueA, valueB, obj));
	if (ev) {
		msg_api::ScopedLock lock(&m_subMutex);
		ev->m_flags &= ~0x10000000u;
		m_subQueue.push_back(ev);
		m_subSema.Signal();
	}
}

void NpMessageDialogEvent::PostMain(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
				    msg_api::IntrusivePtr<msg_api::RefObj> obj)
{
	msg_api::IntrusivePtr<DialogEvent> ev(new DialogEvent(id, valueA, valueB, obj));
	if (ev) {
		msg_api::ScopedLock lock(&m_mainMutex);
		ev->m_flags |= 0x10000000u;
		m_mainQueue.push_back(ev);
	}
}

void NpMessageDialogEvent::ProcessMainQueue()
{
	while (m_mainQueue.size() != 0) {
		msg_api::IntrusivePtr<DialogEvent> ev;
		{
			msg_api::ScopedLock lock(&m_mainMutex);
			if (m_mainQueue.size() == 0)
				break;
			ev = m_mainQueue.front();
			m_mainQueue.pop_front();
		}

		msg_api::ScopedLock lock(&m_listenerMutex);
		for (paf::list<msg_api::IntrusivePtr<EventListener> >::iterator it = m_listeners.begin();
		     it != m_listeners.end(); ++it) {
			if ((*it)->OnEvent(ev) == 1)
				break;
		}
	}
}

void NpMessageDialogEvent::MainThreadCallback(void *userData)
{
	NpMessageDialogEvent *self = static_cast<NpMessageDialogEvent *>(userData);
	self->ProcessMainQueue();
}

void NpMessageDialogEvent::EntryFunction()
{
	for (;;) {
		m_subSema.Wait(NULL);
		if (IsCanceled())
			break;

		msg_api::IntrusivePtr<DialogEvent> ev;
		{
			msg_api::ScopedLock lock(&m_subMutex);
			if (m_subQueue.size() != 0) {
				ev = m_subQueue.front();
				m_subQueue.pop_front();
			}
		}

		if (ev) {
			msg_api::ScopedLock lock(&m_listenerMutex);
			for (paf::list<msg_api::IntrusivePtr<EventListener> >::iterator it = m_listeners.begin();
			     it != m_listeners.end(); ++it) {
				if ((*it)->OnEvent(ev) == 1)
					break;
			}
		}
	}

	msg_api::ScopedLock lock(&m_subMutex);
	for (paf::list<msg_api::IntrusivePtr<DialogEvent> >::iterator it = m_subQueue.begin();
	     it != m_subQueue.end(); ++it) {
		(*it)->Cancel();
	}
	m_subQueue.clear();
}

} /* namespace psm_proxy */
