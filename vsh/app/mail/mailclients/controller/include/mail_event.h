/*
 * MailEvent, MailEventObserver, and MailEventManager (SceGrpMsgEventManager).
 * Covers 0x8103A140..0x8103AAE0 in vs0:app/NPXS10014/eboot.bin.
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_MAIL_EVENT_H
#define VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_MAIL_EVENT_H

#include <common/ref_obj.h>
#include <std/memory>
#include <thread/thread.h>
#include <std/list>
#include "common/include/mail_types.h"

namespace mail {

class MailEvent : public paf::common::RefObj {
public:
	enum Flag {
		FLAG_CANCELED    = 0x00000002,
		FLAG_MAIN_THREAD = 0x10000000
	};

	MailEvent(int32_t eventId, int64_t valueA, int64_t valueB,
		  int64_t valueC, int64_t valueD,
		  paf::intrusive_ptr<paf::common::RefObj> obj);
	virtual ~MailEvent() {}

	void Cancel();
	paf::intrusive_ptr<paf::common::RefObj> GetObj() { return m_obj; }

	uint32_t m_reserved;					/* +0x08 */
	int32_t m_eventId;					/* +0x0C */
	int64_t m_valueA;					/* +0x10 */
	int64_t m_valueB;					/* +0x18 */
	int64_t m_valueC;					/* +0x20 */
	int64_t m_valueD;					/* +0x28 */
	paf::intrusive_ptr<paf::common::RefObj> m_obj;		/* +0x30 */
	uint32_t m_flags;					/* +0x34 */
	uint32_t m_result;					/* +0x38 */
};

class MailEventObserver : public paf::common::RefObj {
public:
	virtual ~MailEventObserver() {}
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event) = 0;
};

class MailEventManager : public paf::thread::Thread {
public:
	MailEventManager();
	virtual ~MailEventManager();

	int32_t StartThread();
	int32_t StopThread();
	void AddObserver(MailEventObserver *observer);
	void RemoveObserver(MailEventObserver *observer);
	void ClearObservers();

	void EnqueueMainEvent(paf::intrusive_ptr<MailEvent> event);
	void PostBgEvent(int32_t eventId, int64_t valueA, int64_t valueB,
			 int64_t valueC, int64_t valueD,
			 paf::intrusive_ptr<paf::common::RefObj> obj);
	void PostBgEvent(int32_t eventId, int64_t valueA, int64_t valueB,
			 paf::intrusive_ptr<paf::common::RefObj> obj);
	void PostMainEvent(int32_t eventId, int64_t valueA, int64_t valueB,
			   int64_t valueC, int64_t valueD,
			   paf::intrusive_ptr<paf::common::RefObj> obj);
	void PostMainEvent(int32_t eventId, int64_t valueA, int64_t valueB,
			   paf::intrusive_ptr<paf::common::RefObj> obj);

	void DispatchMainEvents();
	virtual void EntryFunction();

private:
	paf::list<paf::intrusive_ptr<MailEventObserver> > m_observers;	/* +0x0C */
	paf::thread::Mutex m_observersMutex;				/* +0x18 */
	paf::list<paf::intrusive_ptr<MailEvent> > m_mainEvents;		/* +0x38 */
	paf::thread::Mutex m_mainEventsMutex;				/* +0x48 */
	paf::list<paf::intrusive_ptr<MailEvent> > m_bgEvents;		/* +0x68 */
	paf::thread::Semaphore m_bgEventSema;				/* +0x74 */
	paf::thread::Mutex m_bgEventsMutex;				/* +0x78 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_CONTROLLER_MAIL_EVENT_H */
