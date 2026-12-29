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
#include <vsh/app/common/src/dbutil/record.h>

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

struct NearTableCapRequest {
	int tableId;
	int insertCount;
	int type;
	void (*onTitleDelete)(const paf::string &id);
	void (*onTitleMineDelete)(const paf::string &id);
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
	dbutil::Connection *GetConnection(int mode);
	const char *GetDbPath();
	int SetupAndMigrate();
	int Initialize(const NearDbInitParam *param);
	int Finalize();
	int EnsureTableCapacity(const NearTableCapRequest *req);
	SceInt64 ExtractRowid(SceUInt64 entryKey);
	int OpenRecordByKey(SceUInt64 entryKey, dbutil::RefPtr<dbutil::Record> *outRec);
	dbutil::RefPtr<dbutil::Record> OpenRecordByTable(int tableId, SceInt64 rowid);

private:
	int pruneTableBySql(dbutil::Connection *conn, int tableId,
			    const paf::string &selectSql, const paf::string &deleteSql,
			    int insertCount);
	int deletePlayLogForUser(dbutil::Connection *conn, int tableId,
				 dbutil::RefPtr<dbutil::Record> &rec);
	int pruneTitleMine(dbutil::Connection *conn, const NearTableCapRequest *req);
	int pruneTitle(dbutil::Connection *conn, const NearTableCapRequest *req);
	int pruneFriends(dbutil::Connection *conn, const NearTableCapRequest *req);
	int pruneUsers(dbutil::Connection *conn, const NearTableCapRequest *req);
	int prunePlayLog(dbutil::Connection *conn, const NearTableCapRequest *req);
	int pruneRankItem(dbutil::Connection *conn, const NearTableCapRequest *req);
	int pruneRank(dbutil::Connection *conn, const NearTableCapRequest *req);
	int pruneSpot(dbutil::Connection *conn, const NearTableCapRequest *req);
	int pruneLocation(dbutil::Connection *conn, const NearTableCapRequest *req);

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
