/*
 * Shared Near database manager, schema migrator (v2 -> v3 -> v4 -> v5),
 * and core DB event listener (tbl_location / tbl_spot).
 */
#include "near_db_manager.h"
#include "near_common.h"
#include "near_common_ext.h"
#include "near_db_helpers.h"

#include <std/string.h>
#include <vsh/app/common/src/dbsetup/dbsetup.h>
#include <vsh/app/common/src/dbutil/dcn_client.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>

namespace near_common {

NearDbManager *NearDbManager::s_instance = NULL;

static NearCoreDbEventListener s_coreDbEventListener;

struct MigrateStep {
	unsigned int fromVersion;
	unsigned int toVersion;
	int (*fn)(dbutil::Connection **conn);
};

static const char *const s_v3Sql[3] = {
	"DROP TRIGGER IF EXISTS tbl_user_delete_trigger;",
	"DROP TRIGGER IF EXISTS tbl_friend_delete_trigger;",
	"DROP TRIGGER IF EXISTS tbl_players_met_delete_trigger;",
};

static const char *const s_v4DropSql[1] = {
	"DROP TABLE tbl_players_met;",
};

static const char *const s_v4PreSql[3] = {
	"DELETE FROM tbl_radar_item;",
	"DELETE FROM tbl_rank WHERE type IN(4, 5);",
	"DELETE FROM tbl_rank_item WHERE type IN(4, 5);",
};

static const char *const s_v4PostSql[17] = {
	"ALTER TABLE tbl_spot ADD first_use_reason INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD auto_transition INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD reserved_int_05 INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD reserved_int_06 INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD reserved_int_07 INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD reserved_int_08 INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD reserved_int_09 INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD reserved_int_10 INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD reserved_int_11 INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD reserved_int_12 INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_spot ADD reserved_text_05 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_spot ADD reserved_text_06 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_spot ADD reserved_text_07 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_spot ADD reserved_text_08 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_status ADD item_dl_proc_name TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_radar_item ADD spot_id INTEGER DEFAULT 0;",
	"CREATE INDEX tbl_radar_item_spot_id_idx ON tbl_rank(spot_id);",
};

static const char *const s_v5Sql[38] = {
	"ALTER TABLE tbl_gift ADD multi_lang_01 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_gift ADD multi_lang_02 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_gift ADD multi_lang_03 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_gift ADD multi_lang_04 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_gift ADD multi_lang_05 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_gift ADD multi_lang_06 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_gift ADD multi_name_01 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_name_02 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_name_03 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_name_04 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_name_05 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_name_06 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_description_01 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_description_02 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_description_03 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_description_04 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_description_05 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_description_06 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_gift ADD multi_lang_flag INTEGER DEFAULT 0;",
	"ALTER TABLE tbl_send_gift ADD multi_lang_01 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_send_gift ADD multi_lang_02 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_send_gift ADD multi_lang_03 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_send_gift ADD multi_lang_04 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_send_gift ADD multi_lang_05 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_send_gift ADD multi_lang_06 INTEGER DEFAULT -1;",
	"ALTER TABLE tbl_send_gift ADD multi_name_01 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_name_02 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_name_03 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_name_04 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_name_05 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_name_06 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_description_01 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_description_02 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_description_03 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_description_04 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_description_05 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_description_06 TEXT DEFAULT NULL;",
	"ALTER TABLE tbl_send_gift ADD multi_lang_flag INTEGER DEFAULT 0;",
};

static int migrateV2ToV3(dbutil::Connection **connPtr)
{
	dbutil::Connection *conn = *connPtr;
	if (conn == NULL)
		return NEAR_COMMON_ERROR_TYPE_MISMATCH;

	paf::string sql;
	int ret = beginDbTransaction(conn, DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return ret;

	for (unsigned int i = 0; i < 3; ++i) {
		sql = s_v3Sql[i];
		logSql(sql);
		ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (ret != 0)
			break;
	}
	if (ret == 0) {
		sql = "PRAGMA user_version=3;";
		ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	}

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

static int migrateV3ToV4(dbutil::Connection **connPtr)
{
	dbutil::Connection *conn = *connPtr;
	if (conn == NULL)
		return NEAR_COMMON_ERROR_TYPE_MISMATCH;

	paf::string sql;
	int ret = beginDbTransaction(conn, DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return ret;

	for (unsigned int i = 0; i < 3; ++i) {
		sql = s_v4PreSql[i];
		logSql(sql);
		ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (ret != 0)
			goto done;
	}

	{
		dbutil::RowidResult result;
		sql = "SELECT rowid, user_id FROM tbl_players_met;";
		logSql(sql);
		ret = conn->Execute(sql, 0, NULL, &result, NULL, NULL);
		if (ret != 0)
			goto done;

		int count = (int)result.m_rowids.size();
		for (int i = 0; i < count; ++i) {
			paf::string userId("");
			dbutil::RefPtr<dbutil::Record> record;
			paf::vector<dbutil::Value> params;

			ret = result.OpenRecord(i, paf::string("user_id"), &record);
			if (ret != 0)
				goto done;

			dbutil::Value val;
			ret = record->GetValue(paf::string("user_id"), &val);
			if (ret != 0)
				goto done;

			if (val.type == SQLITE_TEXT)
				userId.assign(val.data.text, val.size);

			sql = formatString("DELETE FROM tbl_play_log WHERE user_id=?;");
			appendStringParam(params, userId);
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				goto done;
		}
	}

	for (unsigned int i = 0; i < 1; ++i) {
		sql = s_v4DropSql[i];
		logSql(sql);
		ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (ret != 0)
			goto done;
	}

	for (unsigned int i = 0; i < 17; ++i) {
		sql = s_v4PostSql[i];
		logSql(sql);
		ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (ret != 0)
			goto done;
	}

	sql = "PRAGMA user_version=4;";
	ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);

done:
	{
		int endRet = endDbTransaction(conn, ret);
		return (endRet != 0) ? endRet : ret;
	}
}

static int migrateV4ToV5(dbutil::Connection **connPtr)
{
	dbutil::Connection *conn = *connPtr;
	if (conn == NULL)
		return NEAR_COMMON_ERROR_TYPE_MISMATCH;

	paf::string sql;
	int ret = beginDbTransaction(conn, DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return ret;

	for (unsigned int i = 0; i < 38; ++i) {
		sql = s_v5Sql[i];
		logSql(sql);
		ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
		if (ret != 0)
			break;
	}
	if (ret == 0) {
		sql = "PRAGMA user_version=5;";
		ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	}

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

static const MigrateStep s_migrateSteps[3] = {
	{ 2, 3, migrateV2ToV3 },
	{ 3, 4, migrateV3ToV4 },
	{ 4, 5, migrateV4ToV5 },
};

NearDbInitParam::NearDbInitParam()
	: timeoutMs(30000)
{
}

NearCoreDbEventListener::NearCoreDbEventListener()
	: m_mutex("SceNearCoreDbEventListenerMutex", 0)
	, m_callbacks()
	, m_locationChanged(false)
	, m_spotChanged(false)
{
}

NearCoreDbEventListener::~NearCoreDbEventListener()
{
	m_callbacks.clear();
}

void NearCoreDbEventListener::OnCommit(dbutil::Event *event)
{
	(void)event;
	m_mutex.Lock();
	for (paf::list<NearDbEventCallbackEntry>::iterator it = m_callbacks.begin();
	     it != m_callbacks.end(); ++it) {
		if (m_locationChanged) {
			int eventType = 0;
			it->callback(&eventType, it->userArg);
		}
		if (m_spotChanged) {
			int eventType = 1;
			it->callback(&eventType, it->userArg);
		}
	}
	m_locationChanged = false;
	m_spotChanged = false;
	m_mutex.Unlock();
}

void NearCoreDbEventListener::OnRollback(dbutil::Event *event)
{
	(void)event;
	m_spotChanged = false;
	m_locationChanged = false;
}

void NearCoreDbEventListener::OnChange(int type, paf::string *database, paf::string *table,
				       SceInt64 rowid)
{
	(void)type;
	(void)database;
	(void)rowid;
	m_mutex.Lock();
	const char *name = table->c_str();
	if (name[0] == 't' && sce_paf_strcmp(name, "tbl_location") == 0)
		m_locationChanged = true;
	if (name[0] == 't' && sce_paf_strcmp(name, "tbl_spot") == 0)
		m_spotChanged = true;
	m_mutex.Unlock();
}

void NearCoreDbEventListener::OnOverflow(dbutil::Event *event)
{
	(void)event;
}

void NearCoreDbEventListener::OnClose(dbutil::Event *event)
{
	(void)event;
}

NearDbMigrator::NearDbMigrator()
	: m_conn(NULL)
{
}

NearDbMigrator::~NearDbMigrator()
{
	if (m_conn != NULL) {
		delete m_conn;
		m_conn = NULL;
	}
}

int NearDbMigrator::OpenConnection(const paf::string &dbPath)
{
	int ret = 0;
	if (m_conn == NULL) {
		m_conn = new dbutil::Connection();
		if (m_conn != NULL) {
			ret = m_conn->Open(dbPath, 0x10000006);
			if (ret == 0) {
				ret = m_conn->SetBusyTimeout(10000);
				if (ret == 0)
					return 0;
			}
		} else {
			ret = NEAR_COMMON_ERROR_OUT_OF_MEMORY;
		}
		if (m_conn != NULL) {
			m_conn->Close();
			delete m_conn;
			m_conn = NULL;
		}
	}
	return ret;
}

int NearDbMigrator::Migrate(const NearDbMigrateParam &param)
{
	unsigned int idx = 0;
	while (idx < 3 && s_migrateSteps[idx].fromVersion != param.currentVersion)
		++idx;
	if (idx >= 3) {
		int err = NEAR_COMMON_ERROR_TYPE_MISMATCH;
		if (m_conn != NULL) {
			int closeRet = m_conn->Close();
			delete m_conn;
			m_conn = NULL;
			if (closeRet != 0)
				return closeRet;
		}
		return err;
	}

	int ret = OpenConnection(param.dbPath);
	if (ret != 0)
		return ret;

	ret = beginDbTransaction(m_conn, DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return ret;

	dbutil::Connection *conn = m_conn;
	for (; idx < 3; ++idx) {
		ret = s_migrateSteps[idx].fn(&conn);
		if (ret != 0)
			break;
	}

	int endRet = endDbTransaction(m_conn, ret);
	if (endRet != 0)
		return endRet;

	if (m_conn != NULL) {
		int closeRet = m_conn->Close();
		delete m_conn;
		m_conn = NULL;
		if (closeRet != 0)
			return closeRet;
	}
	return ret;
}

NearDbManager::NearDbManager()
	: m_dbName("main")
	, m_conn(NULL)
	, m_dbPath()
	, m_reserved(0)
{
	m_dbPath.clear();
}

NearDbManager *NearDbManager::GetInstance()
{
	if (s_instance == NULL)
		s_instance = new NearDbManager();
	return s_instance;
}

NearDbManager::~NearDbManager()
{
	s_instance = NULL;
}

int NearDbManager::OpenConnection(int mode, dbutil::Connection **outConn)
{
	if (mode >= 17)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	if (m_conn != NULL) {
		*outConn = m_conn;
		return 0;
	}

	int ret = 0;
	m_conn = new dbutil::Connection();
	if (m_conn != NULL) {
		*outConn = m_conn;
		paf::string dbPath;
		ret = AppDataMount::GetInstance()->GetMountPoint(&dbPath);
		if (ret == 0) {
			dbPath += "db/near.db";
			ret = m_conn->Open(dbPath, 0x10000006);
			if (ret == 0)
				ret = m_conn->SetBusyTimeout(10000);
		}
		if (ret == 0)
			return 0;
	} else {
		ret = NEAR_COMMON_ERROR_OUT_OF_MEMORY;
	}

	if (m_conn != NULL) {
		delete m_conn;
		m_conn = NULL;
	}
	*outConn = NULL;
	return ret;
}

const char *NearDbManager::GetDbPath()
{
	if (m_dbPath.empty()) {
		if (AppDataMount::GetInstance()->GetMountPoint(&m_dbPath) != 0)
			return NULL;
		m_dbPath += "db/near.db";
	}
	return m_dbPath.c_str();
}

int NearDbManager::SetupAndMigrate()
{
	DbSetupParam param;
	param.id = 0;
	param.path = NULL;
	param.initialPath = NULL;
	param.copyFlags = 6;
	param.dirMode = 262;
	param.alignPad = 0;
	param.optionalParam = 0;
	param.optionalFlags = 0;
	param.tailPad = 0;
	param.option = 0;

	paf::string dbPath(GetDbPath());
	param.path = dbPath.c_str();
	param.initialPath = "vs0:vsh/common/mms/db_template/near.db";

	int ret = 0;
	DbSetupResult result;
	for (int elapsed = 0; m_timeoutMs < 0 || elapsed < m_timeoutMs; elapsed += 200) {
		ret = SceDbSetup_C148251E(&param, &result);
		if (ret == 0)
			return 0;
		if (ret == SQLITE_BUSY) {
			ret = NEAR_DB_ERROR_BUSY;
			paf::thread::Sleep(200);
		} else if (ret == (int)0x80105D05) {
			NearDbMigrator migrator;
			NearDbMigrateParam migParam;
			migParam.dbPath = dbPath;
			migParam.currentVersion = result.version;
			ret = migrator.Migrate(migParam);
			if (ret != 0)
				ret = NEAR_DB_ERROR_MIGRATE_FAILED;
			return ret;
		} else {
			return ret;
		}
	}
	return ret;
}

int NearDbManager::Initialize(const NearDbInitParam *param)
{
	m_timeoutMs = param->timeoutMs;

	paf::string dbPath(GetDbPath());
	int ret = SetupAndMigrate();
	if (ret != 0)
		return ret;

	ret = dbutil::DCNClient::Initialize(NULL);
	if (ret != 0)
		return ret;

	dbutil::Connection *conn = NULL;
	ret = OpenConnection(1, &conn);
	if (ret != 0)
		return ret;

	return conn->AddListener(&s_coreDbEventListener);
}

int NearDbManager::Finalize()
{
	if (m_conn != NULL) {
		m_conn->RemoveListener(&s_coreDbEventListener);
		m_conn->Close();
		delete m_conn;
		m_conn = NULL;
	}
	return dbutil::DCNClient::Finalize(false);
}

} /* namespace near_common */
