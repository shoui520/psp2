/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SceFriendPresenceMgr, timestamp/counter formatting, and SceFriendTrophyManager
 * (0x8102a048..0x8102c17b).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <job/job.h>
#include <common/string_util.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <versatileparam/idparam.h>
#include <rtc.h>
#include <framework.h>
#include <common/main_thread_call_list.h>
#include <kernel/processmgr.h>
#include <dbutil/dcn_client.h>
#include <nptrophy_net.h>
#include <np/impsutility/np_imps_utility.h>
#include "fl_common.h"

paf::wstring shellFormatText(const wchar_t *format, const wchar_t *first,
			     const wchar_t *second, const wchar_t *third,
			     const wchar_t *fourth, const wchar_t *fifth,
			     const wchar_t *sixth, const wchar_t *seventh,
			     const wchar_t *eighth, const wchar_t *ninth,
			     const wchar_t *tenth, const wchar_t *eleventh);

namespace fl_dlg {

namespace {

static const char kFriendsDbRelPath[] = "/database/friends.db";
static const char kPresenceMgrName[]  = "SceFriendPresenceMgr";
static bool s_friendsDbMounted = false;
static bool s_isAccountSignedIn = false;
static char s_friendsDbMountPoint[16];
static SceInt32 s_friendsDbConnId = 0;
static SceUInt32 s_impsState = 0;

/* 0x8102a314 */
static void PollImpsCallback(void *userdata)
{
	(void)userdata;
	s_impsState = 6;
	sceNpImpsUtilityCheckCallback();
}

/* 0x8102a328 */
static SceInt32 InitImpsPresence(SceInt32 memoryType)
{
	if (s_impsState != 0)
		return SCE_OK;
	SceNpImpsUtilityInitParam param;
	sce_paf_memset(&param, 0, sizeof(param));
	param.alloc = sce_paf_malloc;
	param.free = sce_paf_free;
	param.memoryType = memoryType;
	SceInt32 ret = sceNpImpsUtilityInit(&param);
	if (ret == SCE_OK)
		s_impsState = 1;
	return ret;
}

/* 0x8102a396 */
static SceInt32 TermImpsPresence()
{
	if (s_impsState == 0)
		return SCE_OK;
	SceInt32 ret = sceNpImpsUtilityTerm();
	if (ret == SCE_OK)
		s_impsState = 0;
	return ret;
}

/* 0x8102a3c2 */
static SceInt32 RegisterImpsObserver()
{
	SceInt32 ret = SCE_OK;
	if (s_impsState < 3) {
		NpImpsUtilityIpcCallbacks cbs;
		sce_paf_memset(&cbs, 0, sizeof(cbs));
		ret = sceNpImpsUtilityRegisterObserver(&cbs);
		if (ret == SCE_OK)
			s_impsState = 3;
	}
	if (ret >= 0 && s_impsState < 5) {
		paf::common::MainThreadCallList::Register(PollImpsCallback, NULL);
		s_impsState = 5;
	}
	return ret;
}

/* 0x8102a4b2 */
static SceInt32 UnregisterImpsObserver()
{
	if (s_impsState <= 2)
		return SCE_OK;
	if (s_impsState > 4) {
		paf::common::MainThreadCallList::Unregister(PollImpsCallback, NULL);
		s_impsState = 4;
	}
	SceInt32 ret = sceNpImpsUtilityUnregisterObserver();
	if (ret == SCE_OK)
		s_impsState = 2;
	return ret;
}

struct ClockJumpSlot {
	ClockJumpCallback callback;
	void *userdata;
};
static paf::thread::Mutex s_clockJumpMutex("SceFriendResumeNotificationLock", 0);
static SceUInt64 s_lastProcessClock = 0;
static SceUInt64 s_lastRtcTick = 0;
static ClockJumpSlot s_clockJumpSlots[3];

/* 0x8102b094 */
static void OnClockJumpCheck(void *userdata)
{
	(void)userdata;
	SceKernelSysClock sysClock;
	sysClock.quad = 0;
	SceRtcTick rtcTick;
	rtcTick.tick = 0;
	sceKernelGetProcessTime(&sysClock);
	sceRtcGetCurrentTick(&rtcTick);

	SceUInt64 rtcDelta = rtcTick.tick - s_lastRtcTick;
	SceUInt64 procDelta = sysClock.quad - s_lastProcessClock;
	SceUInt64 high = procDelta;
	SceUInt64 low = rtcDelta;
	if (procDelta < rtcDelta) {
		high = rtcDelta;
		low = procDelta;
	}
	if (static_cast<SceInt64>(high - low) > 500) {
		s_clockJumpMutex.Lock();
		for (int i = 0; i < 3; ++i) {
			if (s_clockJumpSlots[i].callback != NULL)
				s_clockJumpSlots[i].callback(0, s_clockJumpSlots[i].userdata);
		}
		s_clockJumpMutex.Unlock();
	}
	s_lastRtcTick = rtcTick.tick;
	s_lastProcessClock = sysClock.quad;
}

class OnlineStatusJob : public paf::job::JobItem {
public:
	OnlineStatusJob(const SceNpId &npId, SceInt32 status)
		: paf::job::JobItem("QueueOnlineStatus", NULL),
		  m_npId(npId),
		  m_status(status) {}

