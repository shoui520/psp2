/*
 * Shared Near database manager, schema migrator (v2 -> v3 -> v4 -> v5),
 * and core DB event listener (tbl_location / tbl_spot).
 */
#ifndef NEAR_DB_MANAGER_H
#define NEAR_DB_MANAGER_H

#include <scetypes.h>
#include <std/string>
#include <std/list>
#include <thread/thread.h>
#include <vsh/app/common/src/dbutil/connection.h>

#define NEAR_DB_ERROR_BUSY		((int)0x8010450E)
#define NEAR_DB_ERROR_MIGRATE_FAILED	((int)0x80104518)

namespace near_common {

struct NearDbInitParam {
	NearDbInitParam();

	int timeoutMs;
};

struct NearDbMigrateParam {
	paf::string dbPath;
	unsigned int currentVersion;
};

struct NearDbEventCallbackEntry {
	void (*callback)(const int *eventType, void *userArg);
	void *userArg;
};

class NearCoreDbEventListener : public dbutil::EventListener {
public:
	NearCoreDbEventListener();
	virtual ~NearCoreDbEventListener();

	virtual void OnCommit(dbutil::Event *event);
	virtual void OnRollback(dbutil::Event *event);
	virtual void OnChange(int type, paf::string *database, paf::string *table, SceInt64 rowid);
	virtual void OnOverflow(dbutil::Event *event);
	virtual void OnClose(dbutil::Event *event);

private:
	paf::thread::RMutex m_mutex;
	paf::list<NearDbEventCallbackEntry> m_callbacks;
	bool m_locationChanged;
	bool m_spotChanged;
};

class NearDbMigrator {
public:
	NearDbMigrator();
	~NearDbMigrator();

	int Migrate(const NearDbMigrateParam &param);

private:
	int OpenConnection(const paf::string &dbPath);

	dbutil::Connection *m_conn;
};

class NearDbManager {
public:
	static NearDbManager *GetInstance();

	~NearDbManager();

	int OpenConnection(int mode, dbutil::Connection **outConn);
	const char *GetDbPath();
	int SetupAndMigrate();
	int Initialize(const NearDbInitParam *param);
	int Finalize();

private:
	NearDbManager();

	static NearDbManager *s_instance;

	const char *m_dbName;
	dbutil::Connection *m_conn;
	paf::string m_dbPath;
	int m_timeoutMs;
	int m_reserved;
};

} /* namespace near_common */

#endif /* NEAR_DB_MANAGER_H */
