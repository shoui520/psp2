#include <std/string>
#include "directory_util.h"
#include "mw_util.h"
#include "user_session.h"
#include "user_session_power_manager.h"

namespace msgmw {

UserSessionPowerManager::UserSessionPowerManager()
	: paf::thread::Thread(0x10000114, 0x8000, "SceMsgMwUserSessionPowerManager", NULL)
{
	m_mutex.Create("SceMsgMwUserSessionPowerManager");
	m_semaphore.Create("SceMsgMwUserSessionPowerManager", 0, 0x7FFFFFFF);
	Start();
}

UserSessionPowerManager::~UserSessionPowerManager()
{
	Cancel();
	m_semaphore.Signal();
	Join();
}

void UserSessionPowerManager::StartSession(IntrusivePtr<UserSession> session)
{
	Item item;

	item.command = COMMAND_START;
	item.userId = session->m_userId;
	item.session = session;

	ScopedLock lock(&m_mutex);

	for (paf::list<Item>::iterator it = m_queue.begin(); it != m_queue.end(); ++it) {
		if (it->userId == item.userId) {
			m_queue.push_back(item);
			m_semaphore.Signal();
			return;
		}
	}
	session->Start();
}

void UserSessionPowerManager::EntryFunction()
{
	for (;;) {
		m_semaphore.Wait(NULL);
		if (IsCanceled()) {
			m_queue.clear();
			break;
		}

		Item item;
		{
			ScopedLock lock(&m_mutex);

			item = m_queue.front();
		}

		switch (item.command) {
		case COMMAND_START:
			item.session->Start();
			break;
		case COMMAND_TERM:
			item.session->Term();
			break;
		case COMMAND_REMOVE: {
			paf::string path;

			AssignFormat(&path, "/system_data/priv/messages/%08x", item.userId);
			RemoveDirectory(path, true, 0);
			break;
		}
		}

		ScopedLock lock(&m_mutex);

		m_queue.pop_front();
	}
}

}
