/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Presence/activity/party IMPS observers, trophy manager & batch info jobs,
 * timestamp formatting, clock-jump monitor, and environment/mount helpers
 * (0x8102a048..0x8102c17c).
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

static const SceInt32 kErrPresenceObsInvalid = static_cast<SceInt32>(0x80101C60u);
static const SceInt32 kErrPresenceObsFull    = static_cast<SceInt32>(0x80101C61u);
static const SceInt32 kErrPresenceObsMissing = static_cast<SceInt32>(0x80101C62u);
static const SceInt32 kErrActivityObsInvalid = static_cast<SceInt32>(0x80101C70u);
static const SceInt32 kErrActivityObsFull    = static_cast<SceInt32>(0x80101C71u);
static const SceInt32 kErrActivityObsMissing = static_cast<SceInt32>(0x80101C72u);

static const SceUInt64 kTrophyRefreshIntervalUs = 300000000ULL; /* 0x11E1A300 (5 min) */
static const SceInt32 kTrophyTimerEventId = 2;

static const char kFriendsDbRelPath[] = "/database/friends.db";
static bool s_friendsDbMounted = false;
static bool s_isAccountSignedIn = false;
static char s_friendsDbMountPoint[16];
static dbutil::Connection *s_friendsDbConn = NULL;
static SceUInt32 s_impsState = 0;

/* --- Me Presence / Activity / Party IMPS observers (0x8102a048..0x8102a774) --- */

struct MePresenceObserverSlot {
	MePresenceObserverSlot() : id(-1), callback(NULL), userdata(NULL) {}

	SceInt32 id;
	MePresenceObserverCb callback;
	void *userdata;
};

struct MeActivityObserverSlot {
	MeActivityObserverSlot() : id(-1), callback(NULL), userdata(NULL) {}

	SceInt32 id;
	MeActivityObserverCb callback;
	void *userdata;
};

struct PartyPresenceInfo {
	SceUInt32 words[115];
};
typedef char PartyPresenceInfoSize[sizeof(PartyPresenceInfo) == 460 ? 1 : -1];

typedef void (*PartyPresenceObserverCb)(const PartyPresenceInfo *info, void *userdata);

static paf::thread::Mutex s_onlineStatusMutex("SceFriendOnlineStatusMutex", 0);
static MePresenceObserverSlot s_onlineObservers[2];
static SceInt32 s_meOnlineStatus = 0;
static SceInt32 s_onlineObserverCount = 0;

static paf::thread::Mutex s_gamePresenceMutex("SceFriendGamePresenceDetailMutex", 0);
static MeActivityObserverSlot s_activityObservers[2];
static MeActivityInfo s_meActivityInfo;
static SceInt32 s_activityObserverCount = 0;

static paf::thread::Mutex s_partyPresenceMutex("SceFriendPartyPresenceMutex", 0);
static PartyPresenceInfo s_partyPresenceInfo;
static PartyPresenceObserverCb s_partyObserverCb = NULL;
static void *s_partyObserverUserdata = NULL;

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
	if (s_impsState >= 1)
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
	if (s_impsState < 1)
		return SCE_OK;
	SceInt32 ret = sceNpImpsUtilityTerm();
	if (ret == SCE_OK)
		s_impsState = 0;
	return ret;
}

/* 0x8102a4f8 */
static void DispatchOnlineStatus(void *userdata)
{
	(void)userdata;
	s_onlineStatusMutex.Lock();
	for (int i = 0; i < 2; ++i) {
		if (s_onlineObservers[i].callback != NULL)
			s_onlineObservers[i].callback(s_meOnlineStatus, s_onlineObservers[i].userdata);
	}
	s_onlineStatusMutex.Unlock();
}

/* 0x8102a542 */
static void OnMeOnlineStatusChanged(int status, void *arg)
{
	(void)arg;
	s_onlineStatusMutex.Lock();
	s_meOnlineStatus = status;
	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"QueueOnlineStatus", DispatchOnlineStatus, NULL);
	s_onlineStatusMutex.Unlock();
}

/* 0x8102a586 */
static void DispatchGamePresenceDetail(void *userdata)
{
	(void)userdata;
	s_gamePresenceMutex.Lock();
	for (int i = 0; i < 2; ++i) {
		if (s_activityObservers[i].callback != NULL) {
			s_activityObservers[i].callback(&s_meActivityInfo,
							s_activityObservers[i].userdata);
		}
	}
	s_gamePresenceMutex.Unlock();
}