	virtual ~OnlineStatusJob() {}

	virtual int32_t Run()
	{
		if (GetStorage() != NULL && GetStorage()->IsOpened())
			GetStorage()->UpdatePresence(m_npId.handle.data, m_status, "", "");
		return 0;
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	SceNpId m_npId;
	SceInt32 m_status;
};

class GamePresenceDetailJob : public paf::common::SlotJobItem {
public:
	GamePresenceDetailJob(const SceNpId &npId, const char *title,
			      const char *titleId, const char *statusText)
		: paf::common::SlotJobItem("QueueGamePresenceDetail", NULL),
		  m_npId(npId),
		  m_title(title != NULL ? title : ""),
		  m_titleId(titleId != NULL ? titleId : ""),
		  m_statusText(statusText != NULL ? statusText : "") {}

	virtual ~GamePresenceDetailJob() {}

	virtual int32_t Run()
	{
		if (GetStorage() != NULL && GetStorage()->IsOpened()) {
			GetStorage()->UpdatePresence(m_npId.handle.data, 1,
						     m_title.c_str(), m_titleId.c_str());
		}
		return 0;
	}

private:
	SceNpId m_npId;
	paf::string m_title;
	paf::string m_titleId;
	paf::string m_statusText;
};

class PartyPresenceJob : public paf::common::SlotJobItem {
public:
	PartyPresenceJob(const SceNpId &npId, const char *roomName,
			 SceInt32 roomStatus, SceInt32 roomType)
		: paf::common::SlotJobItem("QueuePartyPresence", NULL),
		  m_npId(npId),
		  m_roomName(roomName != NULL ? roomName : ""),
		  m_roomStatus(roomStatus),
		  m_roomType(roomType) {}

	virtual ~PartyPresenceJob() {}

	virtual int32_t Run()
	{
		if (GetStorage() != NULL && GetStorage()->IsOpened()) {
			GetStorage()->UpdatePartyPresence(m_npId.handle.data, 1,
							  m_roomName.c_str(), m_roomStatus,
							  m_roomType);
		}
		return 0;
	}

private:
	SceNpId m_npId;
	paf::string m_roomName;
	SceInt32 m_roomStatus;
	SceInt32 m_roomType;
};

class TrophyInfoJob : public paf::job::JobItem {
public:
	TrophyInfoJob(const SceNpId &npId, SceInt32 netCtxId, bool isMe)
		: paf::job::JobItem("TrophyInfoJob", NULL),
		  m_npId(npId),
		  m_netCtxId(netCtxId),
		  m_handleId(-1),
		  m_isMe(isMe) {}

	virtual ~TrophyInfoJob() {}

	virtual int32_t Run()
	{
		if (GetStorage() == NULL || !GetStorage()->IsOpened())
			return 0;

		SceInt32 level = 1;
		SceInt32 progress = 0;
		if (m_netCtxId >= 0 && TrophyNetCreateHandle(&m_handleId) == SCE_OK) {
			TrophyNetGetMultiUserInfo(m_netCtxId, m_handleId, &m_npId,
						  &level, &progress);
			TrophyNetDestroyHandle(m_handleId);
			m_handleId = -1;
		}

		if (!m_isMe) {
			GetStorage()->UpdateTrophy(m_npId.handle.data, level, progress,
						   0, 0, 0, 0);
		}
		return 0;
	}

	virtual void Cancel()
	{
		if (m_handleId >= 0)
			TrophyNetAbortHandle(m_handleId);
		paf::job::JobItem::Cancel();
	}

