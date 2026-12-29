/*
 * vsh/app/near/near_common: shared Near utilities (playlog level, NP JID auth,
 * AppData mount, power lock, dbutil helpers, playlog override, debug flags).
 */

#include "near_common.h"

#include <kernel/processmgr.h>
#include <kernel/appmgr.h>
#include <np/np_manager.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include <vsh/app/common/src/np/np_manager/np_manager.h>
#include <std/string.h>

namespace near_common {

struct PlaylogOverrideEntry {
	char titleId[24];
	PlaylogStats stats;
};

int g_dbTxDepth = 0;
#ifndef NEAR_COMMON_DB_ONLY
SceUInt32 g_overrideCount = 5;
bool g_useOverride = false;
#endif

paf::string g_unusedPath;
paf::thread::RMutex g_dbTxMutex("SceNearCommonDbTransactionMutex", 0);
#ifndef NEAR_COMMON_DB_ONLY
PlaylogOverrideEntry g_overrideEntries[5];

/* 0x81002c5c */
float calcPlayLevelFloat(const PlaylogStats *stats, int windowDays)
{
	(void)windowDays;
	float avgMin = (float)stats->avgPlaySecPerDay / 60.0f;
	float totalMin = (float)stats->totalPlaySec / 60.0f;

	float rate;
	if (totalMin < 1440.0f) {
		rate = (2.0f / 3.0f) + totalMin * ((1.0f / 60.0f - 2.0f / 3.0f) / 1440.0f);
	} else {
		rate = 1.0f / 60.0f;
	}

	float timeTerm = rate * avgMin;
	if (timeTerm > 4.0f)
		timeTerm = 4.0f;

	float shareDenom = avgMin / stats->playShareRatio;
	if (shareDenom < 60.0f)
		shareDenom = 60.0f;
	if (shareDenom > 240.0f)
		shareDenom = 240.0f;

	float shareTerm = avgMin / shareDenom;
	if (shareTerm > 1.0f)
		shareTerm = 1.0f;

	float launchTerm = stats->launchesPerDay * 0.1f;
	if (launchTerm > 3.0f)
		launchTerm = 3.0f;

	float score = (timeTerm + shareTerm * 2.0f) + launchTerm;
	if (score > 5.0f)
		score = 5.0f;
	return score;
}

/* 0x81002d70 */
int calcPlayLevel(const PlaylogStats *stats, int windowDays)
{
	float score = calcPlayLevelFloat(stats, windowDays);
	float frac = score - (float)(int)score;
	float whole = score - frac;
	if (frac >= 0.5f)
		return (int)((1.0f - frac) + score);
	return (int)whole;
}

/* 0x81002dac */
AuthManager::AuthManager()
	: m_mutex("SceNearUtilAuthManagerMutex", 0)
	, m_ticketReqId(-1)
{
}

/* 0x81002ddc / 0x81002e18 */
AuthManager::~AuthManager()
{
	m_mutex.Lock();
	if (m_ticketReqId >= 0) {
		SceNpManagerTicket_2B813EC7(m_ticketReqId);
		m_ticketReqId = -1;
	}
	m_mutex.Unlock();
}

/* 0x81002e5a */
int npIdToJidString(const SceNpId *npId, paf::string *outJid)
{
	if (outJid == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	SceSize needed = 0;
	int ret = SceNpCommon_40CC4D15(NULL, npId, NULL, 0, &needed);
	if (ret < 0)
		return ret;

	paf::vector<char> jidBuf(needed);
	NpJid jid;
	ret = SceNpCommon_40CC4D15(&jid, npId, &jidBuf[0], jidBuf.size(), NULL);
	if (ret < 0)
		return ret;

	jid.resource = NULL;
	needed = 0;
	ret = SceNpCommon_85699AE2(&jid, NULL, 0, &needed);
	if (ret < 0)
		return ret;

	paf::vector<char> strBuf(needed);
	ret = SceNpCommon_85699AE2(&jid, &strBuf[0], strBuf.size(), NULL);
	if (ret >= 0) {
		const char *s = &strBuf[0];
		*outJid = s;
	}
	return ret;
}

/* 0x81002fac */
int AuthManager::getSelfJid(paf::string *outJid)
{
	if (outJid == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	SceNpId npId;
	int ret = sceNpManagerGetNpId(&npId);
	if (ret >= 0)
		ret = npIdToJidString(&npId, outJid);
	return ret;
}

extern "C" int SceNpManagerTicket_80895A1E(int reqId, void *ticket, SceSize *pSize);
extern "C" int sceBase64Encoder(char *out, const void *in, SceSize inSize);

/* 0x8104e678 */
int AuthManager::getTicket(paf::string *outTicket)
{
	if (outTicket == NULL)
		return NEAR_COMMON_ERROR_INVALID_ARG;

	int reqId = SceNpManagerTicket_37F7F258();
	if (reqId < 0)
		return reqId;

	m_mutex.Lock();
	m_ticketReqId = reqId;
	m_mutex.Unlock();

	int ret = 0;
	SceSize ticketSize = 0;
	if (SceNpManagerTicket_80895A1E(m_ticketReqId, NULL, &ticketSize) >= 0) {
		paf::vector<SceUInt8> rawTicket(ticketSize, 0);
		if (SceNpManagerTicket_80895A1E(m_ticketReqId, &rawTicket[0], &ticketSize) >= 0) {
			paf::vector<char> encoded;
			encoded.resize(4 * ((rawTicket.size() + 2) / 3u) + 1, 0);
			if (sceBase64Encoder(&encoded[0], &rawTicket[0], rawTicket.size()) >= 0)
				*outTicket = paf::string(&encoded[0]);
		}
	}

	m_mutex.Lock();
	if (m_ticketReqId >= 0) {
		int delRet = SceNpManagerTicket_2B813EC7(m_ticketReqId);
		m_ticketReqId = -1;
		if (delRet < 0) {
			m_mutex.Unlock();
			return delRet;
		}
	}
	m_mutex.Unlock();
	return ret;
}

/* 0x8104e9ba */
int AuthManager::cancel()
{
	m_mutex.Lock();
	if (m_ticketReqId >= 0) {
		int ret = SceNpManagerTicket_A30BF29A(m_ticketReqId);
		if (ret < 0) {
			m_mutex.Unlock();
			return ret;
		}
	}
	m_mutex.Unlock();
	return 0;
}
#endif /* NEAR_COMMON_DB_ONLY */

/* 0x81002ff0 */
AppDataMount::AppDataMount()
	: m_mounted(false)
{
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
}

AppDataMount *AppDataMount::GetInstance()
{
	static AppDataMount s_instance;
	return &s_instance;
}

/* 0x81003060 */
void AppDataMount::ReleaseInstance()
{
}

/* 0x81003062 */
int AppDataMount::Mount(paf::string *outMountPoint)
{
	int ret = sceAppMgrAppDataMount(103, (ScePfsRndDriveId *)m_mountPoint);
	if (outMountPoint != NULL) {
		outMountPoint->clear();
		*outMountPoint += m_mountPoint;
	}
	if (!m_mounted && (ret == 0 || ret == NEAR_MOUNT_ERROR_ALREADY))
		m_mounted = true;
	return ret;
}

/* 0x810030fc */
int AppDataMount::Umount()
{
	int ret = sceAppMgrUmount(m_mountPoint);
	if (ret == 0)
		m_mounted = false;
	return ret;
}

/* 0x81003112 */
int AppDataMount::GetMountPoint(paf::string *outMountPoint)
{
	if (outMountPoint == NULL)
		return NEAR_MOUNT_ERROR_INVALID_ARG;
	if (!m_mounted)
		return NEAR_MOUNT_ERROR_NOT_MOUNTED;

	outMountPoint->clear();
	*outMountPoint += m_mountPoint;
	return 0;
}

/* 0x8100319e / 0x810031c0 */
AppDataMount::~AppDataMount()
{
	if (m_mounted) {
		sceAppMgrUmount(m_mountPoint);
		m_mounted = false;
	}
}

/* 0x810031e8 */
int powerLock()
{
	return sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

/* 0x810031f2 */
int powerUnlock()
{
	return sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
}

/* 0x810031fc */
paf::vector<dbutil::Value> &appendStringParam(paf::vector<dbutil::Value> &params, const char *str)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_TEXT;
	val.data.text = str;
	val.size = sce_paf_strlen(str);
	params.push_back(val);
	return params;
}

/* 0x81003284 */
paf::vector<dbutil::Value> &appendStringParam(paf::vector<dbutil::Value> &params, const paf::string &str)
{
	dbutil::Value val;
	sce_paf_memset(&val, 0, sizeof(val));
	val.type = SQLITE_TEXT;
	val.data.text = str.c_str();
	val.size = sce_paf_strlen(val.data.text);
	params.push_back(val);
	return params;
}

/* 0x8100330e */
void logSql(const paf::string &sql)
{
	(void)sql;
}

/* 0x81003310 */
void logSqlWithParams(const paf::string &sql, const paf::vector<dbutil::Value> &params)
{
	(void)sql;
	(void)params;
}

/* 0x81003312 */
int getRecordInt(dbutil::RefPtr<dbutil::Record> &record, const char *column, int *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0) {
		*outVal = 0;
		return ret;
	}
	if (val.type == SQLITE_INTEGER) {
		*outVal = (int)val.data.integer;
		return 0;
	}
	*outVal = 0;
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

#ifndef NEAR_COMMON_DB_ONLY
/* 0x810033b8 */
int getRecordFloat(dbutil::RefPtr<dbutil::Record> &record, const char *column, float *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	double d = 0.0;
	if (ret == 0) {
		if (val.type == SQLITE_FLOAT) {
			d = val.data.real;
			ret = 0;
		} else {
			ret = NEAR_COMMON_ERROR_TYPE_MISMATCH;
		}
	}
	*outVal = (float)d;
	return ret;
}
#endif /* NEAR_COMMON_DB_ONLY */

/* 0x81003468 */
int getRecordString(dbutil::RefPtr<dbutil::Record> &record, const char *column, paf::string *outVal)
{
	dbutil::Value val;
	int ret = record->GetValue(paf::string(column), &val);
	if (ret != 0)
		return ret;

	if (val.type == SQLITE_NULL) {
		*outVal = "";
		return 0;
	}
	if (val.type == SQLITE_TEXT) {
		outVal->assign(val.data.text, val.size);
		return 0;
	}
	return NEAR_COMMON_ERROR_TYPE_MISMATCH;
}

/* 0x81003524 */
int beginDbTransaction(dbutil::Connection *conn, int mode)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_NULL_CONN;

	g_dbTxMutex.Lock();
	int ret = 0;
	if (++g_dbTxDepth == 1) {
		ret = conn->Begin(mode);
		if (ret != 0) {
			--g_dbTxDepth;
			g_dbTxMutex.Unlock();
		}
	}
	return ret;
}

/* 0x81003582 */
int endDbTransaction(dbutil::Connection *conn, int err)
{
	if (conn == NULL)
		return NEAR_COMMON_ERROR_NULL_CONN;

	int ret = 0;
	if (g_dbTxDepth == 1) {
		if (err != 0)
			ret = conn->Rollback();
		else
			ret = conn->Commit();
	}
	--g_dbTxDepth;
	g_dbTxMutex.Unlock();
	return ret;
}

#ifndef NEAR_COMMON_DB_ONLY
/* 0x810035e0 */
int getRecentApps(SceUInt32 *count, int sortType, PlaylogTitleId *outTitleIds)
{
	if (!g_useOverride)
		return playlogGetRecentApps(count, sortType, outTitleIds);

	SceUInt32 n = *count;
	if (g_overrideCount < n)
		n = g_overrideCount;
	*count = n;
	for (SceUInt8 i = 0; i < n; ++i)
		sce_paf_strncpy(outTitleIds[i].id, g_overrideEntries[i].titleId, 16);
	return 0;
}

/* 0x81003642 */
int getPlayStats(const char *titleId, SceUInt32 windowDays, PlaylogStats *outStats)
{
	if (!g_useOverride)
		return playlogGetPlayStats(titleId, windowDays, outStats);

	for (SceUInt8 i = 0; i < g_overrideCount; ++i) {
		SceSize len = sce_paf_strlen(g_overrideEntries[i].titleId);
		if (sce_paf_strncmp(g_overrideEntries[i].titleId, titleId, len) == 0) {
			*outStats = g_overrideEntries[i].stats;
			return 0;
		}
	}
	return 0;
}

/* 0x81006392 */
DebugFlags::~DebugFlags()
{
}

/* 0x8100632c */
DebugFlags *DebugFlags::GetInstance()
{
	static DebugFlags s_flags;
	return &s_flags;
}

/* 0x81006394 */
bool DebugFlags::IsDebugMode()
{
	return GetInstance()->debugMode;
}
#endif /* NEAR_COMMON_DB_ONLY */

} /* namespace near_common */
