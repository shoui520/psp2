/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * SceFriendTrophyManager, TrophyPollTimerListener & TrophyInfoJob (0x8102a7b0..0x8102a89e, 0x8102b348..0x8102c17c).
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

namespace fl_dlg {

namespace {

static const SceUInt64 kTrophyRefreshIntervalUs = 300000000ULL; /* 0x11E1A300 (5 min) */
static const SceInt32 kTrophyTimerEventId = 2;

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
			new TrophyInfoJob(ids, count));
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

} /* namespace fl_dlg */
