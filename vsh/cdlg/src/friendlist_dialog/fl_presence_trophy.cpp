/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Timestamp formatting, clock-jump monitor, and environment/mount helpers
 * (0x8102a89e..0x8102b348).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <job/job.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <timer/timerlistener.h>
#include <timer/timerlistenerlist.h>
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
static bool s_friendsDbMounted = false;
static bool s_isAccountSignedIn = false;
static ScePfsRndDriveId s_friendsDbMountPoint;
static dbutil::Connection *s_friendsDbConn = NULL;

/* --- Clock jump monitor (0x8102afd6..0x8102b182, 0x8102b2f0) --- */

struct ClockJumpTicks {
	ClockJumpTicks() : lastProcessClock(0), lastRtcTick(0) {}

	SceUInt64 lastProcessClock;
	SceUInt64 lastRtcTick;
};

struct ClockJumpSlot {
	ClockJumpSlot() : callback(NULL), userdata(NULL) {}

	ClockJumpCallback callback;
	void *userdata;
};

static paf::thread::Mutex s_clockJumpMutex("SceFriendResumeNotificationLock", 0);
static ClockJumpTicks s_clockJumpTicks;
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

	SceUInt64 rtcDelta = rtcTick.tick - s_clockJumpTicks.lastRtcTick;
	SceUInt64 procDelta = sysClock.quad - s_clockJumpTicks.lastProcessClock;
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
	s_clockJumpTicks.lastRtcTick = rtcTick.tick;
	s_clockJumpTicks.lastProcessClock = sysClock.quad;
}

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

	SceInt64 elapsedMin = static_cast<SceInt64>(now - target) / 1000LL / 1000LL / 60LL;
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

	SceInt64 elapsedHours = elapsedMin / 60LL;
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

/* the dialog plugin calls the steps itself; an application opens and closes it all in one call,
   and has them only inside it */
#ifdef FL_FRIENDS_SYSTEM_OPEN
#define FL_FRIENDS_SYSTEM_STEP	static inline
#else
#define FL_FRIENDS_SYSTEM_STEP
#endif

/* 0x8102acf4 */
FL_FRIENDS_SYSTEM_STEP SceInt32 OpenFriendsStorageDb(const char *dbPath)
{
	paf::string pathStr(dbPath);
	return SceFriendStorage::Open(pathStr, &s_friendsDbConn, 0, 30000);
}

/* 0x8102ad66 */
FL_FRIENDS_SYSTEM_STEP SceInt32 CloseFriendsStorageDb()
{
	SceFriendStorage::Close();
	return SCE_OK;
}

/* 0x8102ad70 */
SceInt32 GetFriendsStorageDbConn(dbutil::Connection **outConn)
{
	if (s_friendsDbConn == NULL)
		return -1;
	*outConn = s_friendsDbConn;
	return SCE_OK;
}

/* 0x8102ad8c */
FL_FRIENDS_SYSTEM_STEP SceInt32 InitFriendsSystem()
{
	paf::common::MainThreadCallList::Register(OnClockJumpCheck, NULL);
	SceInt32 ret;
	if (paf::Framework::Instance()->GetMode() == 5)
		ret = InitImpsPresence(1);
	else
		ret = InitImpsPresence(0);
	if (ret >= 0)
		return SceFriendStorage::GetInstance()->StartPresenceJobs();
	return ret;
}

/* 0x8102adc4 */
FL_FRIENDS_SYSTEM_STEP SceInt32 TermFriendsSystem()
{
	paf::common::MainThreadCallList::Unregister(OnClockJumpCheck, NULL);
	UnregisterImpsObserver();
	SceFriendStorage::GetInstance()->StopPresenceJobs();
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
		sce_paf_memset(&s_friendsDbMountPoint, 0, sizeof(s_friendsDbMountPoint));
		ret = sceAppMgrAppDataMount(101, &s_friendsDbMountPoint);
		if (ret < 0 && ret != static_cast<SceInt32>(0x80800003u))
			return ret;
		s_friendsDbMounted = true;
	}
	outDbPath.clear();
	outDbPath = s_friendsDbMountPoint.drive_id;
	outDbPath += kFriendsDbRelPath;
	return ret;
}

/* 0x8102b26e */
FL_FRIENDS_SYSTEM_STEP void UnmountFriendsDbPath()
{
	if (s_friendsDbMounted) {
		sceAppMgrUmount(s_friendsDbMountPoint.drive_id);
		sce_paf_memset(&s_friendsDbMountPoint, 0, sizeof(s_friendsDbMountPoint));
		s_friendsDbMounted = false;
	}
}

#ifdef FL_FRIENDS_SYSTEM_OPEN
/* ScePsnMail 0x81086d62: the friends database and its presence jobs, in one call */
SceInt32 OpenFriendsSystem()
{
	paf::string dbPath;

	dbPath.clear();
	SceInt32 ret = MountFriendsDbPath(dbPath);
	if (ret >= 0) {
		ret = OpenFriendsStorageDb(dbPath.c_str());
		if (ret >= 0)
			InitFriendsSystem();
	}
	return ret;
}

/* ScePsnMail 0x81086e4a */
SceInt32 CloseFriendsSystem()
{
	AppPluginOnExit();
	TermFriendsSystem();
	CloseFriendsStorageDb();
	UnmountFriendsDbPath();
	return SCE_OK;
}
#endif

/* 0x8102b2a4 */
SceInt32 GetFriendsDbMountPoint(paf::string &outMountPoint)
{
	if (s_friendsDbMounted) {
		outMountPoint.clear();
		outMountPoint = s_friendsDbMountPoint.drive_id;
		return SCE_OK;
	}
	outMountPoint.clear();
	return kErrTrophyResume;
}

} /* namespace fl_dlg */