	virtual void Finish(int32_t result)
	{
		(void)result;
	}

private:
	SceNpId m_npId;
	SceInt32 m_netCtxId;
	SceInt32 m_handleId;
	bool m_isMe;
};

} /* namespace */

/* --- Formatting helpers (0x8102a8a4) --- */

paf::wstring FormatFriendTimestamp(paf::Plugin *plugin, const paf::rtc::Tick *nowTick,
				   const paf::rtc::Tick *targetTick)
{
	if (plugin == NULL || nowTick == NULL || targetTick == NULL)
		return paf::wstring(L"");

	paf::rtc::Tick now = *nowTick;
	paf::rtc::Tick target = *targetTick;
	if (now == 0 || target == 0 || static_cast<SceInt64>(now - target) < 0)
		return paf::wstring(L"");

	SceUInt64 elapsedMin = (now - target) / 1000ULL / 1000ULL / 60ULL;
	wchar_t wbuf[32];
	sce_paf_memset(wbuf, 0, sizeof(wbuf));

	if (elapsedMin < 2) {
		const wchar_t *msg = plugin->GetString(paf::IDParam(0x93D80BE7u));
		return paf::wstring(msg != NULL ? msg : L"");
	}
	if (elapsedMin < 60) {
		sce_paf_swprintf(wbuf, 32, L"%lld", static_cast<long long>(elapsedMin));
		const wchar_t *fmt = plugin->GetString(paf::IDParam(0xA6D44F10u));
		return shellFormatText(fmt, wbuf, NULL, NULL, NULL, NULL,
				       NULL, NULL, NULL, NULL, NULL, NULL);
	}

	SceUInt64 elapsedHours = elapsedMin / 60ULL;
	if (elapsedHours < 2) {
		const wchar_t *msg = plugin->GetString(paf::IDParam(0x0989E4ABu));
		return paf::wstring(msg != NULL ? msg : L"");
	}
	if (elapsedHours < 24) {
		sce_paf_swprintf(wbuf, 32, L"%lld", static_cast<long long>(elapsedHours));
		const wchar_t *fmt = plugin->GetString(paf::IDParam(0x3A2A7190u));
		return shellFormatText(fmt, wbuf, NULL, NULL, NULL, NULL,
				       NULL, NULL, NULL, NULL, NULL, NULL);
	}

	paf::rtc::DateTime nowDt;
	paf::rtc::ConvertTickToDateTime(&now, &nowDt, NULL);
	paf::rtc::Tick localTarget = 0;
	if (paf::rtc::ConvertUtcToLocalTime(&target, &localTarget) != 0)
		return paf::wstring(L"");

	paf::rtc::DateTime targetDt;
	paf::rtc::ConvertTickToDateTime(&localTarget, &targetDt, NULL);
	if (nowDt.year == targetDt.year) {
		sce_paf_swprintf(wbuf, 32, L"%d/%d %02d:%02d",
				 static_cast<int>(targetDt.month),
				 static_cast<int>(targetDt.day),
				 static_cast<int>(targetDt.hour),
				 static_cast<int>(targetDt.minute));
	} else {
		paf::datetime::DateTime dt =
			paf::datetime::DateTime::ConvertRtcTickToDateTime(&localTarget);
		dt.Format(wbuf, 32, L"%c", false);
	}
	return paf::wstring(wbuf);
}

/* --- Environment, mount & clock helpers (0x8102acf4..0x8102b2f0) --- */

/* 0x8102acf4 */
SceInt32 OpenFriendsStorageDb(const char *dbPath)
{
	paf::string pathStr(dbPath != NULL ? dbPath : "");
	if (GetStorage() != NULL) {
		SceInt32 ret = GetStorage()->Open(pathStr.c_str());
		if (ret >= 0)
			s_friendsDbConnId = 1;
		return ret;
	}
	return SCE_OK;
}

/* 0x8102ad66 */
SceInt32 CloseFriendsStorageDb()
{
	if (GetStorage() != NULL)
		GetStorage()->Close();
	s_friendsDbConnId = 0;
	return SCE_OK;
}

/* 0x8102ad70 */
SceInt32 GetFriendsStorageDbConnId(SceInt32 *outConnId)
{
	if (s_friendsDbConnId == 0)
		return -1;
	*outConnId = s_friendsDbConnId;
	return SCE_OK;
}

/* 0x8102ad8c */
SceInt32 InitFriendsSystem()
{
	paf::common::MainThreadCallList::Register(OnClockJumpCheck, NULL);
	SceInt32 memoryType = (paf::Framework::Instance()->GetMode() == 5) ? 1 : 0;
	SceInt32 ret = InitImpsPresence(memoryType);
	if (ret >= 0) {
		RegisterImpsObserver();
		if (GetPresenceMgr() != NULL)
			GetPresenceMgr()->Initialize();
	}
	return ret;
}

/* 0x8102adc4 */
SceInt32 TermFriendsSystem()
{
	paf::common::MainThreadCallList::Unregister(OnClockJumpCheck, NULL);
	UnregisterImpsObserver();
	if (GetPresenceMgr() != NULL)
		GetPresenceMgr()->Terminate();
	return TermImpsPresence();
}

/* 0x8102ade6 */
void ReplaceNewlinesWithSpaces(paf::wstring &text)
{
	size_t len = text.length();
	for (size_t i = 0; i < len; ++i) {
		if (text[i] == L'\n')
			text[i] = L' ';
	}
}

/* 0x8102ae0c */
paf::wstring FormatRfc3339LocalTime(paf::Plugin *plugin, const char *rfc3339)
{
	wchar_t emptyBuf[64];
	emptyBuf[0] = L'\0';
	sce_paf_memset(emptyBuf + 1, 0, sizeof(emptyBuf) - sizeof(wchar_t));
	paf::rtc::Tick utcTick = 0;
	paf::rtc::Tick localTick = 0;
	paf::rtc::Tick currentTick = 0;
	paf::rtc::DateTime dt;
	if (paf::rtc::ParseRFC3339(&utcTick, rfc3339) != 0 ||
	    paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick) != 0 ||
	    paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL) != 0) {
		return paf::wstring(emptyBuf);
	}
	paf::rtc::GetCurrentLocalTick(&currentTick);
	return FormatFriendTimestamp(plugin, &currentTick, &localTick);
}