/* 0x8102a5ce */
static void OnMeGamePresenceDetailChanged(const void *message, void *arg)
{
	(void)arg;
	s_gamePresenceMutex.Lock();
	s_meActivityInfo = *static_cast<const MeActivityInfo *>(message);
	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"QueueGamePresenceDetail", DispatchGamePresenceDetail, NULL);
	s_gamePresenceMutex.Unlock();
}

/* 0x8102a626 */
static void DispatchPartyPresence(void *userdata)
{
	(void)userdata;
	s_partyPresenceMutex.Lock();
	if (s_partyObserverCb != NULL)
		s_partyObserverCb(&s_partyPresenceInfo, s_partyObserverUserdata);
	s_partyPresenceMutex.Unlock();
}

/* 0x8102a660 */
static void OnPartyPresenceChanged(const void *message, void *arg)
{
	s_partyPresenceMutex.Lock();
	s_partyPresenceInfo = *static_cast<const PartyPresenceInfo *>(message);
	paf::thread::CallQueue::main_thread_callqueue.Enqueue(
		"QueuePartyPresence", DispatchPartyPresence, arg);
	s_partyPresenceMutex.Unlock();
}

/* 0x8102a4b2 */
static void UnregisterImpsObserver()
{
	if (s_impsState <= 4) {
		if (s_impsState <= 2)
			return;
	} else {
		paf::common::MainThreadCallList::Unregister(PollImpsCallback, NULL);
		s_impsState = 4;
	}
	if (sceNpImpsUtilityUnregisterObserver() == SCE_OK)
		s_impsState = 2;
}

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

/* --- SceFriendTrophyManager (144B, 0x8102b348..0x8102c17c) --- */

typedef void (*TrophyPollCallback)(void *userdata);

/* 20B TimerListener subclass (vtable 0x81067138, 0x8102b348..0x8102b3f6, 0x8104a06c..0x8104a0b8) */
class TrophyPollTimerListener : public paf::TimerListener {
public:
	/* 0x8102b348 */
	TrophyPollTimerListener(float intervalMs, TrophyPollCallback cb, void *userdata);

	virtual ~TrophyPollTimerListener() {}

	virtual void OnTick(void *tick_context, void *user_context)
	{
		(void)tick_context;
		(void)user_context;
	}

	/* 0x8102b3e8 */
	virtual void OnFinish(void *tick_context, void *user_context)
	{
		(void)tick_context;
		(void)user_context;
		m_callback(m_userdata);
	}

private:
	TrophyPollCallback m_callback;
	void *m_userdata;
};
typedef char TrophyPollTimerListenerSize[sizeof(TrophyPollTimerListener) == 20 ? 1 : -1];

TrophyPollTimerListener::TrophyPollTimerListener(float intervalMs, TrophyPollCallback cb,
						 void *userdata)
	: paf::TimerListener(new paf::Timer(intervalMs, 0, 0, -1, NULL), NULL),
	  m_callback(cb),
	  m_userdata(userdata)
{
}

class TrophyManagerImpl;
static TrophyManagerImpl *s_trophyMgr = NULL;
static SceInt32 s_trophyInitRefCount = 0;
static paf::thread::Mutex s_trophyMgrMutex("SceFriendTrophyManagerMutex", 0);

/* 52B JobItem subclass (vtable 0x81067150, 0x8104a0b8..0x8104a1d8) */
class TrophyInfoJob : public paf::job::JobItem {
public:
	TrophyInfoJob(const SceNpId *npIds, SceUInt32 count)
		: paf::job::JobItem("TrophyInfoJob", NULL),
		  m_reqIds(NULL),
		  m_reqCount(count),
		  m_handle(0),
		  m_outInfos(NULL),
		  m_outCount(0),
		  m_reserved(0)
	{
		SceSize reqBytes = count * sizeof(SceNpId);
		m_reqIds = static_cast<SceNpId *>(sce_paf_malloc(reqBytes));
		sce_paf_memset(m_reqIds, 0, reqBytes);
		sce_paf_memcpy(m_reqIds, npIds, reqBytes);

		SceSize outBytes = count * sizeof(MeTrophySummary);
		m_outInfos = static_cast<MeTrophySummary *>(sce_paf_malloc(outBytes));
		sce_paf_memset(m_outInfos, 0, outBytes);
	}

