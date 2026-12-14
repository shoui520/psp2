/*
 * Shared SQLite/dbutil connection manager implementation (DBManager).
 */
#include "../db_manager.h"

#include <sqlite3.h>

extern "C" int SceDbrecoveryUtility_4AB1DAA9(int errorCode, const char *name, int flag);

namespace filelist {

DBManager *DBManager::s_instance = NULL;
paf::thread::RMutex DBManager::s_lock("SceDBManagerLock", 0);

DBManager::DBManager(const DBManagerParam &param)
	: m_dbPath(param.dbPath),
	  m_recoveryName(param.recoveryName),
	  m_busyTimeout(param.busyTimeout)
{
	int res = m_connections[0].Open(m_dbPath, SQLITE_OPEN_READONLY);
	if (res != 0 && (res & 0xFFFFFF00) == static_cast<int>(DBUTIL_ERROR_SQLITE))
		SceDbrecoveryUtility_4AB1DAA9(res & 0xFF, m_recoveryName.c_str(), 1);

	m_connections[0].SetBusyTimeout(m_busyTimeout);

	dbutil::Connection::ErrorHandler handler;
	handler.callback = &DBManager::ErrorHandlerCallback;
	handler.arg = this;
	m_connections[0].SetErrorHandler(&handler);
}

DBManager::~DBManager()
{
	m_connections[0].Close();
}

SceInt32 DBManager::Initialize(const DBManagerParam &param)
{
	s_lock.Lock();
	if (s_instance == NULL)
		s_instance = new DBManager(param);
	s_lock.Unlock();
	return 0;
}

void DBManager::Finalize()
{
	s_lock.Lock();
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
	s_lock.Unlock();
}

dbutil::Connection *DBManager::GetConnection(SceInt32 index)
{
	s_lock.Lock();
	dbutil::Connection *conn = NULL;
	if (s_instance != NULL)
		conn = &s_instance->m_connections[index];
	s_lock.Unlock();
	return conn;
}

void DBManager::ErrorHandlerCallback(void *arg, int result)
{
	DBManager *self = static_cast<DBManager *>(arg);
	SceDbrecoveryUtility_4AB1DAA9(result, self->m_recoveryName.c_str(), 1);
}

} /* namespace filelist */
