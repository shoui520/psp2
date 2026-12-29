/*
 * Shared Near utilities (formatting guard, network time string, printf string
 * builder, typed dbutil parameter/record helpers, PreservationIniFile::GetBool,
 * watchdog thread, and timeout timer).
 */
#include "near_common_ext.h"

#include <fw.h>
#include <stdarg.h>
#include <std/string.h>
#include <std/stdio.h>
#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>
#include <kernel/appmgr.h>
#include <timer/timer.h>

extern "C" {
int sceAppMgrGetUserDirPath(int id, char *buf, SceSize bufSize);
int sceAppMgrDestroyAppByAppId(SceUID appId);
int sceRtcGetCurrentRetainedNetworkTick(SceRtcTick *pTick);
int sceRtcTickAddDays(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceInt32 lAdd);
int sceRtcTickAddHours(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceInt32 lAdd);
int sceRtcTickAddWeeks(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceInt32 lAdd);
int sceRtcTickAddMonths(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceInt32 lAdd);
int sceRtcFormatRFC3339(char *pszDateTime, const SceRtcTick *pUtc, int iTimeZoneMinutes);
}

namespace near_common {

extern paf::string g_unusedPath;

#ifndef NEAR_COMMON_DB_ONLY
bool g_debugTickEnabled = true;
bool g_debugLocationEnabled = false;
float g_debugLat = 0.0f;
float g_debugLon = 0.0f;

int writeFileWithPowerLock(paf::common::SharedPtr<paf::File> &file,
			   const void *buf, SceSize size)
{
	int ret = sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (ret != 0)
		return ret;

	int written = file->Write(buf, size);
	ret = sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (ret != 0)
		return ret;
	return written;
}

int existsFile(const paf::string &path, bool *outExists)
{
	SceIoStat stat;
	int ret = sceIoGetstat(path.c_str(), &stat);

	switch (ret) {
	case 0:
		*outExists = true;
		return 0;
	case (int)0x80010001:
		*outExists = true;
		return 0;
	case (int)0x80010002:
	case (int)0x80010013:
		*outExists = false;
		return 0;
	default:
		return ret;
	}
}

int isFormatting(bool *outFormatting)
{
	paf::string userDir;
	char buf[32] = { 0 };

	int ret = sceAppMgrGetUserDirPath(1, buf, sizeof(buf));
	if (ret != 0)
		return ret;

	userDir = buf;
	paf::string markerPath = userDir + paf::string("/near/") + paf::string("near_formatting.txt");

	bool exists = false;
	ret = existsFile(markerPath, &exists);
	if (ret == 0)
		*outFormatting = exists;
	return ret;
}

int getCurrentTick(SceRtcTick *outTick)
{
	return sceRtcGetCurrentTick(outTick);
}

bool isDebugTickEnabled()
{
	return g_debugTickEnabled;
}

bool isDebugLocationEnabled()
{
	return g_debugLocationEnabled;
}

void getDebugLocation(float *outLat, float *outLon, char *outTime)
{
	if (outLat != NULL && outLon != NULL && outTime != NULL) {
		*outLat = g_debugLat;
		*outLon = g_debugLon;
		if (g_unusedPath.size() <= 0x7F) {
			sce_paf_memcpy(outTime, g_unusedPath.c_str(), g_unusedPath.size());
			outTime[g_unusedPath.size()] = '\0';
		}
	}
}

int getCurrentNetworkTimeString(paf::string *outStr, int unit, int offset)
{
	if (outStr == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	SceRtcTick baseTick;
	SceRtcTick tick;
	tick.tick = 0;

#if FW_TYPE_TOOL
	int ret = sceRtcGetCurrentDebugNetworkTick(&tick);
	if (ret != 0)
		ret = sceRtcGetCurrentRetainedNetworkTick(&tick);
#else
	int ret = sceRtcGetCurrentRetainedNetworkTick(&tick);
#endif
	if (ret == 0)
		baseTick.tick = tick.tick;
	if (ret != 0)
		return ret;

	SceRtcTick targetTick;
	switch (unit) {
	case 1:
		ret = sceRtcTickAddDays(&targetTick, &baseTick, offset);
		if (ret != 0)
			return ret;
		break;
	case 2:
		ret = sceRtcTickAddHours(&targetTick, &baseTick, offset);
		if (ret != 0)
			return ret;
		break;
	case 3:
		ret = sceRtcTickAddWeeks(&targetTick, &baseTick, offset);
		if (ret != 0)
			return ret;
		break;
	case 4:
		ret = sceRtcTickAddMonths(&targetTick, &baseTick, offset);
		if (ret != 0)
			return ret;
		break;
	default:
		targetTick.tick = baseTick.tick;
		break;
	}

	char dateTime[128];
	ret = sceRtcFormatRFC3339(dateTime, &targetTick, 0);
	if (ret != 0)
		return ret;

	*outStr = dateTime;
	return 0;
}
#endif /* NEAR_COMMON_DB_ONLY */

paf::string formatString(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);

	char measureBuf[4];	/* the length-only pass writes nothing */
	int len = sce_paf_vsnprintf(measureBuf, 0, fmt, ap) + 1;
	paf::vector<char> buf(len);
	sce_paf_vsnprintf(&buf[0], buf.size(), fmt, ap);

	paf::string result(&buf[0]);
	va_end(ap);
	return result;
}

paf::vector<dbutil::Value> &appendUInt64Param(paf::vector<dbutil::Value> &params, SceUInt64 value)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_INTEGER;
	val.data.integer = (SceInt64)value;
	params.push_back(val);
	return params;
}

