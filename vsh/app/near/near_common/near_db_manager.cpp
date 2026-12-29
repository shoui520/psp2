/*
 * Shared Near database manager (the schema migrator and the core DB event listener are in
 * near_db_migrator.cpp)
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

NearDbInitParam::NearDbInitParam()
	: timeoutMs(30000)
{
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

dbutil::Connection *NearDbManager::GetConnection(int mode)
{
	dbutil::Connection *conn = NULL;
	OpenConnection(mode, &conn);
	return conn;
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

/* 0x8107b904 */
static const int kNearTableRowCaps[17] = {
	5, 300, 150, 4, 3200, 1500, 2000, 300,
	100, 0, 200, 300, 1, 500, 200, 1, 50
};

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

/* 0x8101dbe8 */
int NearDbManager::pruneTitleMine(dbutil::Connection *conn, const NearTableCapRequest *req)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	dbutil::RowidResult res;
	paf::string sql("SELECT ROWID FROM tbl_title_mine ORDER BY last_play_time ASC, reserved_text_01 ASC;");
	int ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int avail = kNearTableRowCaps[req->tableId] - res.m_rowCount;
		int count = req->insertCount;
		if (avail >= count || count == avail)
			return 0;

		int delCount = count - avail;
		dbutil::RefPtr<dbutil::Record> rec;
		paf::vector<dbutil::Value> params;
		paf::string id;
		for (int i = 0; i < delCount; ++i) {
			SceInt64 rowid = res.GetRowid(i);
			paf::string cols("id");
			ret = res.OpenRecord(i, cols, &rec);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "id", &id);
			if (ret != 0)
				break;
			if (req->onTitleMineDelete != NULL)
				req->onTitleMineDelete(id);
			params.clear();
			sql = "DELETE FROM tbl_title_mine WHERE ROWID=?;";
			appendUInt64Param(params, (SceUInt64)rowid);
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				break;
		}
	}
	return ret;
}

/* 0x8101ddd2 */
int NearDbManager::pruneTitle(dbutil::Connection *conn, const NearTableCapRequest *req)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	dbutil::RowidResult res;
	paf::string sql("SELECT ROWID FROM tbl_title ORDER BY encounter_time ASC;");
	int ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int avail = kNearTableRowCaps[req->tableId] - res.m_rowCount;
		int count = req->insertCount;
		if (avail >= count || count == avail)
			return 0;

		int delCount = count - avail;
		dbutil::RefPtr<dbutil::Record> rec;
		paf::vector<dbutil::Value> params;
		paf::string id;
		for (int i = 0; i < delCount; ++i) {
			SceInt64 rowid = res.GetRowid(i);
			paf::string cols("id");
			ret = res.OpenRecord(i, cols, &rec);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "id", &id);
			if (ret != 0)
				break;
			if (req->onTitleDelete != NULL)
				req->onTitleDelete(id);
			params.clear();
			sql = "DELETE FROM tbl_title WHERE ROWID=?;";
			appendUInt64Param(params, (SceUInt64)rowid);
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				break;
		}
	}
	return ret;
}

/* 0x8101dfbc */
int NearDbManager::deletePlayLogForUser(dbutil::Connection *conn, int tableId,
					dbutil::RefPtr<dbutil::Record> &rec)
{
	(void)tableId;
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string userId;
	int ret = getRecordString(rec, "user_id", &userId);
	if (ret == 0) {
		paf::string sql("DELETE FROM tbl_play_log WHERE user_id=?;");
		paf::vector<dbutil::Value> params;
		appendStringParam(params, userId);
		logSqlWithParams(sql, params);
		ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	}
	return ret;
}

/* 0x8101e09a */
int NearDbManager::pruneFriends(dbutil::Connection *conn, const NearTableCapRequest *req)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	dbutil::RowidResult res;
	paf::string sql("SELECT ROWID FROM tbl_friend ORDER BY update_time ASC;");
	int ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int avail = kNearTableRowCaps[req->tableId] - res.m_rowCount;
		int count = req->insertCount;
		if (avail >= count || count == avail)
			return 0;

		int delCount = count - avail;
		dbutil::RefPtr<dbutil::Record> rec;
		paf::vector<dbutil::Value> params;
		for (int i = 0; i < delCount; ++i) {
			SceInt64 rowid = res.GetRowid(i);
			paf::string cols("user_id");
			ret = res.OpenRecord(i, cols, &rec);
			if (ret != 0)
				break;
			ret = deletePlayLogForUser(conn, 8, rec);
			if (ret != 0)
				break;
			params.clear();
			sql = "DELETE FROM tbl_friend WHERE ROWID=?;";
			appendUInt64Param(params, (SceUInt64)rowid);
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				break;
		}
	}
	return ret;
}

