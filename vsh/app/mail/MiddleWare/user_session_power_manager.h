/* The thread that wakes, ends and removes the sessions of the users. */
#ifndef MAIL_MIDDLEWARE_USER_SESSION_POWER_MANAGER_H
#define MAIL_MIDDLEWARE_USER_SESSION_POWER_MANAGER_H

#include <std/list>
#include <thread/thread.h>
#include "mw_sync.h"
#include "mw_types.h"

namespace msgmw {

class UserSession;

class UserSessionPowerManager : public paf::thread::Thread, public HeapObj {
public:
	enum Command {
		COMMAND_START	= 0,
		COMMAND_TERM	= 1,
		COMMAND_REMOVE	= 2	/* the user's data */
	};

	struct Item {
		int command;				/* +0x00 */
		int userId;				/* +0x04 */
		IntrusivePtr<UserSession> session;	/* +0x08 */
	};

	UserSessionPowerManager();
	virtual ~UserSessionPowerManager();

	/* starts the session, after what the queue still has for its user */
	void StartSession(IntrusivePtr<UserSession> session);

	virtual void EntryFunction();

private:
	Mutex m_mutex;			/* +0x10 */
	Semaphore m_semaphore;		/* +0x38 */
	paf::list<Item> m_queue;	/* +0x44 */
};

}

#endif