	/* 0x8104a0b8 / 0x8104a0ec */
	virtual ~TrophyInfoJob()
	{
		if (m_reqIds != NULL) {
			sce_paf_free(m_reqIds);
			m_reqIds = NULL;
		}
		if (m_outInfos != NULL) {
			sce_paf_free(m_outInfos);
			m_outInfos = NULL;
		}
	}

	/* 0x8104a124 */
	virtual void Cancel()
	{
		if (m_handle != 0)
			TrophyNetAbortHandle(m_handle);
		paf::job::JobItem::Cancel();
	}

	/* 0x8104a138 */
	virtual int32_t Run();

	/* 0x8104a1c4 */
	virtual void Finish(int32_t result)
	{
		(void)result;
		if (m_handle != 0) {
			TrophyNetDestroyHandle(m_handle);
			m_handle = 0;
		}
	}

	SceInt32 PrepareHandle()
	{
		if (m_handle != 0)
			return SCE_OK;
		SceInt32 ret = TrophyNetCreateHandle(&m_handle);
		if (ret < 0)
			m_handle = 0;
		return ret;
	}

private:
	SceNpId *m_reqIds;
	SceUInt32 m_reqCount;
	SceInt32 m_handle;
	MeTrophySummary *m_outInfos;
	SceUInt32 m_outCount;
	SceInt32 m_reserved;
};
typedef char TrophyInfoJobSize[sizeof(TrophyInfoJob) == 52 ? 1 : -1];

class TrophyManagerImpl {
public:
	/* 0x8102b3f6 */
	TrophyManagerImpl();

	/* 0x8102b438 */
	static SceInt32 Term();

	/* 0x8102b518 */
	static SceInt32 Init();

	/* 0x8102b63c */
	SceInt32 OnTrophyInfoReceived(SceUInt32 reqCount, const MeTrophySummary *infos,
				      SceUInt32 count);

	/* 0x8102b734 */
	SceInt32 OnTrophyInfoMissing(const SceNpId *reqIds, SceUInt32 reqCount,
				     const MeTrophySummary *gotInfos, SceUInt32 gotCount);

	/* 0x8102b95e */
	void Start();

	/* 0x8102b9e8 */
	void Stop();

	/* 0x8102ba36 */
	void EnqueueFriendNpId(const SceNpId *npId);

	/* 0x8102bb46 */
	void RegisterFriendTimer(paf::ui::Widget *widget, const paf::rtc::Tick *updateTick,
				 FriendTrophyNeedUpdateCb cb, void *userdata);

	/* 0x8102bbe8 */
	void KillWidgetTimer(paf::ui::Widget *widget);

	/* 0x8102bc38 */
	void GetMeSummary(MeTrophySummary *outSummary, paf::rtc::Tick *outTick);

	/* 0x8102bca0 */
	void RegisterMeTimer(paf::ui::Widget *widget, const SceNpId *npId,
			     const paf::rtc::Tick *updateTick);

	/* 0x8102bd4a */
	void RegisterMeObserver(paf::ui::Widget *widget, const SceNpId *npId,
				const paf::rtc::Tick *updateTick,
				MeTrophyObserverCb cb, void *userdata);

	/* 0x8102bd5e */
	void UnregisterMeObserver(paf::ui::Widget *widget);

	/* 0x8102bd74 */
	static void DispatchMeTrophyCallback(void *userdata);

	/* 0x8102bdb0 */
	static void OnMeTrophyTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userdata);

	/* 0x8102bebe */
	static void FlushPendingRequests(void *userdata);

	SceInt32 m_netCtxId;
	bool m_npEnvValid;
	bool m_isSyncing;
	SceInt32 m_netHandleId;
	paf::job::JobQueue *m_trophyQueue;
	paf::vector<SceNpId> m_pendingNpIds;
	MeTrophySummary m_meSummary;
	paf::rtc::Tick m_meUpdateTick;
	MeTrophyObserverCb m_meCallback;
	void *m_meUserdata;
	TrophyPollTimerListener *m_timerListener;
	SceInt32 m_startRefCount;
};
typedef char TrophyManagerImplSize[sizeof(TrophyManagerImpl) == 144 ? 1 : -1];

