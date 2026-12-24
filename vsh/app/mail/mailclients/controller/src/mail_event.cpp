/*
 * MailEvent and MailEventManager implementation (0x8103A140..0x8103AAE0).
 */
#include "controller/include/mail_event.h"
#include "controller/include/mail_plugin.h"
#include "psn_mail_main/psn_mail_plugin.h"

using namespace paf;
using namespace paf::common;
using namespace paf::thread;

namespace mail {

static inline bool operator==(intrusive_ptr<MailEventObserver> lhs,
			      intrusive_ptr<MailEventObserver> rhs)
{
	return lhs.get() == rhs.get();
}

MailEvent::MailEvent(int32_t eventId, int64_t valueA, int64_t valueB,
		     int64_t valueC, int64_t valueD, intrusive_ptr<RefObj> obj)
	: m_reserved(0)
	, m_eventId(eventId)
	, m_valueA(valueA)
	, m_valueB(valueB)
	, m_valueC(valueC)
	, m_valueD(valueD)
	, m_obj(obj)
	, m_flags(0)
	, m_result(0)
{
}

void MailEvent::Cancel()
{
	m_flags |= FLAG_CANCELED;
}

MailEventManager::MailEventManager()
	: Thread(0x10000102, 0x4000, "SceGrpMsgEventManager", NULL)
	, m_observers()
	, m_observersMutex("SceGrpMsgObservers", 0)
	, m_mainEvents()
	, m_mainEventsMutex("SceGrpMsgEventList", 0)
	, m_bgEvents()
	, m_bgEventSema("SceGrpMsgEventList", 0, 256, 0)
	, m_bgEventsMutex("SceGrpMsgEventList", 0)
{
}

MailEventManager::~MailEventManager()
{
}

int32_t MailEventManager::StartThread()
{
	return Start();
}

int32_t MailEventManager::StopThread()
{
	Cancel();
	m_bgEventSema.Release();
	Join();
	return 0;
}

void MailEventManager::AddObserver(MailEventObserver *observer)
{
	m_observersMutex.Lock();
	m_observers.push_back(intrusive_ptr<MailEventObserver>(observer));
	m_observersMutex.Unlock();
}

void MailEventManager::RemoveObserver(MailEventObserver *observer)
{
	m_observersMutex.Lock();
	m_observers.remove(intrusive_ptr<MailEventObserver>(observer));
	m_observersMutex.Unlock();
}

void MailEventManager::ClearObservers()
{
	m_observersMutex.Lock();
	m_observers.clear();
	m_observersMutex.Unlock();
}

void MailEventManager::EnqueueMainEvent(intrusive_ptr<MailEvent> event)
{
	if (PsnMailPlugin::GetInstance()->m_mailRequestMgr.m_isDbCorrupted)
		return;
	if (event.get() == NULL)
		return;

	m_mainEventsMutex.Lock();
	event->m_flags |= MailEvent::FLAG_MAIN_THREAD;
	m_mainEvents.push_back(event);
	m_mainEventsMutex.Unlock();
}

void MailEventManager::PostBgEvent(int32_t eventId, int64_t valueA, int64_t valueB,
				   int64_t valueC, int64_t valueD,
				   intrusive_ptr<RefObj> obj)
{
	intrusive_ptr<MailEvent> ev(new MailEvent(eventId, valueA, valueB, valueC, valueD, obj));
	if (ev.get() != NULL) {
		m_bgEventsMutex.Lock();
		ev->m_flags &= ~MailEvent::FLAG_MAIN_THREAD;
		m_bgEvents.push_back(ev);
		m_bgEventSema.Release();
		m_bgEventsMutex.Unlock();
	}
}

void MailEventManager::PostBgEvent(int32_t eventId, int64_t valueA, int64_t valueB,
				   intrusive_ptr<RefObj> obj)
{
	PostBgEvent(eventId, valueA, valueB, 0, 0, obj);
}

void MailEventManager::PostMainEvent(int32_t eventId, int64_t valueA, int64_t valueB,
				     int64_t valueC, int64_t valueD,
				     intrusive_ptr<RefObj> obj)
{
	intrusive_ptr<MailEvent> ev(new MailEvent(eventId, valueA, valueB, valueC, valueD, obj));
	if (ev.get() != NULL) {
		if (!PsnMailPlugin::GetInstance()->m_mailRequestMgr.m_isDbCorrupted && ev.get() != NULL) {
			m_mainEventsMutex.Lock();
			ev->m_flags |= MailEvent::FLAG_MAIN_THREAD;
			m_mainEvents.push_back(ev);
			m_mainEventsMutex.Unlock();
		}
	}
}

void MailEventManager::PostMainEvent(int32_t eventId, int64_t valueA, int64_t valueB,
				     intrusive_ptr<RefObj> obj)
{
	PostMainEvent(eventId, valueA, valueB, 0, 0, obj);
}

void MailEventManager::DispatchMainEvents()
{
	while (m_mainEvents.size() != 0) {
		m_mainEventsMutex.Lock();
		intrusive_ptr<MailEvent> ev = m_mainEvents.front();
		m_mainEvents.pop_front();
		m_mainEventsMutex.Unlock();

		list<intrusive_ptr<MailEventObserver> > snapshot;
		m_observersMutex.Lock();
		snapshot = m_observers;
		m_observersMutex.Unlock();

		for (list<intrusive_ptr<MailEventObserver> >::iterator it = snapshot.begin();
		     it != snapshot.end(); ++it) {
			if ((*it)->OnEvent(ev) == 1)
				break;
		}
	}
}

void MailEventManager::EntryFunction()
{
	while (true) {
		m_bgEventSema.Acquire();
		if (IsCanceled()) {
			m_bgEventsMutex.Lock();
			for (list<intrusive_ptr<MailEvent> >::iterator it = m_bgEvents.begin();
			     it != m_bgEvents.end(); ++it) {
				(*it)->Cancel();
			}
			m_bgEvents.clear();
			m_bgEventsMutex.Unlock();
			break;
		}

		m_bgEventsMutex.Lock();
		if (m_bgEvents.size() == 0) {
			m_bgEventsMutex.Unlock();
			continue;
		}
		intrusive_ptr<MailEvent> ev = m_bgEvents.front();
		m_bgEvents.pop_front();
		m_bgEventsMutex.Unlock();

		if (ev.get() == NULL)
			continue;

		list<intrusive_ptr<MailEventObserver> > snapshot;
		m_observersMutex.Lock();
		snapshot = m_observers;
		m_observersMutex.Unlock();

		for (list<intrusive_ptr<MailEventObserver> >::iterator it = snapshot.begin();
		     it != snapshot.end(); ++it) {
			if ((*it)->OnEvent(ev) == 1)
				break;
		}
	}
}

} /* namespace mail */
