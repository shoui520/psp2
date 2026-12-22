/* The thread that follows the state of the applications that are connected. */
#ifndef MAIL_MIDDLEWARE_PROCESS_MANAGER_H
#define MAIL_MIDDLEWARE_PROCESS_MANAGER_H

#include <scetypes.h>
#include <std/map>
#include <std/set>
#include <thread/thread.h>
#include "mw_sync.h"

namespace msgmw {

class Server;

class ProcessManager : public paf::thread::Thread {
public:
	/* what an application does */
	enum State {
		STATE_ACTIVE	= 0,
		STATE_INACTIVE	= 1,
		STATE_ENDED	= 2
	};

	explicit ProcessManager(Server *server);
	virtual ~ProcessManager();

	int Init();
	void Term();

	void AddSession(int appId, SceUInt64 sessionId);
	void RemoveSession(int appId, SceUInt64 sessionId);

	virtual void EntryFunction();

private:
	typedef paf::map<int, paf::set<SceUInt64> > AppMap;
	typedef paf::map<int, State> StateMap;

	Server *m_server;		/* +0x0C */
	bool m_stop;			/* +0x10 */
	Mutex m_mutex;			/* +0x18 */
	Semaphore m_semaphore;		/* +0x40 */
	AppMap m_apps;			/* +0x4C: the sessions of each */
};

}

#endif