/* 0x8102b3f6 */
TrophyManagerImpl::TrophyManagerImpl()
	: m_netCtxId(0),
	  m_npEnvValid(false),
	  m_isSyncing(false),
	  m_netHandleId(0),
	  m_trophyQueue(NULL),
	  m_pendingNpIds(),
	  m_meUpdateTick(0),
	  m_meCallback(NULL),
	  m_meUserdata(NULL),
	  m_timerListener(NULL),
	  m_startRefCount(0)
{
	sce_paf_memset(&m_meSummary, 0, sizeof(m_meSummary));
	m_meSummary.level = 1;
}

/* 0x8102b438 */
SceInt32 TrophyManagerImpl::Term()
{
	s_trophyMgrMutex.Lock();
	if (s_trophyMgr == NULL || s_trophyInitRefCount <= 0) {
		s_trophyMgrMutex.Unlock();
		return -1;
	}
	--s_trophyInitRefCount;
	if (s_trophyInitRefCount > 0) {
		s_trophyMgrMutex.Unlock();
		return -1;
	}
	if (s_trophyMgr->m_trophyQueue != NULL) {
		s_trophyMgr->m_trophyQueue->CancelAllItems();
		s_trophyMgr->m_trophyQueue->WaitEmpty();
		if (s_trophyMgr->m_trophyQueue != NULL) {
			delete s_trophyMgr->m_trophyQueue;
		}
		s_trophyMgr->m_trophyQueue = NULL;
	}
	if (s_trophyMgr->m_netCtxId != 0)
		TrophyNetDestroyContext(s_trophyMgr->m_netCtxId);
	TrophyNetTerm();
	SceInt32 ret = TrophyClientTerm();
	if (s_trophyMgr != NULL)
		delete s_trophyMgr;
	s_trophyMgr = NULL;
	s_trophyMgrMutex.Unlock();
	return ret;
}

/* 0x8102b518 */
SceInt32 TrophyManagerImpl::Init()
{
	s_trophyMgrMutex.Lock();
	if (s_trophyMgr == NULL)
		s_trophyMgr = new TrophyManagerImpl();
	if (s_trophyInitRefCount < 0) {
		s_trophyMgrMutex.Unlock();
		return -1;
	}
	++s_trophyInitRefCount;
	if (s_trophyInitRefCount > 1) {
		s_trophyMgrMutex.Unlock();
		return -1;
	}

	paf::job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = paf::thread::GetPriority()->high;
	opt.stackSize = 0x4000;
	s_trophyMgr->m_trophyQueue = new paf::job::JobQueue("SceFriendTrophyInfoQueue", &opt);

	SceInt32 ret = TrophyClientInit(NULL);
	if (ret < 0 ||
	    (ret = TrophyNetInit(NULL)) < 0 ||
	    (ret = TrophyNetCreateContext(&s_trophyMgr->m_netCtxId)) < 0 ||
	    (ret = TrophyNetCheckNpEnv(&s_trophyMgr->m_npEnvValid)) < 0) {
		Term();
		s_trophyMgrMutex.Unlock();
		return ret;
	}

	s_trophyMgrMutex.Unlock();
	return ret;
}

/* 0x8102b63c */
SceInt32 TrophyManagerImpl::OnTrophyInfoReceived(SceUInt32 reqCount,
						 const MeTrophySummary *infos,
						 SceUInt32 count)
{
	(void)reqCount;
	SceNpId selfNpId;
	SceInt32 ctxId = SceNpManager_8D7981D4();
	if (ctxId >= 0) {
		SceNpManager_82DA7CFD(ctxId, &selfNpId);
		SceNpManager_80036A44(ctxId);
	}
	for (SceUInt32 i = 0; i < count; ++i) {
		if (sce_paf_strncmp(selfNpId.handle.data, infos[i].npId.handle.data, 16) == 0) {
			m_meSummary = infos[i];
			paf::rtc::GetCurrentTick(&m_meUpdateTick);
			paf::thread::CallQueue::main_thread_callqueue.Enqueue(
				"SceFriendTrophyManagerMeInfo", DispatchMeTrophyCallback, NULL);
		}
	}
	return GetStorage()->UpdateTrophyBatch(infos, count);
}

