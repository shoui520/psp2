/*
 * NearLocationRecorder implementation.
 */
#include "location_recorder.h"

#include <math.h>
#include <rtc.h>
#include <std/string.h>
#include <std/math.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include <vsh/app/shell/src/liblocation/src/location_internal/src/location_internal.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"

extern "C" {
int sceRtcParseRFC3339(SceRtcTick *pUtc, const char *pszDateTime);
int sceRtcFormatRFC3339(char *pszDateTime, const SceRtcTick *pUtc, int iTimeZoneMinutes);
int sceRtcTickAddMinutes(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceInt64 lAdd);
}

using namespace near_common;

bool g_enableDistanceCheck = true;

NearLocationRecorderInitParam::NearLocationRecorderInitParam()
	: dbPath(),
	  tableName(),
	  mode(0)
{
}

NearLocationRecorder::NearLocationRecorder()
	: m_locHandle(-1),
	  m_db(),
	  m_tableName(),
	  m_mode(0),
	  m_reserved(false)
{
}

NearLocationRecorder::~NearLocationRecorder()
{
	Finalize();
}

int NearLocationRecorder::Finalize()
{
	int ret = m_db.Close();
	if (ret == 0 && m_locHandle != -1) {
		ret = sceLocationClose(m_locHandle);
		m_locHandle = -1;
	}
	return ret;
}

int NearLocationRecorder::Initialize(const NearLocationRecorderInitParam *param)
{
	if (param->dbPath.size() == 0 || param->tableName.size() == 0)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	int ret;
	if (param->mode == 1) {
		ret = sceLocationOpen(&m_locHandle,
				      SCE_LOCATION_LMETHOD_AGPS_AND_3G_AND_WIFI,
				      SCE_LOCATION_HMETHOD_NONE);
		if (ret != 0)
			return ret;
	} else if (param->mode == 2) {
		ret = sceLocationOpen(&m_locHandle,
				      SCE_LOCATION_LMETHOD_AGPS_AND_3G_AND_WIFI,
				      SCE_LOCATION_HMETHOD_NONE);
		if (ret != 0)
			return ret;
	} else {
		return NEAR_COMMON_ERROR_INVALID_ARG;
	}

	m_mode = param->mode;
	ret = m_db.Open(param->dbPath, 0x10000006);
	if (ret != 0)
		return ret;

	if (m_db.SetBusyTimeout(10000) != 0)
		return m_db.Close();

	m_tableName = param->tableName;
	return 0;
}

double NearLocationRecorder::CalcDistance(const SceLocationLocationInfo *a,
					  const SceLocationLocationInfo *b)
{
	if (a == NULL || b == NULL)
		return (double)(SceUInt32)NEAR_COMMON_ERROR_INVALID_ARG;

	double dLon = a->longitude - b->longitude;
	if (__builtin_fabsf((float)dLon) > 180.0f) {
		if (a->longitude > b->longitude)
			dLon = a->longitude - (b->longitude + 360.0);
		else
			dLon = (a->longitude + 360.0) - b->longitude;
	}

	const double pi = (double)3.1415927f;
	double avgLatRad = ((a->latitude + b->latitude) * 0.5) * pi / 180.0;
	double dLonRad = dLon * pi / 180.0;
	double dLatRad = (a->latitude - b->latitude) * pi / 180.0;

	double sinLat = (double)sce_paf_sinf((float)avgLatRad);
	double w = (double)__builtin_sqrtf((float)(1.0 - 0.006694379990198 * sinLat * sinLat));
	double m = 6335439.327292459 / (w * w * w);
	double n = 6378137.0 / w;

	double dy = m * dLatRad;
	double dx = n * dLonRad * (double)sce_paf_cosf((float)avgLatRad);
	return (double)__builtin_sqrtf((float)(dx * dx + dy * dy));
}