/* 0x8102aee6 */
bool IsAccountSignedIn()
{
	return s_isAccountSignedIn;
}

/* 0x8102aef2 */
SceInt32 RefreshAccountSignedIn()
{
	int signedInVal = 0;
	SceInt32 ret = SceNpManager_B24FC028(&signedInVal);
	if (ret != SCE_OK) {
		s_isAccountSignedIn = false;
		if (paf::Framework::Instance()->GetMode() != 5)
			shellRegMgrLogError(ret, 1);
	} else {
		s_isAccountSignedIn = (signedInVal != 0);
	}
	return ret;
}

/* 0x8102af58 */
SceInt32 IsNpOnline()
{
	return SceNpManager_A775A452();
}

/* 0x8102af60 */
SceInt32 GetRegMgrKeyString(const char *category, const char *name, paf::string &outStr)
{
	char buf[128];
	sce_paf_memset(buf, 0, sizeof(buf));
	SceInt32 ret = sceRegMgrGetKeyStr(category, name, buf, sizeof(buf));
	if (ret != SCE_OK) {
		if (paf::Framework::Instance()->GetMode() != 5)
			shellRegMgrLogError(ret, 1);
	} else {
		outStr.assign(buf, sce_paf_strlen(buf));
	}
	return ret;
}

/* 0x8102afd6 */
SceInt32 RegisterClockJumpCallback(ClockJumpCallback callback, void *userdata)
{
	if (callback == NULL)
		return kErrListInit;
	s_clockJumpMutex.Lock();
	int idx = 0;
	for (; idx < 3; ++idx) {
		if (s_clockJumpSlots[idx].callback == NULL) {
			s_clockJumpSlots[idx].callback = callback;
			s_clockJumpSlots[idx].userdata = userdata;
			break;
		}
	}
	if (idx == 3) {
		s_clockJumpMutex.Unlock();
		return kErrListParam;
	}
	s_clockJumpMutex.Unlock();
	return SCE_OK;
}

/* 0x8102b04c */
void UnregisterClockJumpCallback(ClockJumpCallback callback, void *userdata)
{
	if (callback == NULL)
		return;
	s_clockJumpMutex.Lock();
	for (int i = 0; i < 3; ++i) {
		if (s_clockJumpSlots[i].callback == callback &&
		    s_clockJumpSlots[i].userdata == userdata) {
			s_clockJumpSlots[i].callback = NULL;
			s_clockJumpSlots[i].userdata = NULL;
		}
	}
	s_clockJumpMutex.Unlock();
}

/* 0x8102b182 */
SceInt32 InitFriendsDcnClient()
{
	return dbutil::DCNClient::Initialize(NULL);
}