/* 0x8102b734 */
SceInt32 TrophyManagerImpl::OnTrophyInfoMissing(const SceNpId *reqIds, SceUInt32 reqCount,
						const MeTrophySummary *gotInfos,
						SceUInt32 gotCount)
{
	paf::vector<SceNpId> missing;
	for (SceUInt32 i = 0; i < reqCount; ++i)
		missing.push_back(reqIds[i]);

	for (paf::vector<SceNpId>::iterator it = missing.begin(); it != missing.end();) {
		SceNpId cur = *it;
		bool found = false;
		for (SceUInt32 j = 0; j < gotCount; ++j) {
			if (sce_paf_strncmp(cur.handle.data, gotInfos[j].npId.handle.data, 16) == 0) {
				found = true;
				break;
			}
		}
		if (found) {
			it = missing.erase(it);
		} else {
			++it;
		}
	}

	SceUInt32 rem = static_cast<SceUInt32>(missing.size());
	if (rem == 0)
		return SCE_OK;

	MeTrophySummary *defaults = new MeTrophySummary[rem];
	sce_paf_memset(defaults, 0, rem * sizeof(MeTrophySummary));
	for (SceUInt32 i = 0; i < rem; ++i) {
		sce_paf_memcpy(&defaults[i].npId, &missing.back(), sizeof(SceNpId));
		missing.pop_back();
		defaults[i].level = 1;
	}
	SceInt32 ret = GetStorage()->UpdateTrophyBatch(defaults, rem);
	delete[] defaults;
	return ret;
}

/* 0x8102b95e */
void TrophyManagerImpl::Start()
{
	if (m_startRefCount < 0)
		return;
	++m_startRefCount;
	if (m_startRefCount > 1 || m_timerListener != NULL)
		return;
	m_timerListener = new TrophyPollTimerListener(1000.0f, FlushPendingRequests, this);
	paf::TimerListenerList::ListenerParam param(m_timerListener, true, NULL, NULL);
	paf::TimerListenerList::s_default_list->Register(param);
}

/* 0x8102b9e8 */
void TrophyManagerImpl::Stop()
{
	if (m_startRefCount <= 0)
		return;
	--m_startRefCount;
	if (m_startRefCount > 0)
		return;
	if (m_timerListener != NULL) {
		paf::TimerListenerList::s_default_list->Unregister(m_timerListener);
		delete m_timerListener;
		m_timerListener = NULL;
	}
	if (m_trophyQueue != NULL) {
		m_trophyQueue->CancelAllItems();
		if (m_trophyQueue != NULL)
			m_trophyQueue->CancelAllItems();
	}
}

/* 0x8102ba36 */
void TrophyManagerImpl::EnqueueFriendNpId(const SceNpId *npId)
{
	if (s_trophyMgr == NULL || npId == NULL)
		return;
	for (paf::vector<SceNpId>::iterator it = s_trophyMgr->m_pendingNpIds.begin();
	     it != s_trophyMgr->m_pendingNpIds.end(); ++it) {
		SceNpId existing = *it;
		if (sce_paf_strncmp(existing.handle.data, npId->handle.data, 16) == 0)
			return;
	}
	s_trophyMgr->m_pendingNpIds.push_back(*npId);
}

/* 0x8102bb46 */
void TrophyManagerImpl::RegisterFriendTimer(paf::ui::Widget *widget,
					    const paf::rtc::Tick *updateTick,
					    FriendTrophyNeedUpdateCb cb, void *userdata)
{
	if (widget == NULL)
		return;
	paf::rtc::Tick prev = *updateTick;
	paf::rtc::Tick now = 0;
	paf::rtc::GetCurrentTick(&now);
	if (static_cast<SceUInt64>(now - prev) > kTrophyRefreshIntervalUs)
		widget->SetTimeoutEvent(kTrophyTimerEventId, 500.0f, cb, userdata);
}

/* 0x8102bbe8 */
void TrophyManagerImpl::KillWidgetTimer(paf::ui::Widget *widget)
{
	if (widget == NULL)
		return;
	if (widget->m_map_t_listener.find(paf::ui::Handler::CB_TIMEOUT | kTrophyTimerEventId) !=
	    widget->m_map_t_listener.end()) {
		widget->KillTimeoutEvent(kTrophyTimerEventId);
	}
}

