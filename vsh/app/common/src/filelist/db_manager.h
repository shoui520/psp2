/*
 * Shared SQLite/dbutil connection manager for VSH media import dialogs
 * (SceDBManagerLock singleton managing dbutil::Connection + dbrecovery reporting).
 */
#ifndef VSH_APP_COMMON_FILELIST_DB_MANAGER_H
#define VSH_APP_COMMON_FILELIST_DB_MANAGER_H

#include <scetypes.h>
#include <std/string>
#include <thread/thread.h>
#include "dbutil/connection.h"

namespace filelist {

struct DBManagerParam {
	paf::string dbPath;
	paf::string recoveryName;
	SceInt32 busyTimeout;
};

class DBManager {
public:
	explicit DBManager(const DBManagerParam &param);
	virtual ~DBManager();

	static SceInt32 Initialize(const DBManagerParam &param);
	static void Finalize();
	static dbutil::Connection *GetConnection(SceInt32 index);

private:
	static void ErrorHandlerCallback(void *arg, int result);

	static DBManager *s_instance;
	static paf::thread::RMutex s_lock;

	paf::string m_dbPath;
	paf::string m_recoveryName;
	SceInt32 m_busyTimeout;
	dbutil::Connection m_connections[1];
};

} /* namespace filelist */

#endif /* VSH_APP_COMMON_FILELIST_DB_MANAGER_H */
