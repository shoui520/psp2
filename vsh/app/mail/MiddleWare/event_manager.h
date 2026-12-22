/* The thread that tells a user's listeners of what happens to the messages. */
#ifndef MAIL_MIDDLEWARE_EVENT_MANAGER_H
#define MAIL_MIDDLEWARE_EVENT_MANAGER_H

#include <stddef.h>
#include <scetypes.h>
#include <std/list>
#include <thread/thread.h>
#include "mw_sync.h"
#include "mw_types.h"

namespace msgmw {

class UserSession;

class Event : public RefObj, public HeapObj {
public:
	enum Type {
		TYPE_UNREAD_COUNT	= 3,	/* id: the number */
		TYPE_SESSION_CLOSED	= 5	/* id: the client's session */
	};

	Event(int type, SceUInt64 id, SceUInt64 arg, IntrusivePtr<RefObj> data) :
		m_type(type), m_id(id), m_arg(arg), m_data(data)
	{
	}

	virtual ~Event() {}

	int m_type;			/* +0x0C */
	SceUInt64 m_id;			/* +0x10 */
	SceUInt64 m_arg;		/* +0x18 */
	IntrusivePtr<RefObj> m_data;	/* +0x20 */
};

class EventListener : public RefObj {
public:
	virtual ~EventListener() {}

	/* 1 to keep the event from the other listeners */
	virtual int OnEvent(IntrusivePtr<Event> event) = 0;
};

class EventManager : public paf::thread::Thread, public HeapObj {
public:
	explicit EventManager(UserSession *session);
	virtual ~EventManager();

	int Init();
	void Term();

	void Enqueue(IntrusivePtr<Event> event);
	void AddListener(IntrusivePtr<EventListener> listener);
	void ClearListeners();

	virtual void EntryFunction();

private:
	UserSession *m_session;			/* +0x10 */
	Mutex m_queueMutex;			/* +0x18 */
	Semaphore m_queueSemaphore;		/* +0x40 */
	paf::list<IntrusivePtr<Event> > m_queue;	/* +0x4C */
	Mutex m_listenerMutex;			/* +0x58 */
	paf::list<IntrusivePtr<EventListener> > m_listeners;	/* +0x80 */
};

}

#endif