/* 0x8102bc38 */
void TrophyManagerImpl::GetMeSummary(MeTrophySummary *outSummary, paf::rtc::Tick *outTick)
{
	*outSummary = m_meSummary;
	*outTick = m_meUpdateTick;
}

/* 0x8102bca0 */
void TrophyManagerImpl::RegisterMeTimer(paf::ui::Widget *widget, const SceNpId *npId,
					const paf::rtc::Tick *updateTick)
{
	if (widget == NULL || npId == NULL)
		return;
	paf::rtc::Tick prev = *updateTick;
	paf::rtc::Tick now = 0;
	paf::rtc::GetCurrentTick(&now);
	if (static_cast<SceUInt64>(now - prev) > kTrophyRefreshIntervalUs) {
		widget->SetTimeoutEvent(kTrophyTimerEventId, 500.0f, OnMeTrophyTimer,
					const_cast<SceNpId *>(npId));
	}
}

/* 0x8102bd4a */
void TrophyManagerImpl::RegisterMeObserver(paf::ui::Widget *widget, const SceNpId *npId,
					   const paf::rtc::Tick *updateTick,
					   MeTrophyObserverCb cb, void *userdata)
{
	m_meUserdata = userdata;
	m_meCallback = cb;
	RegisterMeTimer(widget, npId, updateTick);
}

/* 0x8102bd5e */
void TrophyManagerImpl::UnregisterMeObserver(paf::ui::Widget *widget)
{
	m_meUserdata = NULL;
	m_meCallback = NULL;
	KillWidgetTimer(widget);
}

/* 0x8102bd74 */
void TrophyManagerImpl::DispatchMeTrophyCallback(void *userdata)
{
	(void)userdata;
	if (s_trophyMgr != NULL && s_trophyMgr->m_meCallback != NULL) {
		s_trophyMgr->m_meCallback(&s_trophyMgr->m_meSummary, &s_trophyMgr->m_meUpdateTick,
					  s_trophyMgr->m_meUserdata);
		s_trophyMgr->m_meCallback = NULL;
		s_trophyMgr->m_meUserdata = NULL;
	}
}

/* 0x8102bdb0 */
void TrophyManagerImpl::OnMeTrophyTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	const SceNpId *npId = static_cast<const SceNpId *>(userdata);
	if (s_trophyMgr == NULL || npId == NULL)
		return;
	for (paf::vector<SceNpId>::iterator it = s_trophyMgr->m_pendingNpIds.begin();
	     it != s_trophyMgr->m_pendingNpIds.end(); ++it) {
		SceNpId existing = *it;
		if (sce_paf_strncmp(existing.handle.data, npId->handle.data, 16) == 0)
			return;
	}
	s_trophyMgr->m_pendingNpIds.push_back(*npId);
}

/* 0x8102bebe */
void TrophyManagerImpl::FlushPendingRequests(void *userdata)
{
	(void)userdata;
	if (s_trophyMgr == NULL)
		return;
	SceUInt32 count = static_cast<SceUInt32>(s_trophyMgr->m_pendingNpIds.size());
	if (count == 0)
		return;

	SceNpId ids[count];
	sce_paf_memset(ids, 0, count * sizeof(SceNpId));
	for (SceInt32 i = static_cast<SceInt32>(s_trophyMgr->m_pendingNpIds.size()) - 1; i >= 0; --i) {
		ids[i] = s_trophyMgr->m_pendingNpIds.back();
		s_trophyMgr->m_pendingNpIds.pop_back();
	}

	if (s_trophyMgr->m_trophyQueue != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> item(
			static_cast<paf::job::JobItem *>(new TrophyInfoJob(ids, count)));
		if (item) {
			TrophyInfoJob *job = static_cast<TrophyInfoJob *>(item.get());
			if (job->PrepareHandle() == SCE_OK)
				s_trophyMgr->m_trophyQueue->Enqueue(item);
		}
	}
	s_trophyMgr->m_pendingNpIds.clear();
}

