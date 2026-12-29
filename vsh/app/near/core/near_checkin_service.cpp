/*
 * NearCheckinService: executes periodic check-ins (location upload, playlog
 * post, neighbor search) and spot/rank discovery against NearServerApi and
 * SQLite DB tables.
 * Reimplemented from NPXS10025 W25-W28 (0x81031a50..0x8103a2bc).
 */
#include "near_core_internal.h"
#include "near_lists_mgr.h"
#include "near_server_api.h"

#include <std/list>
#include <std/string>
#include <std/vector>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include <vsh/app/common/src/dbutil/statement.h>
#include <kernel/regmgr.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_db_manager.h"
#include "../near_common/near_debug_flags.h"
#include "../near_common/near_gift_path.h"
#include "../auto_location/location_recorder.h"
#include <rtc.h>

using namespace near_common;

/* 0x8103a192 */
NearCheckinSession::NearCheckinSession()
{
	locProvider = paf::common::SharedPtr<NearLocationProvider>(new NearLocationProvider());
}

/* 0x81031a50 */
NearCheckinService::NearCheckinService(NearServerApi *serverApi, NearDbManager *dbMgr,
				       void *giftDownloader)
	: m_serverApi(serverApi)
	, m_dbMgr(dbMgr)
	, m_giftDownloader(giftDownloader)
	, m_canceled(false)
{
}

/* 0x81031ac8 */
NearCheckinService::~NearCheckinService()
{
}

/* 0x81031b7a */
int NearCheckinService::OpenSession(NearCheckinSession *session, bool isAuto)
{
	if (session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	int ret = m_serverApi->Connect(&session->http);
	if (ret != 0)
		return ret;
	return nearOpenGiftSession(m_giftDownloader, &session->giftSession, isAuto);
}

/* 0x81031bbe */
int NearCheckinService::CloseSession(NearCheckinSession *session)
{
	int ret = nearCloseGiftSession(m_giftDownloader, &session->giftSession);
	if (ret == 0)
		ret = m_serverApi->Disconnect(&session->http);
	return ret;
}

/* 0x81031bde */
int NearCheckinService::CleanupOrphanedGiftDirs()
	{
		if (m_canceled)
			return 0;

		paf::vector<paf::string> diskDirs;
		paf::vector<paf::string> dbDirs;
		paf::string basePath;
		dbutil::RowidResult res;

		int ret = listReceivedGiftDirs(&diskDirs, &basePath, 200);
		if (ret != 0)
			return ret;

		if (!diskDirs.empty()) {
			dbutil::Connection *conn = m_dbMgr->GetConnection(14);
			if (conn == NULL)
				return NEAR_CORE_ERR_NOT_READY;
			ret = beginDbTransaction(conn, 1);
			if (ret != 0)
				return ret;

			paf::string sql("SELECT rowid, np_comm_id FROM tbl_gift WHERE get_flag <> 0;");
			logSql(sql);
			ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
			if (ret == 0) {
				for (int i = 0; i < res.m_rowCount; ++i) {
					dbutil::RefPtr<dbutil::Record> rec;
					ret = res.OpenRecord(i, paf::string("np_comm_id"), &rec);
					if (ret != 0)
						break;
					paf::string npCommId;
					ret = getRecordString(rec, "np_comm_id", &npCommId);
					if (ret != 0)
						break;
					dbDirs.push_back(npCommId);
				}
			}
			for (SceSize i = 0; i < diskDirs.size() && !m_canceled; ++i) {
				bool found = false;
				for (SceSize j = 0; j < dbDirs.size(); ++j) {
					if (sce_paf_strcmp(diskDirs[i].c_str(), dbDirs[j].c_str()) == 0) {
						found = true;
						break;
					}
				}
				if (!found)
					ret = removeReceivedGiftDir(diskDirs[i].c_str());
			}
			int txRet = endDbTransaction(conn, ret);
			if (txRet != 0)
				return txRet;
		}

		if (m_canceled)
			return 0;

		diskDirs.clear();
		dbDirs.clear();
		basePath.assign(NULL, 0);
		ret = listSendingGiftDirs(&diskDirs, &basePath, 100);
		if (ret != 0)
			return ret;

		if (!diskDirs.empty()) {
			dbutil::Connection *conn = m_dbMgr->GetConnection(14);
			if (conn == NULL)
				return NEAR_CORE_ERR_NOT_READY;
			ret = beginDbTransaction(conn, 1);
			if (ret != 0)
				return ret;

			paf::string sql("SELECT rowid, np_comm_id FROM tbl_send_gift;");
			logSql(sql);
			ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
			if (ret == 0) {
				for (int i = 0; i < res.m_rowCount; ++i) {
					dbutil::RefPtr<dbutil::Record> rec;
					ret = res.OpenRecord(i, paf::string("np_comm_id"), &rec);
					if (ret != 0)
						break;
					paf::string npCommId;
					ret = getRecordString(rec, "np_comm_id", &npCommId);
					if (ret != 0)
						break;
					dbDirs.push_back(npCommId);
				}
			}
			for (SceSize i = 0; i < diskDirs.size() && !m_canceled; ++i) {
				bool found = false;
				for (SceSize j = 0; j < dbDirs.size(); ++j) {
					if (sce_paf_strcmp(diskDirs[i].c_str(), dbDirs[j].c_str()) == 0) {
						found = true;
						break;
					}
				}
				if (!found)
					ret = removeSendingGiftDir(diskDirs[i].c_str());
			}
			int txRet = endDbTransaction(conn, ret);
			if (txRet != 0)
				return txRet;
		}
		return ret;
	}

/* 0x81032866 */
float NearCheckinService::addDistanceIfToday(float addDist, float curDistToday,
					     const char *lastUpdateTime, const char *nowTime)
{
	SceRtcTick utc;
	SceRtcTick localTime;
	SceDateTime dt;
	char midnightBuf[0x82];

	if (sceRtcParseRFC3339(&utc, nowTime) != 0 ||
	    sceRtcConvertUtcToLocalTime(&utc, &localTime) != 0 ||
	    sceRtcSetTick(&dt, &localTime) != 0)
		return (float)0x80104500u;

	int minute = dt.minute;
	int second = dt.second;
	int usec = dt.microsecond;
	if (sceRtcTickAddHours(&localTime, &localTime, -dt.hour) != 0 ||
	    sceRtcTickAddMinutes(&localTime, &localTime, -minute) != 0 ||
	    sceRtcTickAddSeconds(&localTime, &localTime, -second) != 0 ||
	    sceRtcTickAddMicroseconds(&localTime, &localTime, -usec) != 0 ||
	    sceRtcConvertLocalTimeToUtc(&localTime, &utc) != 0 ||
	    sceRtcFormatRFC3339(midnightBuf, &utc, 0) != 0)
		return (float)0x80104500u;

	float result = curDistToday;
	if (lastUpdateTime != NULL && sce_paf_strncmp(lastUpdateTime, midnightBuf, 0x81) >= 0)
		result = curDistToday + addDist;
	return result;
}

/* 0x8103295a */
float NearCheckinService::calcTotalDistance(const paf::vector<NearCheckinLocationEntry> *locs)
{
	float total = 0.0f;
	bool hasPrev = false;
	SceLocationLocationInfo prevPt;
	sce_paf_memset(&prevPt, 0, sizeof(prevPt));

	dbutil::Connection *conn = m_dbMgr->GetConnection(2);
	if (conn == NULL)
		return 0.0f;

	dbutil::RowidResult res;
	paf::string sql("SELECT rowid FROM tbl_spot ORDER BY record_time DESC LIMIT 1;");
	if (conn->Execute(sql, 0, NULL, &res, NULL, NULL) != 0)
		return 0.0f;

	if (res.m_rowCount > 0) {
		dbutil::RefPtr<dbutil::Record> rec;
		paf::string cols("latitude,longitude");
		if (res.OpenRecord(0, cols, &rec) == 0) {
			double lat = 0.0;
			double lon = 0.0;
			if (getRecordDouble(rec, "latitude", &lat) != 0)
				return 0.0f;
			if (getRecordDouble(rec, "longitude", &lon) != 0)
				return 0.0f;
			prevPt.latitude = lat;
			prevPt.longitude = lon;
			hasPrev = true;
		} else {
			return 0.0f;
		}
	}

	for (SceSize i = 0; i < locs->size(); ++i) {
		SceLocationLocationInfo curPt;
		sce_paf_memset(&curPt, 0, sizeof(curPt));
		curPt.latitude = (*locs)[i].latitude;
		curPt.longitude = (*locs)[i].longitude;
		if (hasPrev)
			total += (float)NearLocationRecorder::CalcDistance(&prevPt, &curPt);
		prevPt = curPt;
		hasPrev = true;
	}
	return total;
}

/* 0x81032bdc */
bool NearCheckinService::isDuplicateSpot(int hoursAgo, bool isAutoCheckin,
					 const double latLon[2], float thresholdMeters)
{
	dbutil::Connection *conn = m_dbMgr->GetConnection(2);
	if (conn == NULL)
		return false;

	paf::string sinceTime;
	if (getCurrentNetworkTimeString(&sinceTime, 2, hoursAgo) != 0)
		return false;

	paf::string sql("SELECT rowid FROM tbl_spot WHERE reserved_int_02<> ? AND reserved_int_02<> ? AND checkin_time>? ORDER BY checkin_time DESC ;");
	paf::vector<dbutil::Value> params;
	appendIntParam(params, 3);
	appendIntParam(params, 2);
	appendStringParam(params, sinceTime);

	dbutil::RowidResult res;
	if (conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL) != 0)
		return false;

	bool duplicate = false;
	float bestDist = thresholdMeters;
	SceLocationLocationInfo target;
	sce_paf_memset(&target, 0, sizeof(target));
	target.latitude = latLon[0];
	target.longitude = latLon[1];

	for (int i = 0; i < res.m_rowCount; ++i) {
		dbutil::RefPtr<dbutil::Record> rec;
		double lat = 0.0;
		double lon = 0.0;
		paf::string latCol("latitude");
		if (res.OpenRecord(i, latCol, &rec) != 0 || getRecordDouble(rec, "latitude", &lat) != 0)
			break;
		paf::string lonCol("longitude");
		if (res.OpenRecord(i, lonCol, &rec) != 0 || getRecordDouble(rec, "longitude", &lon) != 0)
			break;

		paf::string sLat1, sLon1, sLat2, sLon2;
		sLat1 = "%.4f";
		sLon1 = "%.4f";
		sLat2 = "%.4f";
		sLon2 = "%.4f";
		(void)sLat1;
		(void)sLon1;
		(void)sLat2;
		(void)sLon2;

		SceLocationLocationInfo spot;
		sce_paf_memset(&spot, 0, sizeof(spot));
		spot.latitude = lat;
		spot.longitude = lon;

		float dist = (float)NearLocationRecorder::CalcDistance(&spot, &target);
		if (dist < thresholdMeters && dist < bestDist) {
			bestDist = dist;
			bool res5 = false;
			paf::string r5Col("reserved_int_05");
			if (res.OpenRecord(i, r5Col, &rec) != 0 ||
			    getRecordBool(rec, "reserved_int_05", &res5) != 0) {
				duplicate = true;
				break;
			}
			if (isAutoCheckin) {
				duplicate = res5;
				break;
			}
			duplicate = true;
		}
	}
	return duplicate;
}

