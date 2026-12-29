/*
 * GeoDataSearchOpHandler: executes read-only queries against Near's SQLite DB
 * tables and returns packed 64-bit (tableId << 48 | rowid) entries.
 * Reimplemented from NPXS10025 W10-W12 (0x81012ae0..0x8101b312).
 */
#include "geo_data_search_op.h"
#include "near_lists_mgr.h"
#include "near_server_api.h"

#include <rtc/rtc.h>
#include <std/list>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include <vsh/app/common/src/dbutil/statement.h>
#include "../auto_location/location_recorder.h"
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_db_manager.h"

using namespace near_common;

struct NearLocationRecord {
	int rowid;
	int recordType;
	bool isPrivate;
	float latitude;
	float longitude;
	SceUInt64 entryKey;
	SceRtcTick recordTime;
};

static SceInt64 extractRowid(SceUInt64 entryKey)
{
	return (SceInt64)(entryKey & 0xFFFFFFFFFFFFULL);
}

/* 0x81012ae0 */
GeoDataSearchOpHandler::GeoDataSearchOpHandler()
	: m_dbMgr(NULL)
	, m_serverApi(NULL)
	, m_activeHttp(NULL)
	, m_reserved(0)
	, m_queryType(0)
	, m_mutex("GeoDataSearchOpHandlerMutex", 0)
{
	m_count = 1;
}

/* 0x81012b20 / 0x81012b5e */
GeoDataSearchOpHandler::~GeoDataSearchOpHandler()
{
	sceKernelDeleteLwMutex(&m_lwMutex);
	m_activeHttp = NULL;
	m_reserved = 0;
	m_dbMgr = NULL;
	m_serverApi = NULL;
}