int NearLocationRecorder::GetLatestLocation(SceLocationLocationInfo *outInfo)
{
	if (outInfo == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	paf::string sql = formatString("SELECT rowid FROM %s ORDER BY record_time DESC LIMIT 1;",
				       m_tableName.c_str());
	logSql(sql);

	dbutil::RowidResult result;
	int ret = m_db.Execute(sql, 0, NULL, &result, NULL, NULL);
	if (ret != 0)
		return ret;

	if (result.m_rowids.size() == 0)
		return NEAR_COMMON_ERROR_NULL_CONN;

	dbutil::RefPtr<dbutil::Record> record;
	ret = result.OpenRecord(0, paf::string("record_time, latitude, longitude"), &record);
	if (ret != 0)
		return ret;

	paf::string recordTime;
	ret = getRecordString(record, "record_time", &recordTime);
	if (ret != 0)
		return ret;

	ret = getRecordDouble(record, "latitude", &outInfo->latitude);
	if (ret != 0)
		return ret;

	ret = getRecordDouble(record, "longitude", &outInfo->longitude);
	if (ret != 0)
		return ret;

	return sceRtcParseRFC3339(&outInfo->timestamp, recordTime.c_str());
}

int NearLocationRecorder::MeasureAndRecord(bool isAuto, SceUInt32 timeoutSec,
					   bool checkDistance, double minDistanceMeters,
					   int minIntervalMin, SceUInt32 *outRemainMin)
{
	if (m_mode != 1)
		return NEAR_COMMON_ERROR_NULL_CONN;

	if (outRemainMin != NULL)
		*outRemainMin = 0;

	int locFailure = 0;
	SceLocationPermissionInfo permInfo;
	int ret = sceLocationGetPermission(m_locHandle, &permInfo);
	if (ret != 0)
		return ret;

	SceLocationLocationInfo locInfo;
	locInfo.latitude = 0.0;
	locInfo.longitude = 0.0;
	locInfo.altitude = 0.0;
	locInfo.accuracy = 0.0f;
	locInfo.reserve = 0.0f;
	locInfo.direction = 0.0f;
	locInfo.speed = 0.0f;
	locInfo.timestamp.tick = 0;

	int locRet = SceLibLocationInternal_A8531ABF(m_locHandle, timeoutSec, &locInfo);
	if (locRet != 0) {
		if (locRet == (int)0x80101200) {
			locFailure = (int)0x80101200;
			locInfo.latitude = -9999.0;
			locInfo.longitude = -9999.0;
		} else {
			return (locRet == (int)0x80101202) ? NEAR_COMMON_ERROR_LOCATION_FAIL : locRet;
		}
	}

	if (!isDebugTickEnabled()) {
		ret = getCurrentTick(&locInfo.timestamp);
		if (ret != 0)
			return ret;
	}

	char dateTime[128];
	ret = sceRtcFormatRFC3339(dateTime, &locInfo.timestamp, 0);
	if (ret != 0)
		return ret;

	if (isDebugLocationEnabled()) {
		float dbgLat, dbgLon;
		getDebugLocation(&dbgLat, &dbgLon, dateTime);
		locInfo.latitude = (double)dbgLat;
		locInfo.longitude = (double)dbgLon;
	}

	ret = beginDbTransaction(&m_db, DBUTIL_TRANSACTION_IMMEDIATE);
	if (ret != 0)
		return ret;

	bool skipInsert = false;
	if (locFailure == 0 && checkDistance && minDistanceMeters > 0.0 &&
	    minIntervalMin > 0 && g_enableDistanceCheck && isAuto) {
		SceLocationLocationInfo prevInfo;
		prevInfo.latitude = 0.0;
		prevInfo.longitude = 0.0;
		prevInfo.altitude = 0.0;
		prevInfo.accuracy = 0.0f;
		prevInfo.reserve = 0.0f;
		prevInfo.direction = 0.0f;
		prevInfo.speed = 0.0f;
		prevInfo.timestamp.tick = 0;

		if (GetLatestLocation(&prevInfo) == 0) {
			double dist = CalcDistance(&locInfo, &prevInfo);
			SceRtcTick cutoffTick;
			ret = sceRtcTickAddMinutes(&cutoffTick,
						   &locInfo.timestamp,
						   -(SceInt64)minIntervalMin);
			if (ret == 0) {
				char cutoffStr[128];
				ret = sceRtcFormatRFC3339(cutoffStr, &cutoffTick, 0);
			}
			if (ret != 0) {
				skipInsert = true;
			} else if (dist < minDistanceMeters && cutoffTick.tick < prevInfo.timestamp.tick) {
				SceUInt32 remainSec = (SceUInt32)((prevInfo.timestamp.tick - cutoffTick.tick) / 1000000ULL);
				ret = NEAR_COMMON_ERROR_ALREADY_RECENT;
				if (outRemainMin != NULL)
					*outRemainMin = (remainSec + 59) / 60;
				skipInsert = true;
			}
		}
	}

	if (!skipInsert) {
		int recordType = isAuto ? 0 : 1;
		paf::string insertSql = formatString(
			"INSERT INTO %s(record_time, latitude, longitude, record_type, reserved_int_01) VALUES(?, ?, ?, ?, ?);",
			m_tableName.c_str());

		paf::vector<dbutil::Value> params;
		appendStringParam(params, dateTime);
		appendDoubleParam(params, locInfo.latitude);
		appendDoubleParam(params, locInfo.longitude);
		appendIntParam(params, recordType);
		appendInt64Param(params, (SceInt64)locInfo.timestamp.tick);
		logSqlWithParams(insertSql, params);

		ret = m_db.Execute(insertSql, params.size(), &params[0], NULL, NULL, NULL);
		if (ret == 0) {
			paf::string pruneSql = formatString(
				"DELETE FROM %s ORDER BY record_time DESC LIMIT -1 OFFSET ?;",
				m_tableName.c_str());
			paf::vector<dbutil::Value> pruneParams;
			appendIntParam(pruneParams, 300);
			ret = m_db.Execute(pruneSql, pruneParams.size(), &pruneParams[0],
					   NULL, NULL, NULL);
		}
	}

	int txRet = endDbTransaction(&m_db, ret);
	if (txRet != 0)
		return txRet;

	if (!isAuto && locFailure != 0)
		ret = (int)0x80101200;
	return ret;
}

/* 0x8102c36e */
int NearLocationRecorder::Cancel()
{
	if (m_mode != 1)
		return (int)0x80104504;
	if (m_locHandle != -1)
		return sceLocationCancelGetLocation(m_locHandle);
	return 0;
}