/* 0x8102b18c */
SceInt32 TermFriendsDcnClient()
{
	return dbutil::DCNClient::Finalize(false);
}

/* 0x8102b196 */
SceInt32 MountFriendsDbPath(paf::string &outDbPath)
{
	SceInt32 ret = SCE_OK;
	if (!s_friendsDbMounted) {
		sce_paf_memset(s_friendsDbMountPoint, 0, sizeof(s_friendsDbMountPoint));
		ret = sceAppMgrAppDataMount(101, s_friendsDbMountPoint);
		if (ret < 0 && ret != static_cast<SceInt32>(0x80800003u))
			return ret;
		s_friendsDbMounted = true;
	}
	outDbPath.clear();
	outDbPath = s_friendsDbMountPoint;
	outDbPath += kFriendsDbRelPath;
	return ret;
}

/* 0x8102b26e */
void UnmountFriendsDbPath()
{
	if (s_friendsDbMounted) {
		sceAppMgrUmount(s_friendsDbMountPoint);
		sce_paf_memset(s_friendsDbMountPoint, 0, sizeof(s_friendsDbMountPoint));
		s_friendsDbMounted = false;
	}
}

/* 0x8102b2a4 */
SceInt32 GetFriendsDbMountPoint(paf::string &outMountPoint)
{
	if (s_friendsDbMounted) {
		outMountPoint.clear();
		outMountPoint = s_friendsDbMountPoint;
		return SCE_OK;
	}
	outMountPoint.clear();
	return kErrTrophyResume;
}

/* --- SceFriendPresenceMgr --- */

SceFriendPresenceMgr::SceFriendPresenceMgr()
	: m_onlineLock("SceFriendOnlineStatusMutex", 0),
	  m_gameLock("SceFriendGamePresenceDetailMutex", 0),
	  m_partyLock("SceFriendPartyPresenceMutex", 0),
	  m_onlineQueue(NULL),
	  m_gameQueue(NULL),
	  m_partyQueue(NULL),
	  m_mgrName(kPresenceMgrName),
	  m_lastUpdateTime(0),
	  m_inited(false)
{
}

SceFriendPresenceMgr::~SceFriendPresenceMgr()
{
	Terminate();
}

SceInt32 SceFriendPresenceMgr::Initialize()
{
	if (m_inited)
		return kErrPresenceInit;

	paf::job::JobQueue::Option opt;
	m_onlineQueue = new paf::job::JobQueue("QueueOnlineStatus", &opt);
	m_gameQueue = new paf::job::JobQueue("QueueGamePresenceDetail", &opt);
	m_partyQueue = new paf::job::JobQueue("QueuePartyPresence", &opt);
	if (m_onlineQueue == NULL || m_gameQueue == NULL || m_partyQueue == NULL) {
		Terminate();
		return kErrPresenceQueue;
	}

	SceKernelSysClock sysClk;
	sce_paf_memset(&sysClk, 0, sizeof(sysClk));
	if (sceKernelGetProcessTime(&sysClk) == SCE_OK)
		m_lastUpdateTime = sysClk.quad;
	m_inited = true;
	return SCE_OK;
}

void SceFriendPresenceMgr::Terminate()
{
	if (!m_inited)
		return;

	FlushQueues();
	if (m_partyQueue != NULL) {
		delete m_partyQueue;
		m_partyQueue = NULL;
	}
	if (m_gameQueue != NULL) {
		delete m_gameQueue;
		m_gameQueue = NULL;
	}
	if (m_onlineQueue != NULL) {
		delete m_onlineQueue;
		m_onlineQueue = NULL;
	}
	m_inited = false;
}

SceInt32 SceFriendPresenceMgr::EnqueueOnlineStatus(const SceNpId &npId, SceInt32 status)
{
	if (!m_inited || m_onlineQueue == NULL)
		return kErrPresenceState;
	if (npId.handle.data[0] == '\0')
		return kErrPresenceArg;

	m_onlineLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(new OnlineStatusJob(npId, status));
	SceInt32 ret = m_onlineQueue->Enqueue(item);
	m_onlineLock.Unlock();
	return (ret < 0) ? kErrPresenceTerm : SCE_OK;
}

SceInt32 SceFriendPresenceMgr::EnqueueGamePresenceDetail(const SceNpId &npId, const char *title,
							 const char *titleId,
							 const char *statusText)
{
	if (!m_inited || m_gameQueue == NULL)
		return kErrPresenceState;
	if (npId.handle.data[0] == '\0')
		return kErrPresenceArg;

	m_gameLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(
		new GamePresenceDetailJob(npId, title, titleId, statusText));
	SceInt32 ret = m_gameQueue->Enqueue(item);
	m_gameLock.Unlock();
	return ret;
}