/* 0x81033086 */
bool NearCheckinService::isInsideRecentSpotArea(int hoursAgo, const double latLon[2])
{
	dbutil::Connection *conn = m_dbMgr->GetConnection(2);
	if (conn == NULL)
		return false;

	paf::string sinceTime;
	if (getCurrentNetworkTimeString(&sinceTime, 2, hoursAgo) != 0)
		return false;

	paf::string sql("SELECT rowid FROM tbl_spot WHERE (? BETWEEN area_mini_latitude AND area_max_latitude) "
			"AND (? BETWEEN area_mini_longitude AND area_max_longitude) "
			"AND reserved_int_02<> ? AND reserved_int_02<> ? AND checkin_time>?;");
	paf::vector<dbutil::Value> params;
	appendDoubleParam(params, latLon[0]);
	appendDoubleParam(params, latLon[1]);
	appendIntParam(params, 3);
	appendIntParam(params, 1);
	appendStringParam(params, sinceTime);

	dbutil::RowidResult res;
	if (conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL) != 0)
		return false;
	return res.m_rowCount > 0;
}

/* 0x81033208 */
int NearCheckinService::prepareCheckinLocations(const paf::vector<SceUInt64> *keys, bool isAuto,
						paf::list<NearGeoCoord> *outPublicCoords,
						paf::list<NearGeoCoord> *outAreaCoords,
						paf::vector<NearCheckinLocationEntry> *outLocs)
{
	if (outPublicCoords == NULL || outAreaCoords == NULL || outLocs == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	bool hasPostedLocation = true;
	bool hasPostedEmot = true;
	NearStatusFlags::GetInstance()->Initialize(m_dbMgr);
	int ret = NearStatusFlags::GetInstance()->GetFlags(&hasPostedLocation, &hasPostedEmot);
	if (ret != 0)
		return ret;

	for (SceSize i = 0; i < keys->size(); ++i) {
		dbutil::RefPtr<dbutil::Record> rec;
		m_dbMgr->OpenRecordByKey((*keys)[i], &rec);
		if (rec.m_ptr == NULL)
			return NEAR_CORE_ERR_NOT_READY;

		double lat = 0.0;
		double lon = 0.0;
		paf::string recordTime;
		paf::string address;
		int recordType = 0;
		bool isPrivate = false;

		ret = getRecordDouble(rec, "latitude", &lat);
		if (ret != 0)
			return ret;
		ret = getRecordDouble(rec, "longitude", &lon);
		if (ret != 0)
			return ret;
		ret = getRecordString(rec, "record_time", &recordTime);
		if (ret != 0)
			return ret;
		ret = getRecordString(rec, "address", &address);
		if (ret != 0)
			return ret;
		ret = getRecordInt(rec, "record_type", &recordType);
		if (ret != 0)
			return ret;
		ret = getRecordBool(rec, "private_flag", &isPrivate);
		if (ret != 0)
			return ret;

		NearGeoCoord coord;
		coord.latitude = lat;
		coord.longitude = lon;
		coord.recordTime = recordTime;

		NearCheckinLocationEntry entry;
		entry.entryKey = (SceUInt64)m_dbMgr->ExtractRowid((*keys)[i]);
		entry.recordTime = recordTime;
		entry.latitude = (float)lat;
		entry.longitude = (float)lon;
		entry.address = address;
		entry.recordType = recordType;
		entry.isPrivate = isPrivate;

		double latLon[2];
		latLon[0] = lat;
		latLon[1] = lon;

		SceLocationLocationInfo curPt;
		sce_paf_memset(&curPt, 0, sizeof(curPt));
		curPt.latitude = lat;
		curPt.longitude = lon;

		int skipArea = 1;
		if (!isInsideRecentSpotArea(-1, latLon)) {
			bool found = false;
			for (paf::list<NearGeoCoord>::iterator it = outAreaCoords->begin();
			     it != outAreaCoords->end(); ++it) {
				SceLocationLocationInfo otherPt;
				sce_paf_memset(&otherPt, 0, sizeof(otherPt));
				otherPt.latitude = it->latitude;
				otherPt.longitude = it->longitude;
				if ((float)NearLocationRecorder::CalcDistance(&otherPt, &curPt) <= 1800.0f) {
					found = true;
					break;
				}
			}
			if (!found) {
				outAreaCoords->push_back(coord);
				skipArea = 0;
			}
		}

		int skipDup = 1;
		if (!hasPostedLocation || !isDuplicateSpot(-1, isAuto, latLon, 500.0f)) {
			bool found = false;
			for (paf::list<NearGeoCoord>::iterator it = outPublicCoords->begin();
			     it != outPublicCoords->end(); ++it) {
				SceLocationLocationInfo otherPt;
				sce_paf_memset(&otherPt, 0, sizeof(otherPt));
				otherPt.latitude = it->latitude;
				otherPt.longitude = it->longitude;
				if ((float)NearLocationRecorder::CalcDistance(&otherPt, &curPt) <= 500.0f) {
					found = true;
					break;
				}
			}
			if (!found && !isPrivate) {
				outPublicCoords->push_back(coord);
				skipDup = 0;
			}
		}

		entry.privacyFlags = (skipArea ? 1 : 0) | (skipDup ? 2 : 0);
		entry.isAuto = isAuto;
		outLocs->push_back(entry);
	}
	return 0;
}

/* 0x81033782 */
int NearCheckinService::buildEmotAndStats(const paf::vector<SceUInt64> *titleKeys,
					  paf::list<NearContentsStatEntry> *outStats,
					  NearEmotInfo *outEmot)
{
	if (outStats == NULL || outEmot == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	for (SceSize i = 0; i < titleKeys->size(); ++i) {
		dbutil::RefPtr<dbutil::Record> rec;
		m_dbMgr->OpenRecordByKey((*titleKeys)[i], &rec);
		if (rec.m_ptr == NULL)
			return NEAR_CORE_ERR_NOT_READY;

		paf::string type("game");
		paf::string id;
		double level = 0.0;
		SceInt8 emot1 = 0;
		SceInt8 emot2 = 0;
		SceInt8 emot3 = 0;

		int ret = getRecordString(rec, "id", &id);
		if (ret != 0)
			return ret;
		ret = getRecordDouble(rec, "level", &level);
		if (ret != 0)
			return ret;
		ret = getRecordInt8(rec, "emoticon_01", &emot1);
		if (ret != 0)
			return ret;
		ret = getRecordInt8(rec, "emoticon_02", &emot2);
		if (ret != 0)
			return ret;
		ret = getRecordInt8(rec, "emoticon_03", &emot3);
		if (ret != 0)
			return ret;

		NearEmotEntry entry;
		entry.type = type;
		entry.id = id;
		entry.level = (SceUInt8)(int)level;
		entry.emot[0] = (SceUInt8)emot1;
		entry.emot[1] = (SceUInt8)emot2;
		entry.emot[2] = (SceUInt8)emot3;
		outEmot->entries.push_back(entry);

		dbutil::Connection *giftConn = m_dbMgr->GetConnection(14);
		if (giftConn == NULL)
			return NEAR_CORE_ERR_NOT_READY;

		paf::string sql("SELECT rowid FROM tbl_send_gift WHERE title_id=?;");
		paf::vector<dbutil::Value> params;
		appendStringParam(params, entry.id);
		dbutil::RowidResult res;
		ret = giftConn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;
		if (res.m_rowCount > 0)
			outEmot->active = true;
	}

	PlaylogTitleId apps[5];
	SceUInt32 count = 5;
	int ret = getRecentApps(&count, 10, apps);
	if (ret != 0)
		return ret;

	for (SceUInt32 i = 0; i < count; ++i) {
		PlaylogStats stats;
		ret = getPlayStats(apps[i].id, 10, &stats);
		if (ret != 0)
			return ret;
		int level = calcPlayLevel(&stats, 10);

		NearContentsStatEntry stat;
		stat.type = "game";
		stat.id = apps[i].id;
		stat.users = level;
		outStats->push_back(stat);
	}
	return 0;
}

/* 0x8103564a */
bool NearCheckinService::containsString(const paf::string &needle,
					const paf::list<paf::string> *haystack)
{
	for (paf::list<paf::string>::iterator it = haystack->begin();
	     it != haystack->end(); ++it) {
		if ((*it)[0] == needle[0] && sce_paf_strcmp(it->c_str(), needle.c_str()) == 0)
			return true;
	}
	return false;
}

/* 0x8103772a */
int NearCheckinService::loadFriendIds(int mode, paf::list<paf::string> *outIds)
{
	if (outIds == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	dbutil::RowidResult res;
	paf::string sql;
	if (mode != 2)
		return 0;

	sql = "SELECT ROWID FROM tbl_friend;";
	dbutil::Connection *conn = m_dbMgr->GetConnection(8);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		for (int i = 0; i < res.m_rowCount; ++i) {
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string col("user_id");
			ret = res.OpenRecord(i, col, &rec);
			if (ret != 0)
				break;
			paf::string userId;
			ret = getRecordString(rec, "user_id", &userId);
			if (ret != 0)
				break;
			outIds->push_back(userId);
		}
	}

	int endRet = endDbTransaction(conn, ret);
	return (endRet != 0) ? endRet : ret;
}

/* 0x8103791e */
int NearCheckinService::loadAllFriendIds(paf::list<paf::string> *outIds)
{
	if (outIds == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return loadFriendIds(2, outIds);
}

/* 0x810350e2 */
int NearCheckinService::loadDiscoveredSpots(NearCheckinSession *session,
					    paf::list<NearSpotRecord> *outSpots)
{
	if (outSpots == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	outSpots->clear();
	paf::vector<NearSpotRecord> spots;
	dbutil::RowidResult res;

	dbutil::Connection *conn = m_dbMgr->GetConnection(2);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	paf::string sql("SELECT rowid FROM tbl_spot WHERE reserved_int_03=1 ORDER BY record_time ASC;");
	ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		for (int i = 0; i < res.m_rowCount; ++i) {
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string cols("rowid, record_time, checkin_time, latitude, longitude, address, public_online_id_flag");
			ret = res.OpenRecord(i, cols, &rec);
			if (ret != 0)
				break;
			NearSpotRecord spot;
			ret = getRecordInt64(rec, "rowid", &spot.rowid);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "record_time", &spot.recordTime);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "checkin_time", &spot.checkinTime);
			if (ret != 0)
				break;
			ret = getRecordFloat(rec, "latitude", &spot.latitude);
			if (ret != 0)
				break;
			ret = getRecordFloat(rec, "longitude", &spot.longitude);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "address", &spot.address);
			if (ret != 0)
				break;
			ret = getRecordBool(rec, "public_online_id_flag", &spot.publicOnlineIdFlag);
			if (ret != 0)
				break;
			spots.push_back(spot);
		}
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		return endRet;
	if (ret != 0)
		return ret;

	for (SceSize i = 0; i < spots.size(); ++i) {
		NearSpotRecord item = spots[i];
		if (item.address.size() == 0) {
			int lang = 0;
			ret = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang);
			if (ret != 0)
				return ret;
			session->locProvider->GetLocation(lang, 1, &item.address);
		}
		outSpots->push_back(item);
	}
	return 0;
}