/* 0x8101e25e */
int NearDbManager::pruneUsers(dbutil::Connection *conn, const NearTableCapRequest *req)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	dbutil::RowidResult res;
	paf::string sql("SELECT ROWID FROM tbl_user ORDER BY update_time, number_of_encounters, encounter_time ASC;");
	int ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int avail = kNearTableRowCaps[req->tableId] - res.m_rowCount;
		int count = req->insertCount;
		if (avail >= count || count == avail)
			return 0;

		int delCount = count - avail;
		dbutil::RefPtr<dbutil::Record> rec;
		paf::vector<dbutil::Value> params;
		for (int i = 0; i < delCount; ++i) {
			SceInt64 rowid = res.GetRowid(i);
			paf::string cols("user_id");
			ret = res.OpenRecord(i, cols, &rec);
			if (ret != 0)
				break;
			ret = deletePlayLogForUser(conn, 7, rec);
			if (ret != 0)
				break;
			params.clear();
			sql = "DELETE FROM tbl_user WHERE ROWID=?;";
			appendUInt64Param(params, (SceUInt64)rowid);
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				break;
		}
	}
	return ret;
}

/* 0x8101e422 */
int NearDbManager::pruneTableBySql(dbutil::Connection *conn, int tableId,
				   const paf::string &selectSql, const paf::string &deleteSql,
				   int insertCount)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	dbutil::RowidResult res;
	paf::vector<dbutil::Value> params;
	logSqlWithParams(selectSql, params);
	int ret = conn->Execute(selectSql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int avail = kNearTableRowCaps[tableId] - res.m_rowCount;
		int delCount = insertCount - avail;
		if (avail >= insertCount || delCount == 0)
			return 0;

		params.clear();
		appendIntParam(params, delCount);
		logSqlWithParams(deleteSql, params);
		ret = conn->Execute(deleteSql, (int)params.size(), &params[0], NULL, NULL, NULL);
	}
	return ret;
}

/* 0x8101e50a */
int NearDbManager::prunePlayLog(dbutil::Connection *conn, const NearTableCapRequest *req)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string selectSql("SELECT ROWID FROM tbl_play_log;");
	paf::string deleteSql("DELETE FROM tbl_play_log ORDER BY last_play_time ASC, level ASC LIMIT ?;");
	return pruneTableBySql(conn, req->tableId, selectSql, deleteSql, req->insertCount);
}

/* 0x8101e628 */
int NearDbManager::pruneRankItem(dbutil::Connection *conn, const NearTableCapRequest *req)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	dbutil::RowidResult res;
	paf::string sql;
	paf::vector<dbutil::Value> params;

	if (req->type >= 0 && req->type <= 1) {
		sql = "SELECT ROWID FROM tbl_rank_item WHERE type=?;";
		appendIntParam(params, req->type);
		int ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;

		int avail = 1500 - res.m_rowCount;
		if (avail >= req->insertCount || req->insertCount + res.m_rowCount == 1500)
			return 0;

		int delCount = req->insertCount + res.m_rowCount - 1500;
		params.clear();
		sql = "DELETE FROM tbl_rank_item WHERE type=? ORDER BY spot_id ASC, rank DESC LIMIT ?;";
		appendIntParam(params, req->type);
		appendIntParam(params, delCount);
		return conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	}
	if (req->type >= 2 && req->type <= 3) {
		sql = "DELETE FROM tbl_rank_item WHERE type=?;";
		appendIntParam(params, req->type);
		return conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	}
	return (int)0x80104506;
}

/* 0x8101e7c4 */
int NearDbManager::pruneRank(dbutil::Connection *conn, const NearTableCapRequest *req)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string sql("DELETE FROM tbl_rank WHERE type=?;");
	paf::vector<dbutil::Value> params;
	appendIntParam(params, req->type);
	logSqlWithParams(sql, params);
	return conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
}

/* 0x8101e87a */
int NearDbManager::pruneSpot(dbutil::Connection *conn, const NearTableCapRequest *req)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string sql("SELECT ROWID FROM tbl_spot ORDER BY record_time ASC;");
	dbutil::RowidResult res;
	paf::vector<dbutil::Value> params;
	logSqlWithParams(sql, params);
	int ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		int avail = kNearTableRowCaps[req->tableId] - res.m_rowCount;
		int count = req->insertCount;
		if (avail >= count || count == avail)
			return 0;

		int delCount = count - avail;
		for (int i = 0; i < delCount; ++i) {
			SceInt64 rowid = res.GetRowid(i);

			params.clear();
			sql = "DELETE FROM tbl_rank_item WHERE spot_id=? AND (type=? OR type=?);";
			appendUInt64Param(params, (SceUInt64)rowid);
			appendIntParam(params, 0);
			appendIntParam(params, 1);
			logSqlWithParams(sql, params);
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				break;

			params.clear();
			sql = "DELETE FROM tbl_radar_item WHERE spot_id=?;";
			appendUInt64Param(params, (SceUInt64)rowid);
			logSqlWithParams(sql, params);
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				break;

			params.clear();
			sql = "DELETE FROM tbl_spot WHERE ROWID=?;";
			appendUInt64Param(params, (SceUInt64)rowid);
			logSqlWithParams(sql, params);
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				break;
		}
	}
	return ret;
}