/* 0x8104a138 */
int32_t TrophyInfoJob::Run()
{
	if (s_trophyMgr == NULL)
		return SCE_OK;
	SceInt32 ret = -1;
	if (m_handle != 0 && s_trophyMgr->m_netCtxId != 0) {
		ret = TrophyNetGetMultiUserInfo(m_handle, s_trophyMgr->m_netCtxId,
						m_reqIds, m_reqCount, m_outInfos, &m_outCount);
	}
	if (!IsCanceled()) {
		if (ret == SCE_OK)
			s_trophyMgr->OnTrophyInfoReceived(m_reqCount, m_outInfos, m_outCount);
		return s_trophyMgr->OnTrophyInfoMissing(m_reqIds, m_reqCount,
							m_outInfos, m_outCount);
	}
	return ret;
}

} /* namespace */

/* --- Presence / Activity / IMPS observer registration (0x8102a048..0x8102a4b2) --- */

/* 0x8102a048 */
SceInt32 RegisterMePresenceObserver(SceInt32 *outStatus, MePresenceObserverCb cb, void *userdata)
{
	s_onlineStatusMutex.Lock();
	if (cb == NULL) {
		s_onlineStatusMutex.Unlock();
		return kErrPresenceObsInvalid;
	}
	if (s_onlineObserverCount == 2) {
		s_onlineStatusMutex.Unlock();
		return kErrPresenceObsFull;
	}
	SceInt32 foundIdx = -1;
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_onlineObservers[i].id != i && s_onlineObservers[i].id == -1) {
			s_onlineObservers[i].id = i;
			s_onlineObservers[i].callback = cb;
			s_onlineObservers[i].userdata = userdata;
			++s_onlineObserverCount;
			*outStatus = s_meOnlineStatus;
			foundIdx = i;
			break;
		}
	}
	SceInt32 ret = s_onlineObservers[foundIdx].id;
	s_onlineStatusMutex.Unlock();
	return ret;
}

/* 0x8102a112 */
SceInt32 UnregisterMePresenceObserver(SceInt32 handle)
{
	s_onlineStatusMutex.Lock();
	if (handle < 0 || handle > 1) {
		s_onlineStatusMutex.Unlock();
		return kErrPresenceObsInvalid;
	}
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_onlineObservers[i].id != -1 && s_onlineObservers[i].id == handle) {
			s_onlineObservers[i].id = -1;
			s_onlineObservers[i].callback = NULL;
			s_onlineObservers[i].userdata = NULL;
			--s_onlineObserverCount;
			s_onlineStatusMutex.Unlock();
			return SCE_OK;
		}
	}
	s_onlineStatusMutex.Unlock();
	return kErrPresenceObsMissing;
}

/* 0x8102a1a2 */
SceInt32 RegisterMeActivityObserver(MeActivityInfo *outActivity, MeActivityObserverCb cb,
				    void *userdata)
{
	s_gamePresenceMutex.Lock();
	if (cb == NULL) {
		s_gamePresenceMutex.Unlock();
		return kErrActivityObsInvalid;
	}
	if (s_activityObserverCount == 2) {
		s_gamePresenceMutex.Unlock();
		return kErrActivityObsFull;
	}
	SceInt32 foundIdx = -1;
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_activityObservers[i].id != i && s_activityObservers[i].id == -1) {
			s_activityObservers[i].id = i;
			s_activityObservers[i].callback = cb;
			s_activityObservers[i].userdata = userdata;
			++s_activityObserverCount;
			*outActivity = s_meActivityInfo;
			foundIdx = i;
			break;
		}
	}
	SceInt32 ret = s_activityObservers[foundIdx].id;
	s_gamePresenceMutex.Unlock();
	return ret;
}

/* 0x8102a282 */
SceInt32 UnregisterMeActivityObserver(SceInt32 handle)
{
	s_gamePresenceMutex.Lock();
	if (handle < 0 || handle > 1) {
		s_gamePresenceMutex.Unlock();
		return kErrActivityObsInvalid;
	}
	for (SceInt32 i = 0; i < 2; ++i) {
		if (s_activityObservers[i].id != -1 && s_activityObservers[i].id == handle) {
			s_activityObservers[i].id = -1;
			s_activityObservers[i].callback = NULL;
			s_activityObservers[i].userdata = NULL;
			--s_activityObserverCount;
			s_gamePresenceMutex.Unlock();
			return SCE_OK;
		}
	}
	s_gamePresenceMutex.Unlock();
	return kErrActivityObsMissing;
}