/* 0x8101b16a */
int GeoDataSearchOpHandler::Execute(void *query)
{
	if (query == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	NearPlaylogQuery *q = static_cast<NearPlaylogQuery *>(query);
	m_isRunning = 1;
	m_queryType = q->queryType;

	switch (q->queryType) {
	case 0:
	case 1:
		m_tableType = 0;
		return queryPrivacyArea(q);
	case 2:
	case 3:
	case 4:
		m_tableType = 2;
		return querySpot(q);
	case 5:
		m_tableType = 1;
		return searchLocations(q);
	case 6:
		m_tableType = 1;
		return queryLocation(q);
	case 7:
	case 8:
	case 9:
	case 10:
		m_tableType = 3;
		return queryRank(q);
	case 11:
		m_tableType = 4;
		return queryRankByRowid(q);
	case 12:
		m_tableType = 6;
		return queryPlayLogFriends(q);
	case 13:
		m_tableType = 5;
		return searchNeighborsAndInsert(q);
	case 14:
		m_tableType = 5;
		return queryRadarItem(q);
	case 15:
		m_tableType = 5;
		return refreshRadarUser(q);
	case 16:
		m_tableType = 13;
		return syncTitleMine(q);
	case 17:
	case 18:
	case 19:
		m_tableType = 13;
		return queryTitleMineFiltered(q);
	case 20:
		m_tableType = 11;
		return queryTitle(q);
	case 21:
		m_tableType = 12;
		if (q->filterMode != 2)
			return NEAR_CORE_ERR_INVALID_ARG;
		return executeTitleProfileQuery(q);
	case 22:
		m_tableType = 15;
		return queryStatus(q);
	case 23:
		m_tableType = 10;
		return 0;
	case 24:
	case 25:
	case 26:
	case 27:
		m_tableType = 14;
		return queryGiftList(q);
	default:
		return (int)0x80104506;
	}
}

/* 0x8101b298 */
int GeoDataSearchOpHandler::StartQuery(void *query)
{
	int ret = NearQueryOpBase::StartQuery(query);
	if (ret != 0)
		return ret;

	switch (m_queryType) {
	case 0:
	case 1:
	case 2:
	case 3:
	case 4:
	case 6:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
	case 13:
	case 14:
	case 15:
	case 16:
	case 17:
	case 18:
	case 19:
	case 20:
	case 21:
	case 22:
	case 23:
	case 24:
	case 25:
	case 26:
	case 27:
		m_mutex.Lock();
		if (m_activeHttp != NULL) {
			NearServerApi *api = static_cast<NearServerApi *>(m_serverApi);
			ret = api->Abort(m_activeHttp);
			if (ret != 0) {
				m_mutex.Unlock();
				return ret;
			}
		}
		m_mutex.Unlock();
		return 0;
	case 5:
		return m_locRecorder.Cancel();
	default:
		return (int)0x80104506;
	}
}

/* 0x81012ba2 */
int GeoDataSearchOpHandler::Init(NearDbManager *dbMgr, void *serverApi)
{
	if (dbMgr == NULL || serverApi == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	m_dbMgr = dbMgr;
	m_serverApi = serverApi;
	if (sceKernelCreateLwMutex(&m_lwMutex, "SceNearCoreGeoDataSearchOpHandlerMutex",
				   0, 0, NULL) != 0)
		return NEAR_CORE_ERR_FAILED;
	return 0;
}

/* 0x810131f6 */
int GeoDataSearchOpHandler::execSql(int tableId, const char *sql, dbutil::RowidResult *res)
{
	if (sql == NULL || res == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (m_dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::Connection *conn = m_dbMgr->GetConnection(tableId);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sqlStr(sql);
	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	int execRet = conn->Execute(sqlStr, 0, NULL, res, NULL, NULL);
	int endRet = endDbTransaction(conn, execRet);
	return (endRet != 0) ? endRet : execRet;
}

int GeoDataSearchOpHandler::execSqlParams(int tableId, const paf::string &sql,
					  const paf::vector<dbutil::Value> &params,
					  dbutil::RowidResult *res)
{
	if (params.empty())
		return execSql(tableId, sql.c_str(), res);
	if (m_dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::Connection *conn = m_dbMgr->GetConnection(tableId);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	logSqlWithParams(sql, params);
	int execRet = conn->Execute(sql, (int)params.size(), &params[0], res, NULL, NULL);
	int endRet = endDbTransaction(conn, execRet);
	return (endRet != 0) ? endRet : execRet;
}

/* 0x810132e8 */
int GeoDataSearchOpHandler::updatePrivacyFlags(paf::vector<NearLocationRecord> *records,
					       int *outPublicCount)
{
	*outPublicCount = 0;
	paf::string sql;
	dbutil::RowidResult res;

	if (nearGetTableName(0) == NULL)
		return NEAR_CORE_ERR_FAILED;

	sql = "SELECT rowid, latitude, longitude FROM tbl_privacy_area WHERE set_flag = 1;";
	logSql(sql);

	int ret = execSql(0, sql.c_str(), &res);
	if (ret != 0)
		return ret;

	for (int i = 0; i < res.m_rowCount; ++i) {
		dbutil::RefPtr<dbutil::Record> rec;
		paf::string cols("latitude, longitude");
		ret = res.OpenRecord(i, cols, &rec);
		if (ret != 0)
			return ret;

		SceLocationLocationInfo area;
		ret = getRecordDouble(rec, "latitude", &area.latitude);
		if (ret != 0)
			return ret;
		ret = getRecordDouble(rec, "longitude", &area.longitude);
		if (ret != 0)
			return ret;

		for (SceSize j = 0; j < records->size(); ++j) {
			SceLocationLocationInfo pt;
			pt.latitude = (double)(*records)[j].latitude;
			pt.longitude = (double)(*records)[j].longitude;
			float dist = (float)NearLocationRecorder::CalcDistance(&area, &pt);
			if (dist <= 2000.0f)
				(*records)[j].isPrivate = true;
		}
	}

	dbutil::Connection *conn = m_dbMgr->GetConnection(1);
	if (conn == NULL)
		return (int)0x80104504;

	for (SceSize j = 0; j < records->size(); ++j) {
		paf::string updSql;
		if ((*records)[j].isPrivate) {
			updSql = "UPDATE tbl_location SET private_flag=1 WHERE ROWID=?;";
		} else {
			++(*outPublicCount);
			updSql = "UPDATE tbl_location SET private_flag=0 WHERE ROWID=?;";
		}
		paf::vector<dbutil::Value> params;
		appendIntParam(params, (*records)[j].rowid);
		logSqlWithParams(updSql, params);
		ret = conn->Execute(updSql, (int)params.size(), &params[0], NULL, NULL, NULL);
		if (ret != 0)
			return ret;
	}
	return 0;
}

/* 0x81013618 */
int GeoDataSearchOpHandler::readLocationRecord(NearLocationRecord *outRec,
					       NearDbManager *dbMgr, SceUInt64 entryKey)
{
	if (dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	outRec->isPrivate = false;
	outRec->entryKey = entryKey;

	int tableId = (int)((entryKey >> 56) & 0x7Fu);
	const char *tableName = nearGetTableName(tableId);
	dbutil::Connection *conn = dbMgr->GetConnection(tableId);
	if (tableName == NULL || conn == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceInt64 rowid = extractRowid(entryKey);
	dbutil::RefPtr<dbutil::Record> rec;
	paf::string dbName(dbMgr->GetDbPath());
	paf::string tblStr(tableName);
	paf::string cols("*");
	if (conn->OpenRecord(dbName, tblStr, rowid, cols, &rec) != 0 || rec.Get() == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	outRec->rowid = (int)rowid;

	dbutil::Value val;
	int ret = rec->GetValue(paf::string("record_type"), &val);
	if (ret != 0)
		return ret;
	if (val.type == SQLITE_INTEGER)
		outRec->recordType = (int)val.data.integer;

	ret = rec->GetValue(paf::string("latitude"), &val);
	if (ret != 0)
		return ret;
	if (val.type == SQLITE_FLOAT)
		outRec->latitude = (float)val.data.real;

	ret = rec->GetValue(paf::string("longitude"), &val);
	if (ret != 0)
		return ret;
	if (val.type == SQLITE_FLOAT)
		outRec->longitude = (float)val.data.real;

	ret = rec->GetValue(paf::string("record_time"), &val);
	if (ret != 0)
		return ret;
	if (val.type == SQLITE_TEXT)
		ret = sceRtcParseRFC3339(&outRec->recordTime, val.data.text);
	return ret;
}

/* 0x81014f94 */
int GeoDataSearchOpHandler::insertTitleProfile(const char *titleId, SceInt64 *outRowid)
{
	if (titleId == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	dbutil::Connection *conn = m_dbMgr->GetConnection(12);
	if (conn == NULL || nearGetTableName(12) == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("INSERT INTO tbl_title_profile (title_id, number_of_users, all_users, level, ");
	sql += "  users_emoticon_type_00, ";
	sql += "  users_emoticon_type_01, ";
	sql += "  users_emoticon_type_02, ";
	sql += "  users_emoticon_type_03, ";
	sql += "  users_emoticon_type_04, ";
	sql += "  users_emoticon_type_05, ";
	sql += "  users_emoticon_type_06, ";
	sql += "  users_emoticon_type_07, ";
	sql += "  users_emoticon_type_08, ";
	sql += "  users_emoticon_type_09 ";
	sql += ") VALUES (?, 0, 1, 0.0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);";

	paf::vector<dbutil::Value> params;
	appendStringParam(params, titleId);
	logSqlWithParams(sql, params);

	return conn->Execute(sql, (int)params.size(), &params[0], NULL, outRowid, NULL);
}

/* 0x810154ac */
int GeoDataSearchOpHandler::deleteTitleProfile(int flag)
{
	if (flag == 0)
		return NEAR_CORE_ERR_INVALID_ARG;

	dbutil::Connection *conn = m_dbMgr->GetConnection(12);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("DELETE FROM tbl_title_profile;");
	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	int execRet = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	int endRet = endDbTransaction(conn, execRet);
	return (endRet != 0) ? endRet : execRet;
}

/* 0x810166b8 */
int GeoDataSearchOpHandler::loadUserIds(int mode, paf::list<paf::string> *outUsers)
{
	if (outUsers == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (mode != 1)
		return NEAR_CORE_ERR_UNSUPPORTED;

	dbutil::Connection *conn = m_dbMgr->GetConnection(7);
	if (conn == NULL || nearGetTableName(7) == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	dbutil::RowidResult res;
	paf::string sql("SELECT ROWID FROM tbl_user;");
	int execRet = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (execRet == 0) {
		dbutil::RefPtr<dbutil::Record> rec;
		paf::string userId;
		paf::string cols("*");
		for (int i = 0; i < res.m_rowCount; ++i) {
			execRet = res.OpenRecord(i, cols, &rec);
			if (execRet != 0)
				break;
			execRet = getRecordString(rec, "user_id", &userId);
			if (execRet != 0)
				break;
			if (userId.size() != 0 && userId.size() < 0x41)
				outUsers->push_back(userId);
		}
	}

	int endRet = endDbTransaction(conn, execRet);
	return (endRet != 0) ? endRet : execRet;
}

/* 0x81015596 */
int GeoDataSearchOpHandler::rebuildTitleProfile(NearPlaylogQuery *q,
						const paf::list<paf::string> *users)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int ret = deleteTitleProfile(1);
	if (ret != 0)
		return ret;

	dbutil::Connection *conn = m_dbMgr->GetConnection(6);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	const char *titleId = (const char *)q->filterArgs[1];
	if (titleId == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int emotCounts[10];
	sce_paf_memset(emotCounts, 0, sizeof(emotCounts));
	int otherUsers = 0;
	double avgLevel = 0.0;
	bool inTx = false;
	SceInt64 newRowid = 0;

	if (users != NULL && users->size() != 0) {
		paf::string whereSql(" WHERE (title_id=?) AND ");
		if (q->queryType == 21) {
			whereSql += " ( user_id IN ( SELECT user_id FROM tbl_user ) ) ";
		} else {
			return NEAR_CORE_ERR_UNSUPPORTED;
		}

		paf::string emotSql("SELECT emoticon, COUNT(emoticon) FROM ( ");
		emotSql += " SELECT emoticon_01 AS emoticon FROM tbl_play_log ";
		emotSql += whereSql.c_str();
		emotSql += " UNION ALL ";
		emotSql += " SELECT emoticon_02 AS emoticon FROM tbl_play_log ";
		emotSql += whereSql.c_str();
		emotSql += " UNION ALL ";
		emotSql += " SELECT emoticon_03 AS emoticon FROM tbl_play_log ";
		emotSql += whereSql.c_str();
		emotSql += " ) GROUP BY emoticon;";

		paf::vector<dbutil::Value> params;
		appendStringParam(params, titleId);
		appendStringParam(params, titleId);
		appendStringParam(params, titleId);
		logSqlWithParams(emotSql, params);

		ret = beginDbTransaction(conn, 1);
		if (ret != 0)
			return ret;
		inTx = true;

		dbutil::RefPtr<dbutil::Statement> stmt;
		ret = conn->Prepare(emotSql, &stmt);
		if (ret == 0) {
			ret = stmt->BindAll(&params[0], (int)params.size());
			if (ret == 0) {
				while (true) {
					ret = stmt->Step(1);
					if (ret == 1) {
						ret = 0;
						break;
					}
					if (ret != 0)
						break;

					int curEmot = -1;
					for (int c = 0; c < stmt->m_columnCount; ++c) {
						dbutil::Value val;
						ret = stmt->GetValue(c, &val);
						if (ret != 0)
							break;
						if (val.name != NULL &&
						    sce_paf_strncmp(val.name, "emoticon", 8) == 0 &&
						    val.name[8] == '\0') {
							if (val.type == SQLITE_INTEGER &&
							    val.data.integer >= 0 &&
							    val.data.integer < 10)
								curEmot = (int)val.data.integer;
							else
								curEmot = -1;
						} else if (val.name != NULL &&
							   sce_paf_strncmp(val.name, "COUNT(emoticon)", 15) == 0 &&
							   val.name[15] == '\0' &&
							   val.type == SQLITE_INTEGER &&
							   curEmot != -1) {
							emotCounts[curEmot] = (int)val.data.integer;
						}
					}
					if (ret != 0)
						break;
				}
			}
			stmt->Finalize();
			stmt = dbutil::RefPtr<dbutil::Statement>();
		}

		if (ret == 0) {
			paf::string avgSql("SELECT COUNT(*), AVG(level) FROM tbl_play_log ");
			avgSql += whereSql.c_str();
			paf::vector<dbutil::Value> avgParams;
			appendStringParam(avgParams, titleId);
			logSqlWithParams(avgSql, avgParams);

			ret = conn->Prepare(avgSql, &stmt);
			if (ret == 0) {
				ret = stmt->BindAll(&avgParams[0], (int)avgParams.size());
				if (ret == 0) {
					while (stmt->Step(1) == 0) {
						for (int c = 0; c < stmt->m_columnCount; ++c) {
							dbutil::Value val;
							ret = stmt->GetValue(c, &val);
							if (ret != 0)
								break;
							if (val.name != NULL &&
							    sce_paf_strncmp(val.name, "COUNT(*)", 8) == 0) {
								if (val.type == SQLITE_INTEGER)
									otherUsers = (int)val.data.integer;
							} else if (val.name != NULL &&
								   sce_paf_strncmp(val.name, "AVG(level)", 10) == 0) {
								if (val.type == SQLITE_FLOAT)
									avgLevel = val.data.real;
							}
						}
						if (ret != 0)
							break;
					}
				}
				stmt->Finalize();
				stmt = dbutil::RefPtr<dbutil::Statement>();
			}
		}
	}

	if (ret == 0) {
		int allUsers = otherUsers;
		float selfLevel = 0.0f;
		bool refreshed = false;
		if (nearHasTitleId(titleId, &refreshed)) {
			ret = nearGetSelfPlayLevel(titleId, &selfLevel);
			if (ret == 0)
				++allUsers;
		}

		if (ret == 0) {
			float combinedLevel = (selfLevel + (float)(avgLevel * (double)otherUsers)) /
					      (float)(otherUsers + 1);
			paf::string insSql("INSERT INTO tbl_title_profile ");
			insSql += " (title_id, ";
			insSql += "  users_emoticon_type_00, ";
			insSql += "  users_emoticon_type_01, ";
			insSql += "  users_emoticon_type_02, ";
			insSql += "  users_emoticon_type_03, ";
			insSql += "  users_emoticon_type_04, ";
			insSql += "  users_emoticon_type_05, ";
			insSql += "  users_emoticon_type_06, ";
			insSql += "  users_emoticon_type_07, ";
			insSql += "  users_emoticon_type_08, ";
			insSql += "  users_emoticon_type_09, ";
			insSql += "  number_of_users, all_users, level) ";
			insSql += " VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";

			paf::vector<dbutil::Value> insParams;
			appendStringParam(insParams, titleId);
			for (int i = 0; i < 10; ++i)
				appendIntParam(insParams, emotCounts[i]);
			appendIntParam(insParams, allUsers);
			appendIntParam(insParams, otherUsers + 1);
			appendDoubleParam(insParams, (double)combinedLevel);
			logSqlWithParams(insSql, insParams);

			ret = conn->Execute(insSql, (int)insParams.size(), &insParams[0],
					    NULL, &newRowid, NULL);
			if (ret == 0) {
				m_entries.push_back((SceUInt64)newRowid);
				q->resultCount = 1;
			}
		}
	}

	if (newRowid == 0) {
		ret = insertTitleProfile(titleId, &newRowid);
		m_entries.push_back((SceUInt64)newRowid);
		q->resultCount = 1;
	}

	if (inTx) {
		int endRet = endDbTransaction(conn, ret);
		if (endRet != 0)
			return endRet;
	}
	return ret;
}

/* 0x810169b8 */
int GeoDataSearchOpHandler::executeTitleProfileQuery(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::list<paf::string> users;
	int ret = loadUserIds(1, &users);
	if (ret != 0)
		return ret;
	return rebuildTitleProfile(q, &users);
}

/* 0x8101389c */
int GeoDataSearchOpHandler::searchLocations(NearPlaylogQuery *q)
{
	if (m_dbMgr == NULL)
		return NEAR_CORE_ERR_FAILED;

	NearLocationRecorderInitParam recParam;
	const char *dbPath = m_dbMgr->GetDbPath();
	const char *tblName = nearGetTableName(1);
	if (dbPath != NULL)
		recParam.dbPath = dbPath;
	if (tblName != NULL)
		recParam.tableName = tblName;
	recParam.mode = 2;

	int ret = m_locRecorder.Initialize(&recParam);
	if (ret != 0)
		return ret;
	ret = m_locRecorder.Finalize();
	if (ret != 0)
		return ret;

	dbutil::Connection *conn = m_dbMgr->GetConnection(1);
	if (tblName == NULL || conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::vector<NearLocationRecord> records;
	paf::list<SceUInt64> keys;
	int publicCount = 0;

	do {
		dbutil::RowidResult res;
		paf::string spotSql("SELECT rowid, checkin_time FROM tbl_spot ORDER BY checkin_time DESC LIMIT 1;");
		logSql(spotSql);
		ret = conn->Execute(spotSql, 0, NULL, &res, NULL, NULL);
		if (ret != 0)
			break;
		if (res.m_rowCount > 1) {
			ret = NEAR_CORE_ERR_NOT_READY;
			break;
		}

		paf::string lastCheckin;
		if (res.m_rowCount == 1) {
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string cols("checkin_time");
			ret = res.OpenRecord(0, cols, &rec);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "checkin_time", &lastCheckin);
			if (ret != 0)
				break;
		}

		if (lastCheckin.size() != 0) {
			paf::string locSql("SELECT ROWID,* FROM tbl_location WHERE record_time>? AND (latitude >= -90.0 AND latitude <= 90.0) AND (longitude >= -180.0 AND longitude <= 180.0 ) ORDER BY record_time DESC ;");
			paf::vector<dbutil::Value> params;
			appendStringParam(params, lastCheckin);
			logSqlWithParams(locSql, params);
			ret = conn->Execute(locSql, (int)params.size(), &params[0], &res, NULL, NULL);
		} else {
			paf::string locSql("SELECT ROWID,* FROM tbl_location WHERE (latitude >= -90.0 AND latitude <= 90.0) AND (longitude >= -180.0 AND longitude <= 180.0 ) ORDER BY record_time DESC ;");
			logSql(locSql);
			ret = conn->Execute(locSql, 0, NULL, &res, NULL, NULL);
		}
		if (ret != 0)
			break;

		for (int i = 0; i < res.m_rowCount; ++i) {
			SceInt64 rowid = res.GetRowid(i);
			keys.push_back(nearMakeEntryKey(m_dbMgr, 1, rowid));
		}

		float minLat = 0.0f, minLon = 0.0f, maxLat = 0.0f, maxLon = 0.0f;
		SceLocationLocationInfo prevPt;
		for (paf::list<SceUInt64>::iterator it = keys.begin(); it != keys.end(); ++it) {
			NearLocationRecord rec;
			ret = readLocationRecord(&rec, m_dbMgr, *it);
			if (ret != 0)
				break;

			SceLocationLocationInfo curPt;
			curPt.latitude = (double)rec.latitude;
			curPt.longitude = (double)rec.longitude;
			float dist = 0.0f;
			if (it != keys.begin())
				dist = (float)NearLocationRecorder::CalcDistance(&curPt, &prevPt);
			rec.entryKey = *it;
			prevPt = curPt;

			records.push_back(rec);
			int count = (int)records.size();
			if (count == 1) {
				minLat = maxLat = rec.latitude;
				minLon = maxLon = rec.longitude;
			} else {
				if (rec.latitude < minLat) minLat = rec.latitude;
				if (rec.latitude > maxLat) maxLat = rec.latitude;
				if (rec.longitude < minLon) minLon = rec.longitude;
				if (rec.longitude > maxLon) maxLon = rec.longitude;
			}

			if (count > 10) {
				int dropIdx = -1;
				for (int j = count - 2; j >= 0; --j) {
					SceLocationLocationInfo otherPt;
					otherPt.latitude = (double)records[j].latitude;
					otherPt.longitude = (double)records[j].longitude;
					float d = (float)NearLocationRecorder::CalcDistance(&curPt, &otherPt);
					if (d <= 1800.0f) {
						dropIdx = j;
						break;
					}
				}
				if (dropIdx >= 0 && dropIdx < count) {
					records.erase(records.begin() + dropIdx);
				} else {
					records.pop_back();
				}
			}
			(void)dist;
		}
		if (ret != 0)
			break;

		ret = updatePrivacyFlags(&records, &publicCount);
		if (ret != 0)
			break;

		m_entries.clear();
		for (SceSize i = 0; i < records.size(); ++i)
			m_entries.push_back(records[i].entryKey);
		if (q != NULL) {
			q->resultCount = (int)records.size();
			q->trailing[0] = (SceUInt32)records.size();
			q->trailing[1] = (SceUInt32)((int)records.size() - publicCount);
		}
	} while (false);

	endDbTransaction(conn, ret);
	if (IsCanceled())
		ret = NEAR_CORE_ERR_CANCELED;
	return ret;
}

/* 0x8101b07e */
int GeoDataSearchOpHandler::queryPrivacyArea(NearPlaylogQuery *q)
{
	if (q == NULL || q->filterMode != 0)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string sql;
	if (q->queryType == 0)
		sql = "SELECT ROWID FROM tbl_privacy_area ORDER BY number ASC;";
	else if (q->queryType == 1)
		sql = "SELECT ROWID FROM tbl_privacy_area WHERE set_flag=1 ORDER BY number ASC;";

	int ret = 0;
	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult != NULL) {
		ret = execSql(0, sql.c_str(), m_rowidResult);
		if (ret == 0) {
			int count = m_rowidResult->m_rowCount;
			q->resultCount = count;
			q->trailing[0] = (SceUInt32)count;
		}
	} else {
		ret = (int)0x80104505;
	}

	if (IsCanceled())
		ret = (int)0x80104501;
	return ret;
}

/* 0x8101ac14 */
int GeoDataSearchOpHandler::querySpot(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string sql;
	paf::vector<dbutil::Value> params;
	int limit = (int)q->options[1];
	int ret = 0;

	if (q->queryType == 2) {
		if (q->filterMode != 3)
			return (int)0x80104506;
		switch ((int)q->filterArgs[1]) {
		case 0:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND checkin_time BETWEEN ? AND ? ORDER BY record_time DESC;";
			appendStringParam(params, (const char *)q->filterArgs[2]);
			appendStringParam(params, (const char *)q->filterArgs[3]);
			break;
		case 2:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND checkin_time > ? ORDER BY checkin_time ASC;";
			appendStringParam(params, (const char *)q->filterArgs[3]);
			break;
		case 3:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND checkin_time >= ? ORDER BY checkin_time ASC;";
			appendStringParam(params, (const char *)q->filterArgs[3]);
			break;
		case 4:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND checkin_time < ? ORDER BY checkin_time ASC;";
			appendStringParam(params, (const char *)q->filterArgs[2]);
			break;
		case 5:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND checkin_time <= ? ORDER BY checkin_time ASC;";
			appendStringParam(params, (const char *)q->filterArgs[2]);
			break;
		default:
			return (int)0x80104506;
		}
	} else if (q->queryType == 3) {
		if (q->filterMode != 3)
			return (int)0x80104506;
		switch ((int)q->filterArgs[1]) {
		case 0:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND get_from_server_time BETWEEN ? AND ? ORDER BY record_time DESC LIMIT ?;";
			appendStringParam(params, (const char *)q->filterArgs[2]);
			appendStringParam(params, (const char *)q->filterArgs[3]);
			appendIntParam(params, limit);
			break;
		case 2:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND get_from_server_time > ? ORDER BY get_from_server_time ASC LIMIT ?;";
			appendStringParam(params, (const char *)q->filterArgs[3]);
			appendIntParam(params, limit);
			break;
		case 3:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND get_from_server_time >= ? ORDER BY get_from_server_time ASC LIMIT ?;";
			appendStringParam(params, (const char *)q->filterArgs[3]);
			appendIntParam(params, limit);
			break;
		case 4:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND get_from_server_time < ? ORDER BY get_from_server_time ASC LIMIT ?;";
			appendStringParam(params, (const char *)q->filterArgs[2]);
			appendIntParam(params, limit);
			break;
		case 5:
			sql = "SELECT ROWID FROM tbl_spot WHERE status=2 AND get_from_server_time <= ? ORDER BY get_from_server_time ASC LIMIT ?;";
			appendStringParam(params, (const char *)q->filterArgs[2]);
			appendIntParam(params, limit);
			break;
		default:
			return (int)0x80104506;
		}
	} else if (q->queryType == 4) {
		sql = "SELECT ROWID FROM tbl_spot WHERE checkin_flag=1 ORDER BY record_time DESC LIMIT 1;";
	} else {
		return (int)0x80104506;
	}

	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult == NULL)
		return (int)0x80104505;

	ret = execSqlParams(2, sql, params, m_rowidResult);
	if (ret == 0)
		q->resultCount = m_rowidResult->m_rowCount;
	return ret;
}

/* 0x8101a7e4 */
int GeoDataSearchOpHandler::getLastCheckinTime(char *outBuf)
{
	if (outBuf == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	sce_paf_memset(outBuf, 0, 0x81);

	dbutil::Connection *conn = m_dbMgr->GetConnection(2);
	if (conn == NULL || nearGetTableName(2) == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("SELECT ROWID FROM tbl_spot WHERE checkin_flag=1 ORDER BY record_time DESC LIMIT 1;");
	dbutil::RowidResult res;
	dbutil::RefPtr<dbutil::Record> rec;
	paf::string recordTime;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	int execRet = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (execRet == 0 && res.m_rowCount != 0) {
		paf::string tableName(nearGetTableName(2));
		execRet = res.OpenRecord(0, tableName, &rec);
		if (execRet == 0) {
			execRet = getRecordString(rec, "record_time", &recordTime);
			if (execRet == 0 && recordTime.size() != 0 && recordTime.size() < 0x81) {
				sce_paf_memcpy(outBuf, recordTime.c_str(), recordTime.size());
				outBuf[recordTime.size()] = '\0';
			}
		}
	}

	int endRet = endDbTransaction(conn, execRet);
	return (endRet != 0) ? endRet : execRet;
}

/* 0x8101aa72 */
int GeoDataSearchOpHandler::queryLocation(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	char lastCheckin[0x81];
	sce_paf_memset(lastCheckin, 0, sizeof(lastCheckin));
	bool hasTime = false;
	if (getLastCheckinTime(lastCheckin) == 0 && sce_paf_strlen(lastCheckin) != 0)
		hasTime = true;

	if (m_dbMgr->GetConnection(1) == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql;
	paf::vector<dbutil::Value> params;
	if (hasTime) {
		sql = "SELECT ROWID FROM tbl_location WHERE record_time > ? ORDER BY record_time DESC;";
		appendStringParam(params, lastCheckin);
		logSqlWithParams(sql, params);
	} else {
		sql = "SELECT ROWID FROM tbl_location ORDER BY record_time DESC;";
	}

	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult == NULL)
		return (int)0x80104505;

	int ret = execSqlParams(1, sql, params, m_rowidResult);
	if (ret == 0)
		q->resultCount = m_rowidResult->m_rowCount;
	return ret;
}

/* 0x8101a618 */
int GeoDataSearchOpHandler::queryTypeToRankType(int queryType)
{
	switch (queryType) {
	case 7:
		return 0;
	case 8:
		return 1;
	case 9:
		return 2;
	case 10:
		return 3;
	default:
		return 0;
	}
}

/* 0x8101a640 */
int GeoDataSearchOpHandler::deleteRankByType(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int rankType = queryTypeToRankType(q->queryType);

	dbutil::Connection *conn = m_dbMgr->GetConnection(3);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("DELETE FROM tbl_rank WHERE type=?;");
	paf::vector<dbutil::Value> params;
	appendIntParam(params, rankType);
	logSqlWithParams(sql, params);

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	int execRet = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	int endRet = endDbTransaction(conn, execRet);
	return (endRet != 0) ? endRet : execRet;
}

/* 0x8101a7a0 */
int GeoDataSearchOpHandler::queryRank(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int ret = deleteRankByType(q);
	if (ret != 0)
		return ret;

	if (q->queryType > 8) {
		if (q->queryType <= 10)
			return queryWeeklyRank(q);
	} else if (q->queryType > 6) {
		return querySpotRank(q);
	}
	return 0;
}

/* 0x8101a066 */
int GeoDataSearchOpHandler::querySpotRank(NearPlaylogQuery *q)
{
	if (q == NULL || q->filterMode != 1)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceUInt64 entryKey = ((SceUInt64)q->filterArgs[2] << 32) | q->filterArgs[1];
	SceInt64 spotId = extractRowid(entryKey);
	int rankType = (q->queryType == 7) ? 0 : 1;

	if (nearGetTableName(2) == NULL)
		return NEAR_CORE_ERR_FAILED;
	dbutil::Connection *spotConn = m_dbMgr->GetConnection(2);
	if (spotConn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("SELECT ROWID FROM tbl_spot WHERE ROWID=?;");
	paf::vector<dbutil::Value> params;
	appendUInt64Param(params, (SceUInt64)spotId);
	logSqlWithParams(sql, params);

	dbutil::RowidResult res;
	int ret = execSqlParams(2, sql, params, &res);
	if (ret != 0)
		return ret;

	if (res.m_rowCount == 0)
		return NEAR_CORE_ERR_INVALID_ARG;

	ret = beginDbTransaction(spotConn, 1);
	if (ret != 0)
		return ret;

	dbutil::RefPtr<dbutil::Record> rec;
	paf::string address;
	paf::string checkinTime;
	paf::string tableName(nearGetTableName(2));
	int opRet = res.OpenRecord(0, tableName, &rec);
	if (opRet == 0) {
		opRet = getRecordString(rec, "address", &address);
		if (opRet == 0)
			opRet = getRecordString(rec, "checkin_time", &checkinTime);
		if (opRet == 0) {
			params.clear();
			sql = "INSERT INTO tbl_rank (type, spot_id, address, start_time) VALUES (?, ?, ?, ?);";
			appendIntParam(params, rankType);
			appendUInt64Param(params, (SceUInt64)spotId);
			appendStringParam(params, address);
			appendStringParam(params, checkinTime);
			logSqlWithParams(sql, params);

			SceInt64 newRowid = 0;
			opRet = spotConn->Execute(sql, (int)params.size(), &params[0],
						  NULL, &newRowid, NULL);
			if (opRet == 0) {
				m_entries.push_back((SceUInt64)newRowid);
				q->resultCount = 1;
			}
		}
	}

	int endRet = endDbTransaction(spotConn, opRet);
	return (endRet != 0) ? endRet : opRet;
}

/* 0x810192a2 */
int GeoDataSearchOpHandler::queryWeeklyRank(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int rankType = (q->queryType == 9) ? 2 : 3;
	if (m_dbMgr->GetConnection(2) == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sinceTime;
	SceUInt64 filterTick = ((SceUInt64)q->filterArgs[2] << 32) | q->filterArgs[1];
	if (q->filterMode == 6 && filterTick != 0) {
		paf::rtc::Tick weekAgo = 0;
		paf::rtc::TickAddWeeks(&weekAgo, &filterTick, -1);
		char buf[0x82];
		sce_paf_memset(buf, 0, sizeof(buf));
		int rtcRet = paf::rtc::FormatRFC3339(buf, &weekAgo, 0);
		if (rtcRet != 0)
			return rtcRet;
		sinceTime = buf;
	} else {
		getCurrentNetworkTimeString(&sinceTime, 1, -7);
	}

	paf::string sql("SELECT ROWID FROM tbl_spot WHERE checkin_time>=? ORDER BY checkin_time ASC;");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, sinceTime);
	logSqlWithParams(sql, params);

	if (m_dbMgr->GetConnection(2) == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::RowidResult res;
	int ret = execSqlParams(2, sql, params, &res);
	if (ret != 0)
		return ret;

	if (res.m_rowCount == 0) {
		q->resultCount = 0;
		return 0;
	}

	SceInt64 firstRowid = res.GetRowid(0);
	SceInt64 lastRowid = res.GetRowid(res.m_rowCount - 1);
	paf::string startTime;
	paf::string endTime;
	dbutil::RefPtr<dbutil::Record> rec;
	paf::string tableName(nearGetTableName(2));

	params.clear();
	sql = "SELECT ROWID FROM tbl_spot WHERE ROWID=?;";
	appendUInt64Param(params, (SceUInt64)firstRowid);
	ret = execSqlParams(2, sql, params, &res);
	if (ret != 0)
		return ret;
	if (res.m_rowCount != 0) {
		ret = res.OpenRecord(0, tableName, &rec);
		if (ret != 0)
			return ret;
		ret = getRecordString(rec, "checkin_time", &startTime);
		if (ret != 0)
			return ret;
	} else {
		startTime = "";
	}

	params.clear();
	sql = "SELECT ROWID FROM tbl_spot WHERE ROWID=?;";
	appendUInt64Param(params, (SceUInt64)lastRowid);
	ret = execSqlParams(2, sql, params, &res);
	if (ret != 0)
		return ret;
	if (res.m_rowCount != 0) {
		ret = res.OpenRecord(0, tableName, &rec);
		if (ret != 0)
			return ret;
		ret = getRecordString(rec, "checkin_time", &endTime);
		if (ret != 0)
			return ret;
	} else {
		endTime = "";
	}

	dbutil::Connection *rankConn = m_dbMgr->GetConnection(3);
	if (rankConn == NULL)
		return NEAR_CORE_ERR_FAILED;

	ret = beginDbTransaction(rankConn, 1);
	if (ret != 0)
		return ret;

	params.clear();
	sql = "INSERT INTO tbl_rank (type, start_time, end_time) VALUES (?, ?, ?);";
	appendIntParam(params, rankType);
	appendStringParam(params, startTime);
	appendStringParam(params, endTime);
	logSqlWithParams(sql, params);

	SceInt64 newRowid = 0;
	int opRet = rankConn->Execute(sql, (int)params.size(), &params[0],
				      NULL, &newRowid, NULL);
	if (opRet == 0) {
		m_entries.push_back((SceUInt64)newRowid);
		q->resultCount = (int)m_entries.size();
	}

	int endRet = endDbTransaction(rankConn, opRet);
	return (endRet != 0) ? endRet : opRet;
}

/* 0x8101856a */
int GeoDataSearchOpHandler::rebuildWeeklyRankItems(int rankType,
						   const paf::string *startTime,
						   const paf::string *endTime)
{
	if (startTime == NULL || endTime == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	dbutil::Connection *conn = m_dbMgr->GetConnection(4);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::list<paf::string> prevTitles;
	int ret = loadRankedTitleIds(conn, rankType, &prevTitles);
	if (ret != 0)
		return ret;

	paf::string sql;
	if (rankType == 2) {
		sql = "SELECT title_id, SUM(users), AVG(level) FROM tbl_rank_item "
		      "WHERE (type=0) AND (spot_id IN (SELECT ROWID FROM tbl_spot WHERE checkin_time>=?)) "
		      "GROUP BY title_id ORDER BY SUM(users) DESC, AVG(level) DESC, title_id DESC LIMIT 100;";
	} else {
		sql = "SELECT title_id, SUM(users), AVG(level) FROM tbl_rank_item "
		      "WHERE (type=1) AND (spot_id IN (SELECT ROWID FROM tbl_spot WHERE checkin_time>=?)) "
		      "GROUP BY title_id ORDER BY AVG(level) DESC, SUM(users) DESC, title_id DESC LIMIT 100;";
	}

	paf::vector<dbutil::Value> params;
	appendStringParam(params, *startTime);

	dbutil::RefPtr<dbutil::Statement> stmt;
	static const char *const kColTitle = "title_id";
	static const char *const kColUsers = "SUM(users)";
	static const char *const kColLevel = "AVG(level)";
	static const SceSize kLenTitle = sce_paf_strlen(kColTitle);
	static const SceSize kLenUsers = sce_paf_strlen(kColUsers);
	static const SceSize kLenLevel = sce_paf_strlen(kColLevel);

	paf::string titleId;
	int users = -1;
	double level = -1.0;
	double prevLevel = -1.0;
	int prevUsers = -1;
	int rank = 0;
	int compRank = 0;
	int rowIdx = 0;
	int colCount = 0;
	int rankChange = 0;

	for (;;) {
		ret = beginDbTransaction(conn, 1);
		if (ret != 0)
			return ret;

		int opRet = 0;
		bool done = false;
		do {
			if (rowIdx == 0) {
				opRet = deleteRankItemsByType(conn, rankType);
				if (opRet != 0)
					break;
				opRet = conn->Prepare(sql, &stmt);
				if (opRet != 0)
					break;
				opRet = stmt->BindAll(&params[0], (int)params.size());
				if (opRet != 0)
					break;
				colCount = stmt->m_columnCount;
			}
			++rowIdx;
			int stepRet = stmt->Step(1);
			if (stepRet == 1) {
				done = true;
				break;
			}
			if (stepRet != 0) {
				opRet = stepRet;
				break;
			}
			for (int c = 0; c < colCount; ++c) {
				dbutil::Value val;
				sce_paf_memset(&val, 0, sizeof(val));
				opRet = stmt->GetValue(c, &val);
				if (opRet != 0)
					break;
				if (sce_paf_strncmp(val.name, kColTitle, kLenTitle) == 0) {
					if (val.data.text != NULL)
						titleId = val.data.text;
					else
						titleId = "";
				} else if (sce_paf_strncmp(val.name, kColUsers, kLenUsers) == 0) {
					if (val.type == 1)
						users = (int)val.data.integer;
				} else if (sce_paf_strncmp(val.name, kColLevel, kLenLevel) == 0) {
					if (val.type == 2)
						level = val.data.real;
				}
			}
			if (opRet != 0)
				break;

			++rank;
			if ((rankType == 2 && prevUsers != users) ||
			    (rankType == 3 && level != prevLevel)) {
				prevLevel = level;
				prevUsers = users;
				compRank = rank;
			}

			opRet = isTitleInTopN(titleId, rank, &prevTitles, &rankChange);
			if (opRet != 0)
				break;

			params.clear();
			sql = "INSERT INTO tbl_rank_item (title_id, type, rank, competition_ranking, "
			      "users, level, attention_mark, rank_change) VALUES (?, ?, ?, ?, ?, ?, ?, ?);";
			appendStringParam(params, titleId);
			appendIntParam(params, rankType);
			appendIntParam(params, rank);
			appendIntParam(params, compRank);
			appendIntParam(params, users);
			appendDoubleParam(params, level);
			appendIntParam(params, 0);
			appendIntParam(params, rankChange);
			logSqlWithParams(sql, params);

			SceInt64 newRowid = 0;
			opRet = conn->Execute(sql, (int)params.size(), &params[0],
					      NULL, &newRowid, NULL);
			if (opRet != 0)
				break;
			m_entries.push_back((SceUInt64)newRowid);
		} while ((rowIdx % 10) != 0);

		int endRet = endDbTransaction(conn, opRet);
		if (endRet != 0)
			return endRet;
		if (opRet != 0)
			return opRet;
		if (done)
			return 0;
	}
}

/* 0x81018c06 */
int GeoDataSearchOpHandler::queryRankItem(int type, SceInt64 spotId)
{
	if (m_dbMgr->GetConnection(4) == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("SELECT ROWID FROM tbl_rank_item WHERE type=? AND spot_id=? ORDER BY rank;");
	paf::vector<dbutil::Value> params;
	appendIntParam(params, type);
	appendInt64Param(params, spotId);
	logSqlWithParams(sql, params);

	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult == NULL)
		return (int)0x80104505;

	return execSqlParams(4, sql, params, m_rowidResult);
}

/* 0x81018d48 */
int GeoDataSearchOpHandler::queryRankByRowid(NearPlaylogQuery *q)
{
	if (q == NULL || q->filterMode != 1)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceUInt64 entryKey = ((SceUInt64)q->filterArgs[2] << 32) | q->filterArgs[1];
	SceInt64 rowid = extractRowid(entryKey);

	if (nearGetTableName(3) == NULL)
		return NEAR_CORE_ERR_FAILED;
	dbutil::Connection *conn = m_dbMgr->GetConnection(3);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("SELECT ROWID FROM tbl_rank WHERE ROWID=?;");
	paf::vector<dbutil::Value> params;
	appendInt64Param(params, rowid);
	logSqlWithParams(sql, params);

	dbutil::RowidResult res;
	int ret = execSqlParams(3, sql, params, &res);
	if (ret != 0)
		return ret;

	if (res.m_rowCount == 0)
		return 0;

	ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	dbutil::RefPtr<dbutil::Record> rec;
	paf::string tableName(nearGetTableName(3));
	int opRet = res.OpenRecord(0, tableName, &rec);
	if (opRet == 0) {
		SceInt64 rankType = 0;
		SceInt64 spotId = 0;
		paf::string startTime;
		paf::string endTime;
		opRet = getRecordInt64(rec, "type", &rankType);
		if (opRet == 0)
			opRet = getRecordInt64(rec, "spot_id", &spotId);
		if (opRet == 0)
			opRet = getRecordString(rec, "start_time", &startTime);
		if (opRet == 0)
			opRet = getRecordString(rec, "end_time", &endTime);
		if (opRet == 0) {
			if (rankType == 0 || rankType == 1) {
				opRet = queryRankItem((int)rankType, spotId);
				if (opRet == 0 && m_rowidResult != NULL)
					q->resultCount = m_rowidResult->m_rowCount;
			} else if (rankType == 2 || rankType == 3) {
				opRet = rebuildWeeklyRankItems((int)rankType, &startTime, &endTime);
				if (opRet == 0)
					q->resultCount = (int)m_entries.size();
			}
		}
	}

	int endRet = endDbTransaction(conn, opRet);
	return (endRet != 0) ? endRet : opRet;
}

/* 0x81017784 */
int GeoDataSearchOpHandler::queryPlayLogFriends(NearPlaylogQuery *q)
{
	if (q == NULL || q->filterMode != 2)
		return NEAR_CORE_ERR_INVALID_ARG;

	const char *titleId = (const char *)q->filterArgs[1];
	paf::string sql("SELECT ROWID FROM tbl_play_log WHERE (title_id=? AND (user_id IN (SELECT user_id FROM tbl_friend)));");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, titleId);

	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult == NULL)
		return (int)0x80104505;

	int ret = execSqlParams(6, sql, params, m_rowidResult);
	if (ret == 0)
		q->resultCount = m_rowidResult->m_rowCount;
	return ret;
}

/* 0x81016f36 */
int GeoDataSearchOpHandler::insertRadarItems(const paf::list<NearNeighborInfo> *neighbors,
					     paf::vector<SceUInt64> *outEntries)
{
	if (outEntries == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (nearGetTableName(5) == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::Connection *conn = m_dbMgr->GetConnection(5);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	static const char *const kPlayTitleCols[5] = {
		"play_title_id_01", "play_title_id_02", "play_title_id_03",
		"play_title_id_04", "play_title_id_05"
	};
	static const char *const kGiftIconCols[5] = {
		"gift_icon_flag_01", "gift_icon_flag_02", "gift_icon_flag_03",
		"gift_icon_flag_04", "gift_icon_flag_05"
	};

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	for (paf::list<NearNeighborInfo>::iterator it = neighbors->begin();
	     it != neighbors->end(); ++it) {
		int numTitles = (int)it->contents.size();
		if (numTitles > 5)
			numTitles = 5;

		paf::string sql("INSERT INTO tbl_radar_item (user_id, latitude, longitude, time, number_of_titles");
		for (int i = 0; i < numTitles; ++i) {
			sql += ", ";
			sql += kPlayTitleCols[i];
			sql += ", ";
			sql += kGiftIconCols[i];
		}
		sql += " ) VALUES (?, ?, ?, ?, ?";
		for (int i = 0; i < numTitles; ++i)
			sql += ", ?, ?";
		sql += ");";

		paf::vector<dbutil::Value> params;
		appendStringParam(params, it->jid);
		appendDoubleParam(params, it->lat);
		appendDoubleParam(params, it->lon);
		appendStringParam(params, it->date);
		appendIntParam(params, numTitles);

		int idx = 0;
		for (paf::list<NearEmotEntry>::iterator cit = it->contents.begin();
		     cit != it->contents.end() && idx < numTitles; ++cit, ++idx) {
			appendStringParam(params, cit->id);
			appendIntParam(params, 0);
		}
		logSqlWithParams(sql, params);

		SceInt64 newRowid = 0;
		ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, &newRowid, NULL);
		if (ret != 0)
			break;
		outEntries->push_back((SceUInt64)newRowid);
	}

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x81017534 */
int GeoDataSearchOpHandler::searchNeighborsAndInsert(NearPlaylogQuery *q)
{
	if (q == NULL || q->filterMode != 4)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (m_serverApi == NULL)
		return NEAR_CORE_ERR_FAILED;

	int ret = deleteRadarItems(q);
	if (ret != 0)
		return ret;

	AuthManager auth;
	paf::string selfJid;
	paf::string rangeTag("l");
	paf::list<paf::string> tags;
	paf::list<NearNeighborInfo> neighbors;
	NearXmlHttpRequest http;

	NearServerApi *api = static_cast<NearServerApi *>(m_serverApi);
	int maxCount = ((int)q->options[1] > 0) ? (int)q->options[1] : 0;

	m_activeHttp = &http;
	ret = api->Connect(&http);
	if (ret != 0) {
		m_mutex.Lock();
		m_activeHttp = NULL;
		m_mutex.Unlock();
		return ret;
	}

	ret = auth.getSelfJid(&selfJid);
	if (ret == 0) {
		const char *rangePtr = rangeTag.c_str();
		ret = api->SearchNeighbor(&http, 0.0, 0.0, selfJid.c_str(), &rangePtr,
					  maxCount, &tags, &neighbors);
		if (ret == 0) {
			ret = insertRadarItems(&neighbors, &m_entries);
			if (ret == 0)
				q->resultCount = (int)m_entries.size();
		}
	}

	m_mutex.Lock();
	m_activeHttp = NULL;
	api->Disconnect(&http);
	m_mutex.Unlock();
	return ret;
}

/* 0x8101744a */
int GeoDataSearchOpHandler::deleteRadarItems(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	dbutil::Connection *conn = m_dbMgr->GetConnection(5);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("DELETE FROM tbl_radar_item");
	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	int execRet = conn->Execute(sql, 0, NULL, NULL, NULL, NULL);
	int endRet = endDbTransaction(conn, execRet);
	return (endRet != 0) ? endRet : execRet;
}

/* 0x81016de0 */
int GeoDataSearchOpHandler::queryRadarItem(NearPlaylogQuery *q)
{
	if (q == NULL || q->filterMode != 1)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceUInt64 entryKey = ((SceUInt64)q->filterArgs[2] << 32) | q->filterArgs[1];
	SceInt64 spotId = extractRowid(entryKey);

	paf::string sql("SELECT ROWID FROM tbl_radar_item WHERE spot_id=?;");
	paf::vector<dbutil::Value> params;
	appendInt64Param(params, spotId);

	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult == NULL)
		return (int)0x80104505;

	int ret = execSqlParams(5, sql, params, m_rowidResult);
	if (ret == 0)
		q->resultCount = m_rowidResult->m_rowCount;
	return ret;
}

/* 0x8101792e */
int GeoDataSearchOpHandler::updateRadarItems(const paf::list<NearNeighborInfo> *neighbors,
					     paf::vector<SceUInt64> *outEntries,
					     SceInt64 spotId)
{
	if (outEntries == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (nearGetTableName(5) == NULL)
		return NEAR_CORE_ERR_FAILED;

	dbutil::Connection *conn = m_dbMgr->GetConnection(5);
	if (conn == NULL)
		return NEAR_CORE_ERR_FAILED;

	static const char *const kPlayTitleCols[5] = {
		"play_title_id_01", "play_title_id_02", "play_title_id_03",
		"play_title_id_04", "play_title_id_05"
	};
	static const char *const kGiftIconCols[5] = {
		"gift_icon_flag_01", "gift_icon_flag_02", "gift_icon_flag_03",
		"gift_icon_flag_04", "gift_icon_flag_05"
	};

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	for (paf::list<NearNeighborInfo>::iterator it = neighbors->begin();
	     it != neighbors->end(); ++it) {
		dbutil::RowidResult res;
		paf::vector<dbutil::Value> params;
		paf::string selSql("SELECT rowid FROM tbl_radar_item WHERE spot_id = ? AND user_id = ?;");
		appendUInt64Param(params, (SceUInt64)spotId);
		appendStringParam(params, it->jid);
		logSqlWithParams(selSql, params);

		conn->Execute(selSql, (int)params.size(), &params[0], &res, NULL, NULL);
		if (res.m_rowCount != 1) {
			ret = NEAR_CORE_ERR_FAILED;
			break;
		}

		dbutil::RefPtr<dbutil::Record> rec;
		paf::string rowidCol("rowid");
		ret = res.OpenRecord(0, rowidCol, &rec);
		if (ret != 0)
			break;

		SceInt64 rowid = 0;
		ret = getRecordInt64(rec, "rowid", &rowid);
		if (ret != 0)
			break;

		int numTitles = (int)it->contents.size();
		if (numTitles > 5)
			numTitles = 5;

		paf::string updSql("UPDATE tbl_radar_item SET number_of_titles = ?");
		for (int i = 0; i < numTitles; ++i) {
			updSql += ", ";
			updSql += kPlayTitleCols[i];
			updSql += " = ?, ";
			updSql += kGiftIconCols[i];
			updSql += " = ?";
		}
		updSql += " WHERE rowid = ?;";

		params.clear();
		appendIntParam(params, numTitles);
		int idx = 0;
		for (paf::list<NearEmotEntry>::iterator cit = it->contents.begin();
		     cit != it->contents.end() && idx < numTitles; ++cit, ++idx) {
			appendStringParam(params, cit->id);
			appendIntParam(params, 0);
		}
		appendUInt64Param(params, (SceUInt64)rowid);
		logSqlWithParams(updSql, params);

		ret = conn->Execute(updSql, (int)params.size(), &params[0], NULL, NULL, NULL);
		if (ret != 0)
			break;
		outEntries->push_back((SceUInt64)rowid);
	}

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x81017f0c */
int GeoDataSearchOpHandler::refreshRadarUser(NearPlaylogQuery *q)
{
	if (q == NULL || q->filterMode != 7)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (m_serverApi == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::list<NearNeighborInfo> neighbors;
	NearXmlHttpRequest http;
	NearServerApi *api = static_cast<NearServerApi *>(m_serverApi);

	m_activeHttp = &http;
	int ret = api->Connect(&http);
	if (ret != 0) {
		m_mutex.Lock();
		m_activeHttp = NULL;
		m_mutex.Unlock();
		return ret;
	}

	paf::list<paf::string> jids;
	jids.push_back(paf::string((const char *)q->filterArgs[2]));

	ret = api->GetUserLocation(&http, &jids, &neighbors);
	if (ret == 0) {
		SceUInt64 entryKey = ((SceUInt64)q->filterArgs[1] << 32) | q->filterArgs[0];
		SceInt64 spotId = extractRowid(entryKey);
		ret = updateRadarItems(&neighbors, &m_entries, spotId);
		if (ret == 0)
			q->resultCount = (int)m_entries.size();
	}

	m_mutex.Lock();
	m_activeHttp = NULL;
	api->Disconnect(&http);
	m_mutex.Unlock();
	return ret;
}

/* 0x810180fa */
int GeoDataSearchOpHandler::isTitleInTopN(const paf::string &titleId, int maxRank,
					  const paf::list<paf::string> *titles, int *outExcluded)
{
	if (outExcluded == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (titles->size() == 0) {
		*outExcluded = 1;
		return 0;
	}

	int rank = 1;
	for (paf::list<paf::string>::iterator it = titles->begin();
	     it != titles->end(); ++it, ++rank) {
		if (titleId[0] == (*it)[0] &&
		    sce_paf_strcmp(titleId.c_str(), it->c_str()) == 0)
			break;
	}
	*outExcluded = (maxRank < rank) ? 1 : 0;
	return 0;
}

/* 0x81018180 */
int GeoDataSearchOpHandler::deleteRankItemsByType(dbutil::Connection *conn, int type)
{
	if (conn == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::string sql("DELETE FROM tbl_rank_item WHERE type=?;");
	paf::vector<dbutil::Value> params;
	appendIntParam(params, type);
	logSqlWithParams(sql, params);

	int execRet = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	int endRet = endDbTransaction(conn, execRet);
	return (endRet != 0) ? endRet : execRet;
}

/* 0x8101829c */
int GeoDataSearchOpHandler::loadRankedTitleIds(dbutil::Connection *conn, int type,
					       paf::list<paf::string> *outTitles)
{
	if (conn == NULL || outTitles == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::string sql;
	if (type == 2)
		sql = "SELECT ROWID FROM tbl_rank_item WHERE type=? ORDER BY users DESC, level DESC, title_id DESC;";
	else
		sql = "SELECT ROWID FROM tbl_rank_item WHERE type=? ORDER BY level DESC, users DESC, title_id DESC;";

	paf::vector<dbutil::Value> params;
	appendIntParam(params, type);
	logSqlWithParams(sql, params);

	dbutil::RowidResult res;
	int execRet = execSqlParams(4, sql, params, &res);
	if (execRet == 0) {
		dbutil::RefPtr<dbutil::Record> rec;
		paf::string titleId;
		paf::string cols("*");
		for (int i = 0; i < res.m_rowCount; ++i) {
			execRet = res.OpenRecord(i, cols, &rec);
			if (execRet != 0)
				break;
			execRet = getRecordString(rec, "title_id", &titleId);
			if (execRet != 0)
				break;
			outTitles->push_back(titleId);
		}
	}

	int endRet = endDbTransaction(conn, execRet);
	return (endRet != 0) ? endRet : execRet;
}

/* 0x81012be6 */
int GeoDataSearchOpHandler::syncTitleMine(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	PlaylogTitleId titles[5];
	SceUInt32 count = 5;
	int ret = getRecentApps(&count, 90, titles);
	if (ret != 0)
		return ret;

	dbutil::Connection *conn = m_dbMgr->GetConnection(13);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	m_entries.reserve(count);
	for (SceUInt32 i = 0; i < count; ++i) {
		paf::string now;
		getCurrentNetworkTimeString(&now, 0, 0);

		const char *titleId = titles[count - i - 1].id;
		PlaylogStats stats;
		ret = getPlayStats(titleId, 10, &stats);
		if (ret != 0)
			break;

		int level = calcPlayLevel(&stats, 10);

		dbutil::RowidResult res;
		paf::string selSql("SELECT rowid FROM tbl_title_mine WHERE id=?;");
		paf::vector<dbutil::Value> selParams;
		appendStringParam(selParams, titleId);
		logSqlWithParams(selSql, selParams);

		ret = conn->Execute(selSql, (int)selParams.size(), &selParams[0],
				    &res, NULL, NULL);
		if (ret != 0)
			break;

		if (res.m_rowCount > 0) {
			paf::string updSql("UPDATE tbl_title_mine SET level=?, last_play_time=? WHERE id=?;");
			paf::vector<dbutil::Value> updParams;
			appendIntParam(updParams, level);
			appendStringParam(updParams, now);
			appendStringParam(updParams, titleId);
			logSqlWithParams(updSql, updParams);

			ret = conn->Execute(updSql, (int)updParams.size(), &updParams[0],
					    NULL, NULL, NULL);
			if (ret != 0)
				break;

			dbutil::RefPtr<dbutil::Record> rec;
			paf::string cols("rowid, private_flag");
			ret = res.OpenRecord(0, cols, &rec);
			if (ret != 0)
				break;

			SceInt64 rowid = 0;
			ret = getRecordInt64(rec, "rowid", &rowid);
			if (ret != 0)
				break;

			bool privateFlag = false;
			ret = getRecordBool(rec, "private_flag", &privateFlag);
			if (ret != 0)
				break;

			if (!privateFlag)
				m_entries.push_back((SceUInt64)rowid);
		} else {
			paf::string insSql("INSERT INTO tbl_title_mine(id, level, last_play_time, reserved_text_01) VALUES(?, ?, ?, ?);");
			paf::vector<dbutil::Value> insParams;
			appendStringParam(insParams, titleId);
			appendIntParam(insParams, level);
			appendStringParam(insParams, now);
			appendStringParam(insParams, now);
			logSqlWithParams(insSql, insParams);

			SceInt64 newRowid = 0;
			ret = conn->Execute(insSql, (int)insParams.size(), &insParams[0],
					    NULL, &newRowid, NULL);
			if (ret != 0)
				break;

			m_entries.push_back((SceUInt64)newRowid);
		}
	}

	if (ret == 0) {
		q->resultCount = (int)m_entries.size();
		q->trailing[0] = (SceUInt32)m_entries.size();
	}

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x81016bb0 */
int GeoDataSearchOpHandler::queryTitleMineFiltered(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string threshold;
	syncTitleMine(q);

	if (nearGetTableName(13) == NULL || m_dbMgr->GetConnection(13) == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql;
	paf::vector<dbutil::Value> params;
	if (q->queryType == 17) {
		sql = "SELECT ROWID FROM tbl_title_mine WHERE last_play_time >= ? ORDER BY last_play_time DESC LIMIT ?;";
	} else if (q->queryType == 18) {
		sql = "SELECT ROWID FROM tbl_title_mine WHERE private_flag=1 AND last_play_time >= ? ORDER BY last_play_time DESC LIMIT ?;";
	} else if (q->queryType == 19) {
		sql = "SELECT ROWID FROM tbl_title_mine WHERE reserved_int_01 = 1 AND last_play_time >= ? ORDER BY last_play_time DESC LIMIT ?;";
	} else {
		return (int)0x80104506;
	}

	appendStringParam(params, threshold);
	appendIntParam(params, 100);

	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult == NULL)
		return (int)0x80104505;

	int ret = execSqlParams(13, sql, params, m_rowidResult);
	if (ret == 0)
		q->resultCount = m_rowidResult->m_rowCount;
	if (IsCanceled())
		ret = (int)0x80104501;
	return ret;
}

/* 0x81016ada */
int GeoDataSearchOpHandler::queryTitle(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	if (nearGetTableName(11) == NULL || m_dbMgr->GetConnection(11) == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("SELECT ROWID FROM tbl_title ORDER BY encounter_time;");
	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult == NULL)
		return (int)0x80104505;

	int ret = execSql(11, sql.c_str(), m_rowidResult);
	if (ret == 0)
		q->resultCount = m_rowidResult->m_rowCount;
	return ret;
}

/* 0x81014ed0 */
int GeoDataSearchOpHandler::queryStatus(NearPlaylogQuery *q)
{
	if (q == NULL || q->filterMode != 0)
		return NEAR_CORE_ERR_INVALID_ARG;

	if (nearGetTableName(15) == NULL)
		return NEAR_CORE_ERR_FAILED;

	paf::string sql("SELECT ROWID FROM tbl_status;");
	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult == NULL)
		return (int)0x80104505;

	int ret = execSql(15, sql.c_str(), m_rowidResult);
	if (ret == 0)
		q->resultCount = m_rowidResult->m_rowCount;
	return ret;
}

/* 0x81014922 */
int GeoDataSearchOpHandler::queryGiftList(NearPlaylogQuery *q)
{
	if (q == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string sql("SELECT ROWID FROM tbl_gift WHERE ");
	paf::vector<dbutil::Value> params;

	if (q->filterMode == 3) {
		switch ((int)q->filterArgs[1]) {
		case 2:
			sql += " (holded_flag=1 OR expire_time>?) AND get_flag=1 ";
			appendStringParam(params, (const char *)q->filterArgs[3]);
			break;
		case 3:
			sql += " (holded_flag=1 OR expire_time>=?) AND get_flag=1 ";
			appendStringParam(params, (const char *)q->filterArgs[3]);
			break;
		case 4:
			sql += " (holded_flag=1 OR expire_time<?) AND get_flag=1 ";
			appendStringParam(params, (const char *)q->filterArgs[2]);
			break;
		case 5:
			sql += " (holded_flag=1 OR expire_time<=?) AND get_flag=1 ";
			appendStringParam(params, (const char *)q->filterArgs[2]);
			break;
		default:
			return (int)0x80104506;
		}
	} else if (q->filterMode == 5 && q->filterArgs[1] != 0) {
		SceRtcTick tick;
		if (sceRtcParseRFC3339(&tick, (const char *)q->filterArgs[1]) == 0) {
			char timeBuf[0x81];
			sce_paf_memset(timeBuf, 0, sizeof(timeBuf));
			if (sceRtcFormatRFC3339(timeBuf, &tick, 0) == 0) {
				sql += " ((((expire_time>?) AND (reserved_text_02>?)) OR holded_flag=1) AND get_flag=1) ";
				appendStringParam(params, timeBuf);
				appendStringParam(params, timeBuf);
			}
		}
	} else {
		sql += "holded_flag=1 AND get_flag=1 ";
	}

	if (q->queryType == 26)
		sql += " AND new_flag=1 ";
	if (q->queryType == 27)
		sql += " AND holded_flag=1 ";
	sql += " AND reserved_int_01=0 ";
	sql += " ORDER BY reserved_text_02 DESC, get_time DESC LIMIT ?;";
	appendIntParam(params, 100);
	logSqlWithParams(sql, params);

	m_rowidResult = new dbutil::RowidResult();
	if (m_rowidResult == NULL)
		return (int)0x80104505;

	int ret = execSqlParams(14, sql, params, m_rowidResult);
	if (ret == 0)
		q->resultCount = m_rowidResult->m_rowCount;
	return ret;
}