/* 0x81037936 */
int NearCheckinService::loadPendingSpots(NearCheckinSession *session, bool includeAll,
					 paf::list<NearSpotRecord> *outSpots)
{
	if (outSpots == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::vector<NearSpotRecord> spots;
	dbutil::RowidResult res;

	dbutil::Connection *conn = m_dbMgr->GetConnection(2);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = beginDbTransaction(conn, 1);
	if (ret != 0)
		return ret;

	const char *queryStr = includeAll
		? "SELECT rowid FROM tbl_spot WHERE status=1 ORDER BY record_time ASC;"
		: "SELECT rowid FROM tbl_spot WHERE status=1 AND checkin_time=(SELECT MAX(checkin_time) FROM tbl_spot) ORDER BY record_time ASC;";
	paf::string sql(queryStr);
	ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret == 0) {
		for (int i = 0; i < res.m_rowCount; ++i) {
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string cols("rowid, record_time, checkin_time, latitude, longitude, address, public_online_id_flag");
			ret = res.OpenRecord(i, cols, &rec);
			if (ret != 0)
				break;
			NearSpotRecord spot;
			ret = getRecordInt64(rec, "rowid", &spot.rowid);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "record_time", &spot.recordTime);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "checkin_time", &spot.checkinTime);
			if (ret != 0)
				break;
			ret = getRecordFloat(rec, "latitude", &spot.latitude);
			if (ret != 0)
				break;
			ret = getRecordFloat(rec, "longitude", &spot.longitude);
			if (ret != 0)
				break;
			ret = getRecordString(rec, "address", &spot.address);
			if (ret != 0)
				break;
			ret = getRecordBool(rec, "public_online_id_flag", &spot.publicOnlineIdFlag);
			if (ret != 0)
				break;
			spots.push_back(spot);
		}
	}

	int endRet = endDbTransaction(conn, ret);
	if (endRet != 0)
		return endRet;
	if (ret != 0)
		return ret;

	for (SceSize i = 0; i < spots.size(); ++i) {
		NearSpotRecord item = spots[i];
		if (item.address.size() == 0) {
			int lang = 0;
			ret = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang);
			if (ret != 0)
				return ret;
			session->locProvider->GetLocation(lang, 1, &item.address);
		}
		outSpots->push_back(item);
	}
	return 0;
}

/* 0x81036614 */
int NearCheckinService::loadSpotRankItems(int rankType, int spotId,
					  NearRankCompareItem *outItems,
					  int *inOutCount, bool *refreshed)
{
	int maxCount = *inOutCount;
	dbutil::RowidResult res;
	paf::string sql;
	paf::vector<dbutil::Value> params;
	dbutil::RefPtr<dbutil::Statement> stmt;

	dbutil::Connection *conn = m_dbMgr->GetConnection(4);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	sql = "SELECT rowid,rank,title_id,users,level,attention_mark FROM tbl_rank_item WHERE spot_id=? AND type=? ORDER BY rank ASC;";
	appendIntParam(params, spotId);
	appendIntParam(params, rankType);

	int ret = conn->Prepare(sql, &stmt);
	if (ret != 0)
		return ret;
	ret = stmt->Bind(1, &params[0], false);
	if (ret != 0)
		return ret;
	ret = stmt->Bind(2, &params[1], false);
	if (ret != 0)
		return ret;

	*inOutCount = 0;
	for (;;) {
		int stepRet = stmt->Step(1);
		if (stepRet == 1)
			break;
		if (stepRet != 0)
			return stepRet;

		if (*inOutCount < maxCount) {
			NearRankCompareItem &item = outItems[*inOutCount];
			dbutil::Value val;
			ret = stmt->GetValue(0, &val);
			if (ret != 0)
				return ret;
			if (val.type == 1)
				item.rowid = (int)val.data.integer;

			ret = stmt->GetValue(1, &val);
			if (ret != 0)
				return ret;
			if (sce_paf_strcmp(val.name, "rank") == 0 && val.type == 1)
				item.rank = (int)val.data.integer;

			ret = stmt->GetValue(2, &val);
			if (ret != 0)
				return ret;
			if (sce_paf_strcmp(val.name, "title_id") == 0 && val.type == 3)
				sce_paf_strncpy(item.titleId, val.data.text, 0x21);

			ret = stmt->GetValue(3, &val);
			if (ret != 0)
				return ret;
			if (sce_paf_strcmp(val.name, "users") == 0 && val.type == 1)
				item.users = (int)val.data.integer;

			ret = stmt->GetValue(4, &val);
			if (ret != 0)
				return ret;
			if (sce_paf_strcmp(val.name, "level") == 0 && val.type == 2)
				item.level = (float)val.data.real;

			item.isEligible = 1;
			if (NearTitleIdList::GetInstance()->HasTitleId(item.titleId, refreshed))
				item.isEligible = 0;
		}
		(*inOutCount)++;
	}

	sql = "SELECT tbl_title.rowid,tbl_title.id,tbl_title.new_flag,tbl_title.browse_time,tbl_title.encounter_time "
	      "FROM tbl_title WHERE tbl_title.id IN (SELECT tbl_rank_item.title_id FROM tbl_rank_item WHERE (tbl_rank_item.spot_id=? AND tbl_rank_item.type=? ));";
	params.clear();
	appendIntParam(params, spotId);
	appendIntParam(params, rankType);
	stmt.Clear();

	ret = conn->Prepare(sql, &stmt);
	if (ret != 0)
		return ret;
	ret = stmt->Bind(1, &params[0], false);
	if (ret != 0)
		return ret;
	ret = stmt->Bind(2, &params[1], false);
	if (ret != 0)
		return ret;

	for (;;) {
		int stepRet = stmt->Step(1);
		if (stepRet == 1)
			break;
		if (stepRet != 0)
			return stepRet;

		dbutil::Value val;
		char titleId[0x21];
		sce_paf_memset(titleId, 0, sizeof(titleId));

		ret = stmt->GetValue(1, &val);
		if (ret != 0)
			return ret;
		if (sce_paf_strcmp(val.name, "id") == 0 && val.type == 3)
			sce_paf_strncpy(titleId, val.data.text, 0x21);

		ret = stmt->GetValue(2, &val);
		if (ret != 0)
			return ret;
		int newFlag = 1;
		if (sce_paf_strcmp(val.name, "new_flag") == 0 && val.type == 1)
			newFlag = (int)val.data.integer;

		bool exclude = (newFlag == 0);
		if (!exclude) {
			SceRtcTick nowTick;
			if (getCurrentNetworkTick(&nowTick) == 0) {
				SceRtcTick browseTick = nowTick;
				SceRtcTick encTick = nowTick;
				char timeBuf[0x81];
				bool ok = (stmt->GetValue(3, &val) == 0);
				if (ok && sce_paf_strcmp(val.name, "browse_time") == 0 && val.type == 3) {
					sce_paf_strncpy(timeBuf, val.data.text, 0x81);
					ok = (sceRtcParseRFC3339(&browseTick, timeBuf) == 0 &&
					      sceRtcTickAddDays(&browseTick, &browseTick, 3) == 0);
				}
				if (ok && stmt->GetValue(4, &val) == 0) {
					if (sce_paf_strcmp(val.name, "encounter_time") == 0 && val.type == 3) {
						sce_paf_strncpy(timeBuf, val.data.text, 0x81);
						ok = (sceRtcParseRFC3339(&encTick, timeBuf) == 0 &&
						      sceRtcTickAddDays(&encTick, &encTick, 7) == 0);
					}
					if (ok && (nowTick.tick > browseTick.tick || nowTick.tick > encTick.tick))
						exclude = true;
				}
			}
		}

		if (exclude) {
			for (int i = 0; i < *inOutCount && i < maxCount; ++i) {
				if (sce_paf_strncmp(outItems[i].titleId, titleId, 0x21) == 0)
					outItems[i].isEligible = 0;
			}
		}
	}
	return 0;
}

