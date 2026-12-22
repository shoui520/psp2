#include <appmgr.h>
#include <kernel/appmgr.h>
#include <std/string.h>
#include "app.h"
#include "command_server.h"
#include "process_manager.h"
#include "server.h"

namespace msgmw {

ProcessManager::ProcessManager(Server *server) :
	paf::thread::Thread(0x10000114, 0x8000, "SceMsgMwProcessManager", NULL), m_server(server),
	m_stop(false)
{
	m_mutex.Create("SceMsgMwProcessManager");
	m_semaphore.Create("SceMsgMwProcessManager", 0, 0x7FFFFFFF);
}

ProcessManager::~ProcessManager()
{
}

int ProcessManager::Init()
{
	Start();
	return 0;
}

void ProcessManager::Term()
{
	m_stop = true;
	Cancel();
	m_semaphore.Signal();
	Join();
}

void ProcessManager::AddSession(int appId, SceUInt64 sessionId)
{
	ScopedLock lock(&m_mutex);

	m_apps[appId].insert(sessionId);
}

void ProcessManager::RemoveSession(int appId, SceUInt64 sessionId)
{
	ScopedLock lock(&m_mutex);
	AppMap::iterator app = m_apps.find(appId);

	if (app == m_apps.end())
		return;

	app->second.erase(sessionId);
	if (app->second.size() == 0)
		m_apps.erase(app);
}

void ProcessManager::EntryFunction()
{
	StateMap known;

	for (;;) {
		SceUInt32 timeout = 32000;

		m_semaphore.Wait(&timeout);
		if (m_stop)
			break;

		StateMap current;

		{
			ScopedLock lock(&m_mutex);

			for (AppMap::iterator it = m_apps.begin(); it != m_apps.end(); ++it)
				current[it->first] = STATE_ENDED;
		}

		int activeCount = 0;

		for (StateMap::iterator it = current.begin(); it != current.end(); ++it) {
			SceAppMgrAppStatus status;
			State state = STATE_ENDED;

			sce_paf_memset(&status, 0, sizeof(status));
			if (sceAppMgrGetStatusByAppId(it->first, &status) >= 0) {
				if (status.processRunRequested) {
					if (status.activated)
						state = STATE_ACTIVE;
					else
						state = STATE_ENDED;
				} else {
					state = STATE_INACTIVE;
				}
			}
			current[it->first] = state;
			if (state == STATE_ACTIVE)
				++activeCount;

			StateMap::iterator previous = known.find(it->first);

			if (previous != known.end()) {
				if (previous->second != state) {
					known.erase(previous);
					m_server->m_commandServer->SetAppSuspended(it->first,
										   state);
				}
				known.erase(previous);
			}
		}
		SetPowerTickDisabled(activeCount);

		for (StateMap::iterator it = known.begin(); it != known.end(); ++it)
			;
		known.swap(current);
	}
}

}