paf::vector<dbutil::Value> &appendBoolParam(paf::vector<dbutil::Value> &params, bool value)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_INTEGER;
	val.data.integer = value ? 1 : 0;
	params.push_back(val);
	return params;
}

paf::vector<dbutil::Value> &appendUInt8Param(paf::vector<dbutil::Value> &params, SceUInt8 value)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_INTEGER;
	val.data.integer = value;
	params.push_back(val);
	return params;
}

paf::vector<dbutil::Value> &appendInt8Param(paf::vector<dbutil::Value> &params, SceInt8 value)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_INTEGER;
	val.data.integer = value;
	params.push_back(val);
	return params;
}

paf::vector<dbutil::Value> &appendIntParam(paf::vector<dbutil::Value> &params, int value)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_INTEGER;
	val.data.integer = value;
	params.push_back(val);
	return params;
}

paf::vector<dbutil::Value> &appendInt64Param(paf::vector<dbutil::Value> &params, SceInt64 value)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_INTEGER;
	val.data.integer = value;
	params.push_back(val);
	return params;
}

#ifndef NEAR_COMMON_DB_ONLY
paf::vector<dbutil::Value> &appendDoubleParam(paf::vector<dbutil::Value> &params, double value)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_FLOAT;
	val.data.real = value;
	params.push_back(val);
	return params;
}
#endif /* NEAR_COMMON_DB_ONLY */

int getRecordUInt64(dbutil::RefPtr<dbutil::Record> &record, const char *column, SceUInt64 *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0) {
		*outVal = 0;
		return ret;
	}
	if (val.type == SQLITE_INTEGER) {
		*outVal = (SceUInt64)val.data.integer;
		return 0;
	}
	*outVal = 0;
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

int getRecordDouble(dbutil::RefPtr<dbutil::Record> &record, const char *column, double *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0)
		return ret;
	if (val.type == SQLITE_FLOAT) {
		*outVal = val.data.real;
		return 0;
	}
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

#ifndef NEAR_COMMON_DB_ONLY
int PreservationIniFile::GetBool(const char *key, bool *outVal)
{
	m_mutex.Lock();
	int ret;
	{
		paf::string valStr;
		{
			paf::string keyStr(key);
			paf::map<paf::string, IniKeyEntry>::iterator it = m_currentMap.find(keyStr);
			if (it == m_currentMap.end()) {
				paf::map<paf::string, IniKeyEntry>::iterator defIt = m_defaultMap.find(keyStr);
				if (defIt == m_currentMap.end())
					valStr = defIt->second.value;
				ret = NEAR_INI_ERROR_GENERAL;
			} else {
				valStr = it->second.value;
				ret = 0;
			}
		}
		if (ret == 0) {
			paf::string zero("0");
			*outVal = (sce_paf_strcmp(valStr.c_str(), zero.c_str()) != 0);
		}
	}
	m_mutex.Unlock();
	return ret;
}

__attribute__((noinline))
NearTimeoutTimer::NearTimeoutTimer(SceUInt32 timeoutSec)
	: m_startTime(paf::get_time_internal()),
	  m_timeoutSec(timeoutSec)
{
}

__attribute__((noinline))
NearTimeoutTimer::~NearTimeoutTimer()
{
}

void NearTimeoutTimer::Reserved()
{
}

__attribute__((noinline))
int NearTimeoutTimer::CheckTimeout()
{
	SceUInt64 elapsed = paf::get_time_internal() - m_startTime;
	float elapsedSec = (float)((double)elapsed) / 1000000.0f;
	if (elapsedSec > (float)m_timeoutSec)
		return NEAR_COMMON_ERROR_TIMEOUT;
	return 0;
}

NearWatchDogThread::NearWatchDogThread()
	: paf::thread::Thread(0x10000100, 1024, "SceNearWatchDogThread", NULL)
{
}

NearWatchDogThread::~NearWatchDogThread()
{
}

void NearWatchDogThread::EntryFunction()
{
	NearTimeoutTimer timer(300);

	while (!IsCanceled()) {
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
		if (timer.CheckTimeout() != 0) {
			sceAppMgrDestroyAppByAppId(-2);
			return;
		}
		paf::thread::Sleep(1000);
	}
}
#endif /* NEAR_COMMON_DB_ONLY */

} /* namespace near_common */