SceInt32 SceFriendPresenceMgr::EnqueuePartyPresence(const SceNpId &npId, const char *roomName,
						    SceInt32 roomStatus, SceInt32 roomType)
{
	if (!m_inited || m_partyQueue == NULL)
		return kErrPresenceState;
	if (npId.handle.data[0] == '\0')
		return kErrPresenceArg;

	m_partyLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(
		new PartyPresenceJob(npId, roomName, roomStatus, roomType));
	SceInt32 ret = m_partyQueue->Enqueue(item);
	m_partyLock.Unlock();
	return ret;
}

void SceFriendPresenceMgr::FlushQueues()
{
	if (m_onlineQueue != NULL)
		m_onlineQueue->CancelAllItems();
	if (m_gameQueue != NULL)
		m_gameQueue->CancelAllItems();
	if (m_partyQueue != NULL)
		m_partyQueue->CancelAllItems();
}

/* --- SceFriendTrophyManager --- */

SceFriendTrophyManager::SceFriendTrophyManager()
	: m_mgrLock("SceFriendTrophyManagerMutex", 0),
	  m_resumeLock("SceFriendResumeNotificationLock", 0),
	  m_trophyQueue(NULL),
	  m_netCtxId(-1),
	  m_npEnvValid(false),
	  m_inited(false)
{
}

SceFriendTrophyManager::~SceFriendTrophyManager()
{
	Terminate();
}

SceInt32 SceFriendTrophyManager::Initialize()
{
	if (m_inited)
		return SCE_OK;

	paf::job::JobQueue::Option opt;
	m_trophyQueue = new paf::job::JobQueue("SceFriendTrophyInfoQueue", &opt);
	if (m_trophyQueue == NULL)
		return kErrListInit;

	TrophyClientInit(NULL);
	if (TrophyNetInit(NULL) == SCE_OK) {
		TrophyNetCreateContext(&m_netCtxId);
		TrophyNetCheckNpEnv(&m_npEnvValid);
	}

	(void)kFriendsDbRelPath;
	dbutil::DCNClient::InitParam dcnParam;
	sce_paf_memset(&dcnParam, 0, sizeof(dcnParam));
	dbutil::DCNClient::Initialize(&dcnParam);
	m_meInfo.onlineId = "SceFriendTrophyManagerMeInfo";
	m_inited = true;
	return SCE_OK;
}

void SceFriendTrophyManager::Terminate()
{
	if (!m_inited)
		return;

	m_mgrLock.Lock();
	if (m_trophyQueue != NULL) {
		m_trophyQueue->CancelAllItems();
		delete m_trophyQueue;
		m_trophyQueue = NULL;
	}
	if (m_netCtxId >= 0) {
		TrophyNetDestroyContext(m_netCtxId);
		m_netCtxId = -1;
	}
	TrophyNetTerm();
	TrophyClientTerm();
	dbutil::DCNClient::Finalize(false);
	m_inited = false;
	m_mgrLock.Unlock();
}

SceInt32 SceFriendTrophyManager::RequestMeTrophyInfo()
{
	if (!m_inited || m_trophyQueue == NULL)
		return kErrListParam;

	m_mgrLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(
		new TrophyInfoJob(m_meInfo.npId, m_netCtxId, true));
	SceInt32 ret = m_trophyQueue->Enqueue(item);
	m_mgrLock.Unlock();
	return ret;
}

SceInt32 SceFriendTrophyManager::RequestFriendTrophyInfo(const SceNpId &npId)
{
	if (!m_inited || m_trophyQueue == NULL)
		return kErrListParam;

	m_mgrLock.Lock();
	paf::common::SharedPtr<paf::job::JobItem> item(
		new TrophyInfoJob(npId, m_netCtxId, false));
	SceInt32 ret = m_trophyQueue->Enqueue(item);
	m_mgrLock.Unlock();
	return ret;
}

SceInt32 SceFriendTrophyManager::NotifyResume()
{
	m_resumeLock.Lock();
	if (!m_inited) {
		m_resumeLock.Unlock();
		return kErrTrophyResume;
	}
	m_resumeLock.Unlock();
	return RequestMeTrophyInfo();
}

} /* namespace fl_dlg */