/* 0x81036b1c */
int NearCheckinService::compareSpotRankings(int rankType, int curSpotId, int prevSpotId,
					    int *outRankChanges, int *outCount,
					    NearRepTitleResult *outResult, int *outScore,
					    bool *refreshed)
{
	static const unsigned char kRankScoreWeights[10] = {
		6, 5, 4, 3, 3, 2, 2, 2, 1, 1
	};

	NearRankCompareItem curItems[10];
	NearRankCompareItem prevItems[10];
	sce_paf_memset(curItems, 0, sizeof(curItems));
	sce_paf_memset(prevItems, 0, sizeof(prevItems));

	int curCount = 10;
	int prevCount = 10;
	int bestNewIdx = -1;
	int bestHighIdx = -1;
	int bestRiseIdx = -1;
	int bestDelta = -4;
	*outScore = 0;

	int ret = loadSpotRankItems(rankType, curSpotId, curItems, &curCount, refreshed);
	if (ret != 0)
		return ret;

	*outCount = curCount;
	if (prevSpotId != -1) {
		ret = loadSpotRankItems(rankType, prevSpotId, prevItems, &prevCount, refreshed);
		if (ret != 0)
			return ret;
	}

	dbutil::Connection *conn = m_dbMgr->GetConnection(4);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	for (int i = 0; i < curCount; ++i) {
		if (curItems[i].isEligible != 0 && bestNewIdx == -1) {
			int reason = 0;
			if (rankType == 1) {
				reason = 3;
			} else if (rankType == 0) {
				if (i < 5)
					reason = 2;
			} else {
				return NEAR_CORE_ERR_NOT_READY;
			}
			if (reason != 0) {
				paf::string sql("SELECT ROWID FROM tbl_spot WHERE representative_title_id=?;");
				paf::vector<dbutil::Value> params;
				appendStringParam(params, curItems[i].titleId);
				dbutil::RowidResult res;
				if (conn->Execute(sql, (int)params.size(), &params[0],
						  &res, NULL, NULL) == 0 && res.m_rowCount == 0) {
					outResult->reason = reason;
					bestNewIdx = i;
				}
			}
		}

		if (prevSpotId < 0) {
			outRankChanges[i] = 0;
			*outScore = 34;
			if (rankType == 1) {
				if (bestHighIdx == -1) {
					if (outResult->reason == 0 || outResult->reason > 5)
						outResult->reason = 5;
					bestHighIdx = i;
				}
			} else if (bestRiseIdx == -1) {
				if (outResult->reason == 0 || outResult->reason > 4)
					outResult->reason = 4;
				bestRiseIdx = i;
			}
		} else {
			int prevIdx = 0;
			for (; prevIdx < prevCount; ++prevIdx) {
				if (sce_paf_strncmp(curItems[i].titleId, prevItems[prevIdx].titleId, 0x21) == 0)
					break;
			}
			if (prevIdx < prevCount) {
				int curRank = curItems[i].rank;
				int prevRank = prevItems[prevIdx].rank;
				if (curRank < prevRank)
					outRankChanges[i] = 1;
				else if (curRank > prevRank)
					outRankChanges[i] = 2;
				else
					outRankChanges[i] = 0;
				*outScore += kRankScoreWeights[curRank - 1] + 2 * kRankScoreWeights[prevRank - 1];
				if (i - prevIdx < bestDelta && rankType == 0) {
					if (outResult->reason == 0 || outResult->reason > 6)
						outResult->reason = 6;
					bestDelta = i - prevIdx;
					bestRiseIdx = i;
				}
			} else {
				outRankChanges[i] = 1;
				if (i - 9 < bestDelta) {
					if (rankType == 1) {
						if (outResult->reason == 0 || outResult->reason > 5)
							outResult->reason = 5;
						bestHighIdx = i;
					} else {
						if (outResult->reason == 0 || outResult->reason > 4)
							outResult->reason = 4;
						bestRiseIdx = i;
					}
					bestDelta = i - prevIdx;
				}
			}
		}

		if (outRankChanges[i] != 0) {
			paf::string sql("UPDATE tbl_rank_item SET rank_change=? WHERE rowid=?;");
			paf::vector<dbutil::Value> params;
			appendIntParam(params, outRankChanges[i]);
			appendIntParam(params, curItems[i].rowid);
			ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
			if (ret != 0)
				return NEAR_CORE_ERR_NOT_READY;
		}
	}

	if (curCount <= 0)
		*outScore = 34;
	*outScore /= 2;
	if (bestNewIdx != -1)
		sce_paf_strncpy(outResult->firstTitle, curItems[bestNewIdx].titleId, 0x21);
	if (bestHighIdx != -1)
		sce_paf_strncpy(outResult->highLevelNewTitle, curItems[bestHighIdx].titleId, 0x21);
	if (bestRiseIdx != -1)
		sce_paf_strncpy(outResult->risingTitle, curItems[bestRiseIdx].titleId, 0x21);
	if (curCount > 0)
		sce_paf_strncpy(outResult->topTitle, curItems[0].titleId, 0x21);
	return 0;
}