/* 0x8102a3c2 */
SceInt32 RegisterImpsPresenceObserver()
{
	SceInt32 ret = SCE_OK;
	if (s_impsState < 3) {
		NpImpsUtilityIpcCallbacks cbs;
		sce_paf_memset(&cbs, 0, sizeof(cbs));
		cbs.friendOnlineStatus = StorageOnFriendOnlineStatus;
		cbs.platformFriendGamePresenceDetail = StorageOnPlatformFriendGamePresence;
		cbs.friendPartyPresence = StorageOnFriendPartyPresence;
		cbs.myOnlineStatus = OnMeOnlineStatusChanged;
		sce_paf_memset(&s_meActivityInfo, 0, sizeof(s_meActivityInfo));
		cbs.myGamePresenceDetail = OnMeGamePresenceDetailChanged;
		cbs.myPartyPresence = OnPartyPresenceChanged;
		sce_paf_memset(&s_partyPresenceInfo, 0, sizeof(s_partyPresenceInfo));
		cbs.friendList = StorageOnFriendListEvent;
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

/* --- Trophy Manager public bridge wrappers (0x8102a7b0..0x8102a8a4) --- */

/* 0x8102a7b0 */
SceInt32 FriendPluginRouterInit()
{
	return TrophyManagerImpl::Init();
}

/* 0x8102a7b8 */
SceInt32 FriendPluginRouterTerm()
{
	return TrophyManagerImpl::Term();
}

/* 0x8102a7c0 */
SceInt32 IsTrophyObserverEnabled()
{
	if (s_trophyMgr != NULL)
		return s_trophyMgr->m_npEnvValid ? 1 : 0;
	return 0;
}

/* 0x8102a7d2 */
void AppPresenceAttach()
{
	if (s_trophyMgr != NULL)
		s_trophyMgr->Start();
}

/* 0x8102a7e6 */
void AppPresenceDetach()
{
	if (s_trophyMgr != NULL)
		s_trophyMgr->Stop();
}

/* 0x8102a7fa */
void RequestFriendTrophyByNpId(const SceNpId *npId)
{
	if (s_trophyMgr != NULL)
		s_trophyMgr->EnqueueFriendNpId(npId);
}

/* 0x8102a810 */
void RegisterFriendTrophyWidgetObserver(paf::ui::Widget *widget, const paf::rtc::Tick *updateTick,
					FriendTrophyNeedUpdateCb cb, void *userdata)
{
	if (s_trophyMgr != NULL)
		s_trophyMgr->RegisterFriendTimer(widget, updateTick, cb, userdata);
}

/* 0x8102a834 */
void UnregisterFriendTrophyWidgetObserver(paf::ui::Widget *widget)
{
	if (s_trophyMgr != NULL)
		s_trophyMgr->KillWidgetTimer(widget);
}

/* 0x8102a84a */
void GetMeTrophySummary(MeTrophySummary *outSummary, paf::rtc::Tick *outTick)
{
	if (s_trophyMgr != NULL)
		s_trophyMgr->GetMeSummary(outSummary, outTick);
}

/* 0x8102a862 */
void RegisterMeTrophyWidgetObserver(paf::ui::Widget *widget, const SceNpId *npId,
				    const paf::rtc::Tick *tick, MeTrophyObserverCb cb,
				    void *userdata)
{
	if (s_trophyMgr != NULL)
		s_trophyMgr->RegisterMeObserver(widget, npId, tick, cb, userdata);
}

/* 0x8102a88c */
void UnregisterMeTrophyWidgetObserver(paf::ui::Widget *widget)
{
	if (s_trophyMgr != NULL)
		s_trophyMgr->UnregisterMeObserver(widget);
}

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

/* 0x8102acf4 */
SceInt32 OpenFriendsStorageDb(const char *dbPath)
{
	paf::string pathStr(dbPath);
	return SceFriendStorage::Open(pathStr, &s_friendsDbConn, 0, 30000);
}

/* 0x8102ad66 */
SceInt32 CloseFriendsStorageDb()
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
SceInt32 InitFriendsSystem()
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
SceInt32 TermFriendsSystem()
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

} /* namespace fl_dlg */
