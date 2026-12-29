/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): SQLite/dbutil 2-connection manager.
 */
#include <stddef.h>
#include <stdint.h>
#include <sqlite3.h>
#include <std/new>
#include <std/string>
#include <dbutil/connection.h>
#include <dbutil/rowid_result.h>
#include "panorama_db_manager.h"

extern "C" int SceDbrecoveryUtility_4AB1DAA9(int errorCode, const char *name, int flag);

#define PANORAMA_DB_OPEN_WRITE_FLAGS	0x10000002

PanoramaDbManager *PanoramaDbManager::s_instance = NULL;
paf::thread::RMutex PanoramaDbManager::s_lock("ScePanoramaDBManagerLock", 0);

int PanoramaDbManager::OpenConnection(dbutil::Connection *conn, int flags)
{
	int res = conn->Open(m_dbPath, flags);

	if (res != 0 && (res & 0xFFFFFF00) == static_cast<int>(DBUTIL_ERROR_SQLITE))
		SceDbrecoveryUtility_4AB1DAA9(res & 0xFF, m_recoveryName.c_str(), 1);

	conn->SetBusyTimeout(m_busyTimeout);

	dbutil::RowidResult result;
	paf::string pragma("pragma journal_mode=MEMORY;");

	conn->Execute(pragma, 0, NULL, &result, NULL, NULL);

	dbutil::Connection::ErrorHandler handler(PanoramaDbManager::ErrorHandlerCallback, this);

	return conn->SetErrorHandler(&handler);
}

PanoramaDbManager::PanoramaDbManager(const PanoramaDbManagerParam &param)
	: m_dbPath(param.dbPath),
	  m_recoveryName(param.recoveryName),
	  m_busyTimeout(param.busyTimeout)
{
	OpenConnection(&m_connections[0], SQLITE_OPEN_READONLY);
	OpenConnection(&m_connections[1], PANORAMA_DB_OPEN_WRITE_FLAGS);
}

PanoramaDbManager::~PanoramaDbManager()
{
	m_connections[0].Close();
	m_connections[1].Close();
}

SceInt32 PanoramaDbManager::Initialize(const PanoramaDbManagerParam &param)
{
	s_lock.Lock();
	if (s_instance == NULL)
		s_instance = new PanoramaDbManager(param);
	s_lock.Unlock();
	return 0;
}

void PanoramaDbManager::Finalize()
{
	s_lock.Lock();
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
	s_lock.Unlock();
}

dbutil::Connection *PanoramaDbManager::GetConnection(SceInt32 index)
{
	s_lock.Lock();
	dbutil::Connection *conn = NULL;

	if (s_instance != NULL)
		conn = &s_instance->m_connections[index];
	s_lock.Unlock();
	return conn;
}

int PanoramaContentConfirmationJobItem::Run()
{
	dbutil::Connection *conn = PanoramaDbManager::GetConnection(0);
	paf::string sql("SELECT count(*) FROM tbl_VPContent");
	dbutil::RowidResult result;
	int ret = conn->Execute(sql, 0, NULL, &result, NULL, NULL);

	m_count = (ret == 0) ? (int)result.GetRowid(0) : 0;
	return ret;
}

void PanoramaDbManager::ErrorHandlerCallback(void *arg, int result)
{
	PanoramaDbManager *self = static_cast<PanoramaDbManager *>(arg);

	SceDbrecoveryUtility_4AB1DAA9(result, self->m_recoveryName.c_str(), 1);
}