/* 0x8103568c */
int NearCheckinService::checkUserEncounters(const NearSpotRecord *spot, bool *outFound,
					    paf::string *outUserId, int *outReason,
					    int *outEncounters)
{
	dbutil::RowidResult res;
	dbutil::RefPtr<dbutil::Record> rec;
	paf::list<paf::string> friendList;

	if (spot == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	dbutil::Connection *conn = m_dbMgr->GetConnection(7);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	int ret = NearCoreNpListManager::GetInstance()->GetFriendList(&friendList);
	if (ret != 0)
		return ret;

	*outFound = false;
	paf::string sql(
		"SELECT rowid FROM tbl_user WHERE encounter_time = ? "
		"AND number_of_encounters >= 5 AND (number_of_encounters % 5) = 0 "
		"ORDER BY number_of_encounters DESC;");
	paf::vector<dbutil::Value> params;
	appendStringParam(params, spot->recordTime.c_str());

	ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
	if (ret != 0)
		return ret;

	for (int i = 0; i < res.m_rowCount; ++i) {
		ret = res.OpenRecord(i, paf::string("user_id, number_of_encounters"), &rec);
		if (ret != 0)
			return ret;
		ret = getRecordString(rec, "user_id", outUserId);
		if (ret != 0)
			return ret;
		ret = getRecordInt(rec, "number_of_encounters", outEncounters);
		if (ret != 0)
			return ret;

		if (friendList.size() == 0 && containsString(*outUserId, &m_pendingTitles)) {
			*outReason = 1;
			*outFound = true;
			return 0;
		}
		bool notFriend = !containsString(*outUserId, &friendList);
		*outFound = notFriend;
		if (notFriend && containsString(*outUserId, &m_pendingTitles)) {
			*outReason = 1;
			*outFound = true;
			return 0;
		}
		*outFound = false;
	}

	if (friendList.size() == 0) {
		*outFound = false;
		return 0;
	}

	sql = "SELECT rowid FROM tbl_user WHERE encounter_time = ? AND number_of_encounters = 1;";
	params.clear();
	appendStringParam(params, spot->recordTime.c_str());
	ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
	if (ret != 0)
		return ret;

	for (int i = 0; i < res.m_rowCount; ++i) {
		ret = res.OpenRecord(i, paf::string("user_id, number_of_encounters"), &rec);
		if (ret != 0)
			return ret;
		ret = getRecordString(rec, "user_id", outUserId);
		if (ret != 0)
			return ret;
		ret = getRecordInt(rec, "number_of_encounters", outEncounters);
		if (ret != 0)
			return ret;

		if (containsString(*outUserId, &friendList) &&
		    containsString(*outUserId, &m_pendingTitles)) {
			*outReason = 2;
			*outFound = true;
			return 0;
		}
	}

	sql = "SELECT rowid FROM tbl_user WHERE encounter_time = ? "
	      "AND number_of_encounters >= 10 AND (number_of_encounters % 10) == 0 "
	      "ORDER BY number_of_encounters DESC;";
	params.clear();
	appendStringParam(params, spot->recordTime.c_str());
	ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
	if (ret != 0)
		return ret;

	for (int i = 0; i < res.m_rowCount; ++i) {
		ret = res.OpenRecord(i, paf::string("user_id, number_of_encounters"), &rec);
		if (ret != 0)
			return ret;
		ret = getRecordString(rec, "user_id", outUserId);
		if (ret != 0)
			return ret;
		ret = getRecordInt(rec, "number_of_encounters", outEncounters);
		if (ret != 0)
			return ret;

		if (containsString(*outUserId, &friendList) &&
		    containsString(*outUserId, &m_pendingTitles)) {
			*outReason = 3;
			*outFound = true;
			return 0;
		}
	}

	*outFound = false;
	return 0;
}

/* 0x810370fe */
int NearCheckinService::updateRepresentativeTitle(const NearSpotRecord *spot,
						  const double bounds[4],
						  int *outScore,
						  bool *refreshed)
{
	dbutil::RowidResult res;
	paf::string sql;
	paf::vector<dbutil::Value> params;
	NearRepTitleResult rep0;
	NearRepTitleResult rep1;
	int rankChanges0[10];
	int rankChanges1[10];
	int count0 = 0;
	int count1 = 0;
	int score0 = 0;
	int score1 = 0;
	int curSpotId = -1;
	int prevSpotId = -1;

	sce_paf_memset(&rep0, 0, sizeof(rep0));
	sce_paf_memset(&rep1, 0, sizeof(rep1));

	dbutil::Connection *conn = m_dbMgr->GetConnection(2);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	sql = "SELECT rowid FROM tbl_spot WHERE "
	      "area_mini_latitude>=? AND area_mini_latitude<=? AND "
	      "area_mini_longitude>=? AND area_mini_longitude<=? AND "
	      "area_max_latitude>=? AND area_max_latitude<=? AND "
	      "area_max_longitude>=? AND area_max_longitude<=? "
	      "ORDER BY checkin_time DESC;";
	static const double kCoordEpsilon = 0.0005;
	appendDoubleParam(params, bounds[0] - kCoordEpsilon);
	appendDoubleParam(params, bounds[0] + kCoordEpsilon);
	appendDoubleParam(params, bounds[1] - kCoordEpsilon);
	appendDoubleParam(params, bounds[1] + kCoordEpsilon);
	appendDoubleParam(params, bounds[2] - kCoordEpsilon);
	appendDoubleParam(params, bounds[2] + kCoordEpsilon);
	appendDoubleParam(params, bounds[3] - kCoordEpsilon);
	appendDoubleParam(params, bounds[3] + kCoordEpsilon);

	int ret = conn->Execute(sql, (int)params.size(), &params[0], &res, NULL, NULL);
	if (ret != 0)
		return ret;
	if (res.m_rowCount == 0)
		return NEAR_CORE_ERR_NOT_READY;

	dbutil::RefPtr<dbutil::Record> rec;
	ret = res.OpenRecord(0, paf::string("rowid, checkin_time,number_of_users"), &rec);
	if (ret != 0)
		return ret;
	dbutil::Value val;
	ret = rec.m_ptr->GetValue(paf::string("rowid"), &val);
	if (ret != 0)
		return ret;
	if (val.type == 1)
		curSpotId = (int)val.data.integer;

	if (res.m_rowCount > 1) {
		ret = res.OpenRecord(1, paf::string("rowid, checkin_time"), &rec);
		if (ret != 0)
			return ret;
		ret = rec.m_ptr->GetValue(paf::string("rowid"), &val);
		if (ret != 0)
			return ret;
		if (val.type == 1)
			prevSpotId = (int)val.data.integer;
	}
	rec = dbutil::RefPtr<dbutil::Record>();

	ret = compareSpotRankings(0, curSpotId, prevSpotId, rankChanges0,
				  &count0, &rep0, &score0, refreshed);
	if (ret != 0)
		return ret;
	ret = compareSpotRankings(1, curSpotId, prevSpotId, rankChanges1,
				  &count1, &rep1, &score1, refreshed);
	if (ret != 0)
		return ret;

	*outScore = (score1 < score0) ? score1 : score0;

	int repReason = 0;
	const char *repTitle = "";
	if (rep1.firstTitle[0] != '\0') {
		repReason = 2;
		repTitle = rep1.firstTitle;
	} else if (rep0.firstTitle[0] != '\0') {
		repReason = 2;
		repTitle = rep0.firstTitle;
	} else if (rep0.risingTitle[0] != '\0' && rep0.reason == 4) {
		repReason = 4;
		repTitle = rep0.risingTitle;
	} else if (rep1.highLevelNewTitle[0] != '\0' && rep1.reason == 5) {
		repReason = 3;
		repTitle = rep1.highLevelNewTitle;
	} else if (rep0.risingTitle[0] != '\0' && rep0.reason == 6) {
		repReason = 4;
		repTitle = rep0.risingTitle;
	} else if (rep0.topTitle[0] != '\0') {
		repReason = 0;
		repTitle = rep0.topTitle;
	}

	sql = "UPDATE tbl_spot SET representative_title_id=?,representative_title_reason=? WHERE rowid=?;";
	params.clear();
	appendStringParam(params, repTitle);
	appendIntParam(params, repReason);
	appendInt64Param(params, spot->rowid);
	ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	if (ret != 0)
		return ret;

	if (repReason == 3) {
		sql = "UPDATE tbl_rank_item SET attention_mark=? WHERE spot_id=? AND (type=? OR type=? ) AND title_id=? ;";
		params.clear();
		appendIntParam(params, 3);
		appendIntParam(params, curSpotId);
		appendIntParam(params, 1);
		appendIntParam(params, 0);
		appendStringParam(params, repTitle);
		ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
		if (ret != 0)
			return ret;
	}

	bool foundUser = false;
	paf::string userJid;
	int userReason = 0;
	int userEncounters = 0;
	ret = checkUserEncounters(spot, &foundUser, &userJid, &userReason, &userEncounters);
	if (ret != 0)
		return ret;

	if (foundUser) {
		sql = "UPDATE tbl_spot SET representative_user_jid = ?,representative_user_reason = ?,representative_user_number_of_encounters = ? WHERE rowid = ?;";
		params.clear();
		appendStringParam(params, userJid.c_str());
		appendIntParam(params, userReason);
		appendIntParam(params, userEncounters);
		appendInt64Param(params, spot->rowid);
		ret = conn->Execute(sql, (int)params.size(), &params[0], NULL, NULL, NULL);
	}
	return ret;
}

/* 0x81033d9a */
int NearCheckinService::ExecuteCheckin(NearCheckinSession *session, const NearCheckinRequest *req)
	{
		if (session == NULL || req == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (m_dbMgr == NULL || m_serverApi == NULL)
			return NEAR_CORE_ERR_NOT_READY;

		m_canceled = false;
		paf::string selfJid;
		int ret = session->auth.getSelfJid(&selfJid);
		if (ret != 0)
			return ret;

		paf::list<NearPositionEntry> positions;
		paf::list<NearContentPostEntry> contents;
		paf::list<paf::string> tags;
		paf::list<NearGeoCoord> publicCoords;
		paf::list<NearGeoCoord> areaCoords;
		paf::vector<NearCheckinLocationEntry> checkinLocs;
		paf::list<NearContentsStatEntry> statEntries;
		paf::vector<SceUInt64> titleKeys;
		paf::vector<SceUInt64> locKeys;
		NearEmotInfo emotInfo;

		buildEmotAndStats(&titleKeys, &statEntries, &emotInfo);
		prepareCheckinLocations(&locKeys, req->isAuto, &publicCoords, &areaCoords, &checkinLocs);

		if (req->discloseOnlineId) {
			ret = m_serverApi->PostLocation(&session->http, "", selfJid.c_str(),
							&positions, &tags, &emotInfo);
		} else {
			ret = m_serverApi->PostEmptyLocation(&session->http, "", selfJid.c_str());
		}
		if (ret != 0)
			return ret;

		if (req->hasNpTitles) {
			ret = m_serverApi->PostGeoPlayLog(&session->http, "", selfJid.c_str(),
							  &positions, &contents);
			if (ret != 0)
				return ret;
		}

		dbutil::Connection *locConn = m_dbMgr->GetConnection(1);
		if (locConn == NULL)
			return NEAR_CORE_ERR_NOT_READY;

		ret = beginDbTransaction(locConn, 1);
		if (ret != 0)
			return ret;

		paf::string now;
		ret = getCurrentNetworkTimeString(&now, 0, 0);
		if (ret == 0) {
			paf::vector<dbutil::Value> locParams;
			appendStringParam(locParams, now);
			appendInt64Param(locParams, req->spotState);
			paf::string updLoc("UPDATE tbl_location SET checkin_flag=1, checkin_time=? WHERE rowid=?;");
			ret = locConn->Execute(updLoc, locParams.size(), &locParams[0], NULL, NULL, NULL);
		}
		int txRet = endDbTransaction(locConn, ret);
		if (txRet != 0)
			return txRet;
		if (ret != 0)
			return ret;

		dbutil::Connection *statusConn = m_dbMgr->GetConnection(15);
		if (statusConn != NULL && beginDbTransaction(statusConn, 1) == 0) {
			int publicUpdates = 0;
			int spotCount = 0;
			double travelDist = 0.0;
			double distToday = 0.0;
			paf::string distTime;
			dbutil::RowidResult res;
			paf::string selSql("SELECT rowid FROM tbl_status;");
			int qRet = statusConn->Execute(selSql, 0, NULL, &res, NULL, NULL);
			if (qRet == 0 && res.m_rowids.size() > 0) {
				dbutil::RefPtr<dbutil::Record> rec;
				if (res.OpenRecord(0, paf::string("number_of_public_updates, number_of_spots, travel_distance, distance_today, distance_today_update_time"), &rec) == 0) {
					getRecordInt(rec, "number_of_public_updates", &publicUpdates);
					getRecordInt(rec, "number_of_spots", &spotCount);
					float fTravel = 0.0f;
					float fToday = 0.0f;
					getRecordFloat(rec, "travel_distance", &fTravel);
					getRecordFloat(rec, "distance_today", &fToday);
					travelDist = fTravel;
					distToday = fToday;
					getRecordString(rec, "distance_today_update_time", &distTime);
				}
			}
			float addDist = calcTotalDistance(&checkinLocs);
			float newDistToday = addDistanceIfToday(addDist, (float)distToday,
								distTime.c_str(), now.c_str());
			travelDist += addDist;
			distToday = newDistToday;

			paf::vector<dbutil::Value> updParams;
			appendIntParam(updParams, publicUpdates + 1);
			appendIntParam(updParams, spotCount + 1);
			appendIntParam(updParams, (int)travelDist);
			appendIntParam(updParams, (int)distToday);
			appendStringParam(updParams, now);
			paf::string updStatus(
				"UPDATE tbl_status SET number_of_public_updates=?, "
				"number_of_spots=?, travel_distance=?, distance_today=?, "
				"distance_today_update_time=?;");
			qRet = statusConn->Execute(updStatus, updParams.size(), &updParams[0],
						   NULL, NULL, NULL);
			endDbTransaction(statusConn, qRet);
		}

		dbutil::Connection *spotConn = m_dbMgr->GetConnection(2);
		if (spotConn != NULL && beginDbTransaction(spotConn, 1) == 0) {
			paf::vector<dbutil::Value> insParams;
			appendIntParam(insParams, 1);
			appendStringParam(insParams, now);
			appendStringParam(insParams, now);
			appendIntParam(insParams, 0);
			appendIntParam(insParams, 0);
			appendIntParam(insParams, 0);
			appendIntParam(insParams, 0);
			appendIntParam(insParams, 0);
			appendIntParam(insParams, 0);
			appendStringParam(insParams, "");
			appendIntParam(insParams, req->discloseOnlineId ? 1 : 0);
			appendIntParam(insParams, 1);
			appendIntParam(insParams, 0);
			appendIntParam(insParams, req->isAuto ? 1 : 0);
			appendIntParam(insParams, 0);
			appendStringParam(insParams, req->titleId);
			appendIntParam(insParams, 0);
			paf::string insSpot(
				"INSERT INTO tbl_spot(status, record_time, checkin_time, "
				"record_type, update_type, area_type, reserved_int_02, "
				"latitude, longitude, address, public_online_id_flag, "
				"checkin_flag, first_use_reason, auto_transition, "
				"reserved_int_04, reserved_text_01, reserved_int_05) "
				"VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
			int qRet = spotConn->Execute(insSpot, insParams.size(), &insParams[0],
						     NULL, NULL, NULL);
			endDbTransaction(spotConn, qRet);
		}
		if (req->titleId.size() != 0) {
			/* Load sending gift icon and payload (0x8103e1aa path) */
			paf::string iconPath;
			paf::string dataPath;
			getSendingGiftImagePath(req->titleId.c_str(), 0, &iconPath);
			getSendingGiftDataPath(req->titleId.c_str(), 0, &dataPath);
		}
		NearStatusFlags::GetInstance()->SetFlags(true, true);
		NearStatusFlags::GetInstance()->Finalize();
		CleanupOrphanedGiftDirs();
		return 0;
	}

/* 0x81037ec6 */
int NearCheckinService::ExecuteDiscover(NearCheckinSession *session, NearDiscoverRequest *req)
	{
		if (session == NULL || req == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (m_dbMgr == NULL || m_serverApi == NULL)
			return NEAR_CORE_ERR_NOT_READY;

		m_canceled = false;
		paf::string selfJid;
		int ret = session->auth.getSelfJid(&selfJid);
		if (ret != 0)
			return ret;

		NearContentsStatsResult stats;
		ret = m_serverApi->GetLocalContentsStatistics(&session->http, 0.0, 0.0, 0, 50,
							      "title", "users", &stats);
		if (ret != 0)
			return ret;

		paf::list<NearNeighborInfo> neighbors;
		paf::list<paf::string> tags;
		ret = m_serverApi->SearchNeighbor(&session->http, 0.0, 0.0, selfJid.c_str(),
						  NULL, 50, &tags, &neighbors);
		if (ret != 0)
			return ret;

		paf::string now;
		ret = getCurrentNetworkTimeString(&now, 0, 0);
		if (ret != 0)
			return ret;

		NearTitleIdList *titleList = NearTitleIdList::GetInstance();
		void *titleSession = NULL;
		bool hasTitleSession = (titleList->OpenSession(&titleSession) == 0);

		dbutil::Connection *titleConn = m_dbMgr->GetConnection(6);
		if (titleConn != NULL && beginDbTransaction(titleConn, 1) == 0) {
			int qRet = 0;
			for (paf::vector<NearContentsStatEntry>::iterator it = stats.items.begin();
			     it != stats.items.end(); ++it) {
				if (m_canceled) {
					qRet = NEAR_CORE_ERR_CANCELED;
					break;
				}
				paf::vector<dbutil::Value> selParams;
				appendStringParam(selParams, it->id);
				dbutil::RowidResult res;
				paf::string selSql("SELECT rowid, status FROM tbl_title WHERE id=?;");
				qRet = titleConn->Execute(selSql, selParams.size(), &selParams[0],
							  &res, NULL, NULL);
				if (qRet == 0 && res.m_rowids.size() == 0) {
					paf::vector<dbutil::Value> insParams;
					appendStringParam(insParams, it->id);
					appendStringParam(insParams, now);
					paf::string insSql(
						"INSERT INTO tbl_title(id, new_flag, encounter_time) "
						"VALUES(?, 1, ?);");
					qRet = titleConn->Execute(insSql, insParams.size(),
								  &insParams[0], NULL, NULL, NULL);
				} else if (qRet == 0) {
					paf::vector<dbutil::Value> updParams;
					appendStringParam(updParams, now);
					appendStringParam(updParams, it->id);
					paf::string updSql(
						"UPDATE tbl_title SET encounter_time=min(encounter_time, ?) "
						"WHERE id=?;");
					qRet = titleConn->Execute(updSql, updParams.size(),
								  &updParams[0], NULL, NULL, NULL);
				}
				if (hasTitleSession) {
					NearTmdbTitleInfoRaw rawInfo;
					int httpStatus = 0;
					if (titleList->GetTitleInfo(titleSession, it->id.c_str(),
								    &rawInfo, 0, &httpStatus, 0) == 0) {
						paf::vector<dbutil::Value> metaParams;
						appendStringParam(metaParams, rawInfo.name);
						appendStringParam(metaParams, rawInfo.iconUrl);
						appendIntParam(metaParams, rawInfo.parentalLevel);
						appendIntParam(metaParams, 1);
						appendStringParam(metaParams, rawInfo.contentId);
						appendStringParam(metaParams, it->id);
						paf::string metaSql(
							"UPDATE tbl_title SET name=?, thumbnail_path=?, "
							"rating=?, status=?, content_id=? WHERE id=?;");
						titleConn->Execute(metaSql, metaParams.size(),
								   &metaParams[0], NULL, NULL, NULL);
					}
				}
			}
			endDbTransaction(titleConn, qRet);
		}
		if (hasTitleSession)
			titleList->CloseSession(titleSession);

		dbutil::Connection *userConn = m_dbMgr->GetConnection(5);
		if (userConn != NULL && beginDbTransaction(userConn, 1) == 0) {
			int qRet = 0;
			for (paf::list<NearNeighborInfo>::iterator it = neighbors.begin();
			     it != neighbors.end(); ++it) {
				if (m_canceled) {
					qRet = NEAR_CORE_ERR_CANCELED;
					break;
				}
				paf::vector<dbutil::Value> delParams;
				appendStringParam(delParams, it->jid);
				paf::string delSql("DELETE FROM tbl_play_log WHERE user_id=?;");
				userConn->Execute(delSql, delParams.size(), &delParams[0],
						  NULL, NULL, NULL);

				for (paf::list<NearEmotEntry>::iterator cIt = it->contents.begin();
				     cIt != it->contents.end(); ++cIt) {
					paf::vector<dbutil::Value> plParams;
					appendStringParam(plParams, cIt->id);
					appendStringParam(plParams, it->jid);
					appendStringParam(plParams, now);
					appendIntParam(plParams, (int)cIt->level);
					appendIntParam(plParams, (int)cIt->emot[0]);
					appendIntParam(plParams, (int)cIt->emot[1]);
					appendIntParam(plParams, (int)cIt->emot[2]);
					paf::string plSql(
						"INSERT INTO tbl_play_log(title_id, user_id, last_play_time, "
						"level, emoticon_01, emoticon_02, emoticon_03) "
						"VALUES(?, ?, ?, ?, ?, ?, ?);");
					userConn->Execute(plSql, plParams.size(), &plParams[0],
							  NULL, NULL, NULL);
				}

				paf::vector<dbutil::Value> usrSelParams;
				appendStringParam(usrSelParams, it->jid);
				dbutil::RowidResult usrRes;
				paf::string usrSelSql("SELECT ROWID FROM tbl_user WHERE user_id=?");
				if (userConn->Execute(usrSelSql, usrSelParams.size(), &usrSelParams[0],
						      &usrRes, NULL, NULL) == 0) {
					if (usrRes.m_rowids.size() == 0) {
						NearTableCapRequest capReq;
						sce_paf_memset(&capReq, 0, sizeof(capReq));
						capReq.tableId = 7;
						capReq.insertCount = 1;
						qRet = m_dbMgr->EnsureTableCapacity(&capReq);
						if (qRet != 0)
							break;

						paf::vector<dbutil::Value> usrInsParams;
						appendStringParam(usrInsParams, it->jid);
						appendStringParam(usrInsParams, "");
						appendStringParam(usrInsParams, now);
						appendStringParam(usrInsParams, now);
						appendIntParam(usrInsParams, 0);
						appendIntParam(usrInsParams, 0);
						appendIntParam(usrInsParams, 0);
						appendIntParam(usrInsParams, 0);
						appendBoolParam(usrInsParams, false);
						appendStringParam(usrInsParams, "");
						paf::string usrInsSql(
							"INSERT INTO tbl_user(user_id, number_of_encounters, "
							"encounter_address, new_flag, encounter_time, update_time, "
							"encounter_latitude, encounter_longitude, encounter_distance, "
							"reserved_int_01, gift_owner_flag, reserved_text_01 ) "
							"VALUES(?, 1, ?, 1, ?, ?, ?, ?, ?, ?, ?, ?);");
						userConn->Execute(usrInsSql, usrInsParams.size(),
								  &usrInsParams[0], NULL, NULL, NULL);
					} else if (usrRes.m_rowCount == 1) {
						dbutil::RefPtr<dbutil::Record> usrRec;
						paf::string prevTime;
						paf::string allCols("*");
						if (usrRes.OpenRecord(0, allCols, &usrRec) == 0) {
							getRecordString(usrRec, "reserved_text_01", &prevTime);
							paf::string usrUpdSql;
							if (prevTime.size() != 0 && sce_paf_strcmp(prevTime.c_str(), it->date.c_str()) == 0) {
								usrUpdSql = "UPDATE tbl_user SET encounter_address=?, encounter_time=?, "
									    "update_time=?, encounter_latitude=?, encounter_longitude=?, "
									    "encounter_distance=?, reserved_int_01=?, gift_owner_flag=?, "
									    "reserved_text_01=? WHERE user_id=?;";
							} else {
								usrUpdSql = "UPDATE tbl_user SET number_of_encounters=number_of_encounters+1, "
									    "encounter_address=?, encounter_time=?, update_time=?, "
									    "encounter_latitude=?, encounter_longitude=?, encounter_distance=?, "
									    "reserved_int_01=?, gift_owner_flag=?, reserved_text_01=? WHERE user_id=?;";
							}
							paf::vector<dbutil::Value> usrUpdParams;
							appendStringParam(usrUpdParams, "");
							appendStringParam(usrUpdParams, now);
							appendStringParam(usrUpdParams, now);
							appendDoubleParam(usrUpdParams, it->lat);
							appendDoubleParam(usrUpdParams, it->lon);
							appendDoubleParam(usrUpdParams, 0.0);
							appendUInt64Param(usrUpdParams, (SceUInt64)req->targetId);
							appendBoolParam(usrUpdParams, false);
							appendStringParam(usrUpdParams, it->date);
							appendStringParam(usrUpdParams, it->jid);
							userConn->Execute(usrUpdSql, usrUpdParams.size(),
									  &usrUpdParams[0], NULL, NULL, NULL);
						}
					}
				}
			}
			endDbTransaction(userConn, qRet);
		}

		dbutil::Connection *radarConn = m_dbMgr->GetConnection(5);
		if (radarConn != NULL && beginDbTransaction(radarConn, 1) == 0) {
			static const char *const kPlayTitleCols[5] = {
				"play_title_id_01", "play_title_id_02", "play_title_id_03",
				"play_title_id_04", "play_title_id_05"
			};
			static const char *const kGiftIconCols[5] = {
				"gift_icon_flag_01", "gift_icon_flag_02", "gift_icon_flag_03",
				"gift_icon_flag_04", "gift_icon_flag_05"
			};
			int qRet = 0;
			for (paf::list<NearNeighborInfo>::iterator it = neighbors.begin();
			     it != neighbors.end(); ++it) {
				int numTitles = (int)it->contents.size();
				if (numTitles > 5)
					numTitles = 5;

				paf::string radarSql("INSERT INTO tbl_radar_item(user_id, latitude, longitude, time, number_of_titles, spot_id");
				for (int j = 0; j < numTitles; ++j) {
					radarSql += ", ";
					radarSql += kPlayTitleCols[j];
					radarSql += ", ";
					radarSql += kGiftIconCols[j];
				}
				radarSql += " ) VALUES (?, ?, ?, ?, ?, ?";
				for (int j = 0; j < numTitles; ++j)
					radarSql += ", ?, ?";
				radarSql += ");";

				paf::vector<dbutil::Value> radarParams;
				appendStringParam(radarParams, it->jid);
				appendDoubleParam(radarParams, it->lat);
				appendDoubleParam(radarParams, it->lon);
				appendStringParam(radarParams, it->date);
				appendIntParam(radarParams, numTitles);
				appendUInt64Param(radarParams, (SceUInt64)req->targetId);

				int idx = 0;
				for (paf::list<NearEmotEntry>::iterator cIt = it->contents.begin();
				     cIt != it->contents.end() && idx < numTitles; ++cIt, ++idx) {
					appendStringParam(radarParams, cIt->id);
					appendIntParam(radarParams, 0);
				}
				qRet = radarConn->Execute(radarSql, radarParams.size(),
							  &radarParams[0], NULL, NULL, NULL);
				if (qRet != 0)
					break;
			}
			endDbTransaction(radarConn, qRet);
		}

		dbutil::Connection *rankConn = m_dbMgr->GetConnection(4);
		if (rankConn != NULL && beginDbTransaction(rankConn, 1) == 0) {
			NearTableCapRequest capReq;
			sce_paf_memset(&capReq, 0, sizeof(capReq));
			capReq.tableId = 4;
			capReq.insertCount = (int)stats.items.size();
			capReq.type = 0;
			m_dbMgr->EnsureTableCapacity(&capReq);

			int rank = 1;
			for (paf::vector<NearContentsStatEntry>::iterator it = stats.items.begin();
			     it != stats.items.end(); ++it, ++rank) {
				paf::vector<dbutil::Value> rankParams;
				appendStringParam(rankParams, it->id);
				appendIntParam(rankParams, 0);
				appendIntParam(rankParams, rank);
				appendIntParam(rankParams, rank);
				appendIntParam(rankParams, it->users);
				appendIntParam(rankParams, (int)it->level);
				appendIntParam(rankParams, (int)req->targetId);
				paf::string rankSql(
					"INSERT INTO tbl_rank_item(title_id, type, rank, "
					"competition_ranking, users, level, spot_id) "
					"VALUES(?, ?, ?, ?, ?, ?, ?);");
				rankConn->Execute(rankSql, rankParams.size(), &rankParams[0],
						  NULL, NULL, NULL);
			}
			endDbTransaction(rankConn, 0);
		}

		SceUInt32 firstUseReason = 0;
		int totalUsers = 0;
		for (paf::vector<NearContentsStatEntry>::iterator it = stats.items.begin();
		     it != stats.items.end(); ++it)
			totalUsers += it->users;

		dbutil::Connection *statusConn = m_dbMgr->GetConnection(15);
		if (neighbors.size() != 0 && totalUsers != 0 && statusConn != NULL) {
			paf::string selStSql("SELECT rowid FROM tbl_status;");
			dbutil::RowidResult stRes;
			if (statusConn->Execute(selStSql, 0, NULL, &stRes, NULL, NULL) == 0 &&
			    stRes.m_rowCount == 1) {
				dbutil::RefPtr<dbutil::Record> stRec;
				paf::string colName("number_of_users");
				SceUInt32 curUsers = 0;
				if (stRes.OpenRecord(0, colName, &stRec) == 0 &&
				    getRecordUInt32(stRec, "number_of_users", &curUsers) == 0 &&
				    curUsers == 0) {
					dbutil::Connection *spConn = m_dbMgr->GetConnection(2);
					if (spConn != NULL) {
						paf::string selSpSql("SELECT rowid FROM tbl_spot WHERE rowid=?;");
						paf::vector<dbutil::Value> selSpParams;
						appendUInt64Param(selSpParams, (SceUInt64)req->targetId);
						dbutil::RowidResult spRes;
						if (spConn->Execute(selSpSql, selSpParams.size(), &selSpParams[0],
								    &spRes, NULL, NULL) == 0 &&
						    spRes.m_rowCount == 1) {
							dbutil::RefPtr<dbutil::Record> spRec = m_dbMgr->OpenRecordByTable(2, req->targetId);
							if (spRec.Get() != NULL &&
							    getRecordUInt32(spRec, "first_use_reason",
									    &firstUseReason) == 0) {
								firstUseReason |= 2u;
							}
						}
					}
				}
			}
		}

		dbutil::Connection *spotConn = m_dbMgr->GetConnection(2);
		if (spotConn != NULL && beginDbTransaction(spotConn, 1) == 0) {
			paf::vector<dbutil::Value> spotParams;
			appendStringParam(spotParams, now);
			appendDoubleParam(spotParams, 0.0);
			appendDoubleParam(spotParams, 0.0);
			appendDoubleParam(spotParams, 0.0);
			appendDoubleParam(spotParams, 0.0);
			appendIntParam(spotParams, totalUsers);
			appendStringParam(spotParams, "");
			paf::string spotSql;
			if (firstUseReason != 0) {
				spotSql = "UPDATE tbl_spot SET get_from_server_time=?, "
					  "area_mini_latitude=?, area_mini_longitude=?, "
					  "area_max_latitude=?, area_max_longitude=?, status=2, "
					  "number_of_users=?, address=?, reserved_int_03=1, "
					  "first_use_reason=?, reserved_text_02=? WHERE rowid=?;";
				appendUIntParam(spotParams, firstUseReason);
				appendStringParam(spotParams, (neighbors.size() == 0) ? paf::string("") : neighbors.begin()->jid);
			} else {
				spotSql = "UPDATE tbl_spot SET get_from_server_time=?, "
					  "area_mini_latitude=?, area_mini_longitude=?, "
					  "area_max_latitude=?, area_max_longitude=?, status=2, "
					  "number_of_users=?, address=?, reserved_int_03=1 WHERE rowid=?;";
			}
			appendUInt64Param(spotParams, (SceUInt64)req->targetId);
			spotConn->Execute(spotSql, spotParams.size(), &spotParams[0],
					  NULL, NULL, NULL);
			endDbTransaction(spotConn, 0);
		}

		if (statusConn != NULL && beginDbTransaction(statusConn, 1) == 0) {
			SceUInt32 curTitles = 0;
			SceUInt32 curUsers = 0;
			paf::string selTuSql("SELECT rowid FROM tbl_status;");
			dbutil::RowidResult tuRes;
			if (statusConn->Execute(selTuSql, 0, NULL, &tuRes, NULL, NULL) == 0 &&
			    tuRes.m_rowCount == 1) {
				dbutil::RefPtr<dbutil::Record> tuRec;
				paf::string tuCols("number_of_titles, number_of_users");
				if (tuRes.OpenRecord(0, tuCols, &tuRec) == 0) {
					getRecordUInt32(tuRec, "number_of_titles", &curTitles);
					getRecordUInt32(tuRec, "number_of_users", &curUsers);
				}
			}
			paf::vector<dbutil::Value> stParams;
			appendUIntParam(stParams, curTitles + (SceUInt32)stats.items.size());
			appendUIntParam(stParams, curUsers + (SceUInt32)totalUsers);
			paf::string stSql(
				"UPDATE tbl_status SET number_of_titles=?, number_of_users=?;");
			statusConn->Execute(stSql, stParams.size(), &stParams[0],
					    NULL, NULL, NULL);

			paf::string selItemsSql("SELECT rowid FROM tbl_status;");
			dbutil::RowidResult itemRes;
			if (statusConn->Execute(selItemsSql, 0, NULL, &itemRes, NULL, NULL) == 0 &&
			    itemRes.m_rowCount == 1) {
				dbutil::RefPtr<dbutil::Record> itemRec;
				paf::string itemsCol("number_of_items");
				SceUInt32 numItems = 0;
				if (itemRes.OpenRecord(0, itemsCol, &itemRec) == 0 &&
				    getRecordUInt32(itemRec, "number_of_items", &numItems) == 0) {
					bool wasZero = (numItems == 0);
					paf::string updItemsSql("UPDATE tbl_status SET number_of_items=?;");
					paf::vector<dbutil::Value> updItemsParams;
					appendUIntParam(updItemsParams, numItems);
					statusConn->Execute(updItemsSql, updItemsParams.size(),
							    &updItemsParams[0], NULL, NULL, NULL);
					if (wasZero && spotConn != NULL) {
						dbutil::RowidResult rsRes;
						paf::string rsSql("SELECT rowid FROM tbl_spot WHERE ROWID=? AND reserved_int_01!=0;");
						paf::vector<dbutil::Value> rsParams;
						appendUInt64Param(rsParams, (SceUInt64)req->targetId);
						if (spotConn->Execute(rsSql, rsParams.size(), &rsParams[0],
								      &rsRes, NULL, NULL) == 0 &&
						    rsRes.m_rowCount == 1) {
							dbutil::RefPtr<dbutil::Record> rsRec = m_dbMgr->OpenRecordByTable(2, req->targetId);
							SceUInt32 reason = 0;
							if (rsRec.Get() != NULL &&
							    getRecordUInt32(rsRec, "first_use_reason", &reason) == 0) {
								reason |= 4u;
								paf::string updRSql("UPDATE tbl_spot SET first_use_reason=? WHERE rowid=?;");
								paf::vector<dbutil::Value> updRParams;
								appendUIntParam(updRParams, reason);
								appendUInt64Param(updRParams, (SceUInt64)req->targetId);
								spotConn->Execute(updRSql, updRParams.size(),
										  &updRParams[0], NULL, NULL, NULL);
							}
						}
					}
				}
			}
			endDbTransaction(statusConn, 0);
		}

		req->includeSpots = 0;
		for (paf::list<NearNeighborInfo>::iterator it = neighbors.begin();
		     it != neighbors.end(); ++it) {
			if (it->hasInfo)
				req->includeSpots = 1;
		}
		paf::list<paf::string> friendIds;
		paf::list<NearSpotRecord> pendingSpots;
		paf::list<NearSpotRecord> discoveredSpots;
		loadAllFriendIds(&friendIds);
		loadPendingSpots(session, req->header[0] != 0, &pendingSpots);
		if (req->header[0] != 0)
			loadDiscoveredSpots(session, &discoveredSpots);
		for (paf::list<NearNeighborInfo>::iterator it = neighbors.begin();
		     it != neighbors.end(); ++it) {
			if (containsString(it->jid, &friendIds))
				req->includeFriends = 1;
		}
		if (neighbors.size() == 0) {
			sce_paf_strncpy(req->lastSpotTime, "dummy_time", sizeof(req->lastSpotTime));
		} else {
			sce_paf_strncpy(req->lastSpotTime, neighbors.begin()->date.c_str(),
					sizeof(req->lastSpotTime));
		}
		if (req->targetId != (SceUInt32)-1) {
			double bounds[4] = { 0.0, 0.0, 0.0, 0.0 };
			int rankScore = 0;
			bool refreshed = false;
			if (discoveredSpots.size() != 0)
				updateRepresentativeTitle(&(*discoveredSpots.begin()), bounds,
							  &rankScore, &refreshed);
		}

		if (NearTitleFilter::GetInstance() != NULL &&
		    NearTitleFilter::GetInstance()->Reload() == 0) {
			paf::list<NearGiftSpotEntry> giftSpots;
			for (paf::list<NearSpotRecord>::iterator it = discoveredSpots.begin();
			     it != discoveredSpots.end(); ++it) {
				NearGiftSpotEntry spotEntry;
				spotEntry.rowid = it->rowid;
				spotEntry.recordTime = it->recordTime;
				spotEntry.checkinTime = it->checkinTime;
				spotEntry.latitude = it->latitude;
				spotEntry.longitude = it->longitude;
				spotEntry.address = it->address;
				spotEntry.publicOnlineIdFlag = it->publicOnlineIdFlag;
				giftSpots.push_back(spotEntry);
			}
			int addedGifts = 0;
			static_cast<NearGiftDownloader *>(m_giftDownloader)->DiscoverAndQueueGifts(
				&session->giftSession, 50, false, &addedGifts, &giftSpots);
		}

		static_cast<NearGiftDownloader *>(m_giftDownloader)->PruneExpiredGifts();
		return 0;
	}

/* 0x8103a13a */
int NearCheckinService::CancelSession(NearCheckinSession *session)
{
	m_canceled = true;
	int srvRet = m_serverApi->Abort(&session->http);
	int giftRet = nearCancelGiftSession(m_giftDownloader, &session->giftSession);
	if (srvRet != 0)
		return srvRet;
	return giftRet;
}

/* --- C/internal factory wrappers for NearCore --- */

/* 0x81031a50 */
void *nearCreateCheckinService(void *serverApi, NearDbManager *dbMgr, void *giftDownloader)
{
	return new NearCheckinService(static_cast<NearServerApi *>(serverApi), dbMgr, giftDownloader);
}

/* 0x81031b7a */
int nearOpenCheckinOp(void *service, void *session, bool isAuto)
{
	if (service == NULL || session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearCheckinService *>(service)->OpenSession(
		static_cast<NearCheckinSession *>(session), isAuto);
}

/* 0x81031bbe */
int nearCloseCheckinOp(void *service, void *session)
{
	if (service == NULL || session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearCheckinService *>(service)->CloseSession(
		static_cast<NearCheckinSession *>(session));
}

/* 0x8103a13a */
int nearCancelCheckinOp(void *service, void *session)
{
	if (service == NULL || session == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	return static_cast<NearCheckinService *>(service)->CancelSession(
		static_cast<NearCheckinSession *>(session));
}