/* 0x8101eaa6 */
int NearDbManager::pruneLocation(dbutil::Connection *conn, const NearTableCapRequest *req)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string selectSql("SELECT ROWID FROM tbl_location;");
	paf::string deleteSql("DELETE FROM tbl_location ORDER BY record_time ASC LIMIT ?;");
	return pruneTableBySql(conn, req->tableId, selectSql, deleteSql, req->insertCount);
}

/* 0x8101eb9e */
int NearDbManager::EnsureTableCapacity(const NearTableCapRequest *req)
{
	if (req->insertCount <= 0)
		return 0;

	dbutil::Connection *conn = NULL;
	OpenConnection(req->tableId, &conn);
	if (conn == NULL)
		return NEAR_COMMON_ERROR_TYPE_MISMATCH;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	switch (req->tableId) {
	case 1:
		ret = pruneLocation(conn, req);
		break;
	case 2:
		ret = pruneSpot(conn, req);
		break;
	case 3:
		ret = pruneRank(conn, req);
		break;
	case 4:
		ret = pruneRankItem(conn, req);
		break;
	case 5: {
		paf::string sql("DELETE FROM tbl_radar_item;");
		ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
		break;
	}
	case 6:
		ret = prunePlayLog(conn, req);
		break;
	case 7:
		ret = pruneUsers(conn, req);
		break;
	case 8:
		ret = pruneFriends(conn, req);
		break;
	case 11:
		ret = pruneTitle(conn, req);
		break;
	case 12: {
		paf::string sql("DELETE FROM tbl_title_profile;");
		ret = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
		break;
	}
	case 13:
		ret = pruneTitleMine(conn, req);
		break;
	case 14:
		ret = (int)0x80104506;
		break;
	default:
		break;
	}

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x8101d83e */
SceInt64 NearDbManager::ExtractRowid(SceUInt64 entryKey)
{
	return (SceInt64)(entryKey & 0xFFFFFFFFFFFFULL);
}

/* 0x8101d860 */
int NearDbManager::OpenRecordByKey(SceUInt64 entryKey, dbutil::RefPtr<dbutil::Record> *outRec)
{
	static const char *const kTableNames[17] = {
		"tbl_privacy_area", "tbl_location", "tbl_spot", "tbl_rank",
		"tbl_rank_item", "tbl_radar_item", "tbl_play_log", "tbl_user",
		"tbl_friend", "tbl_players_met", "tbl_play_log", "tbl_title",
		"tbl_title_profile", "tbl_title_mine", "tbl_gift", "tbl_status",
		"tbl_send_gift"
	};

	if (outRec == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	int tableId = (int)((entryKey >> 56) & 0x7Fu);
	SceInt64 rowid = (SceInt64)(entryKey & 0xFFFFFFFFFFFFULL);
	if (tableId < 0 || tableId >= 17)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	dbutil::Connection *conn = NULL;
	OpenConnection(tableId, &conn);
	if (conn == NULL)
		return NEAR_COMMON_ERROR_TYPE_MISMATCH;

	paf::string tableName(kTableNames[tableId]);
	paf::string dbName(m_dbName);
	paf::string cols("*");
	dbutil::RefPtr<dbutil::Record> rec;
	int ret = conn->OpenRecord(dbName, tableName, rowid, cols, &rec);
	if (ret != 0) {
		*outRec = dbutil::RefPtr<dbutil::Record>();
		return ret;
	}
	*outRec = rec;
	return 0;
}

/* 0x8101da3c */
dbutil::RefPtr<dbutil::Record> NearDbManager::OpenRecordByTable(int tableId, SceInt64 rowid)
{
	static const char *const kTableNames[17] = {
		"tbl_privacy_area", "tbl_location", "tbl_spot", "tbl_rank",
		"tbl_rank_item", "tbl_radar_item", "tbl_play_log", "tbl_user",
		"tbl_friend", "tbl_players_met", "tbl_play_log", "tbl_title",
		"tbl_title_profile", "tbl_title_mine", "tbl_gift", "tbl_status",
		"tbl_send_gift"
	};

	paf::string tableName(kTableNames[tableId]);
	dbutil::Connection *conn = NULL;
	OpenConnection(tableId, &conn);
	if (conn != NULL) {
		dbutil::RefPtr<dbutil::Record> rec;
		if (conn->OpenRecord(paf::string(m_dbName), tableName, rowid, paf::string("*"), &rec) == 0)
			return rec;
	}
	return dbutil::RefPtr<dbutil::Record>();
}

} /* namespace near_common */
