/*
 * tel_timer_manager.cpp: TelTimerManager singleton backed by sceKernelCreateTimer
 * (3.650.011-CEX: 0x813E4576..0x813E4C2F; SceTelReg 0x810292C2..0x810299E0).
 */
#include <scetypes.h>

namespace telephony {
void *telMalloc(SceSize size);
void telFree(void *ptr);
}

/* the timer table's nodes come from the telephony heap, which reports no failure itself */
#define PAF_NODE_ALLOC(size)		telephony::telMalloc(size)
#define PAF_NODE_FREE(ptr)		telephony::telFree(ptr)
#define PAF_NODE_REPORT_FAILURE()

#include <stddef.h>
#include <common/main_thread_call_list.h>
#include <kernel/threadmgr.h>
#include "../tel_common.h"

extern "C" {
extern int sceKernelRegisterCallbackToEvent(SceUID eventId, SceUID callbackId);
extern int sceKernelCheckCallback(void);
}

namespace telephony {

namespace {

static TelTimerManager *g_timerManager = NULL;

#ifdef TEL_RESULT_OUT_OF_LINE
/* the event of a timer started without one of its own */
const int kTimeoutEvent = 0x702;
#endif

} /* namespace */

/* 0x813E4576 (SceTelReg 0x810292C2); Initialize calls it out of line */
__attribute__((noinline)) TelTimerManager::TelTimerManager()
	: m_callbackId(0), m_mutex("SceTelCmnTimerManager", 0)
{
}

TelTimerManager::~TelTimerManager()
{
}

/* 0x813E4C16 */
int TelTimerManager::TimerCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyCount;
	(void)notifyArg;
	(void)common;
	if (g_timerManager != NULL)
		g_timerManager->OnTimerFired((SceUID)notifyId);
	return 0;
}

/* 0x813E45B4 */
TelephonyResult TelTimerManager::Initialize()
{
	TelephonyResult ret;

	if (g_timerManager != NULL) {
		ret.SetCode(TEL_ERR_ALREADY_INIT);
	} else {
		TelTimerManager *manager = new (telGetAllocator()) TelTimerManager();

		g_timerManager = manager;
		if (manager == NULL) {
			ret.SetCode(TEL_ERR_NO_MEMORY);
		} else {
			{
				TelephonyResult result;

				manager->m_mutex.Lock();
				manager->m_callbackId = sceKernelCreateCallback("SceTelTimerCb", 0,
										TimerCallback, g_timerManager);
				paf::common::MainThreadCallList::Register(MainThreadPoll, g_timerManager);
				manager->m_mutex.Unlock();
				ret = result;
			}
			/* Sony's release trace still reads it: "TelTimerManager::Initialize ret=0x%x" */
			(void)ret.GetCode();
		}
	}
	return ret;
}

/* 0x813E4692 */
TelephonyResult TelTimerManager::CancelAllTimers()
{
	paf::thread::RMutexLock lock(&m_mutex);
	TelephonyResult ret;

	for (paf::map<SceUID, TelTimerEntry>::iterator it = m_timers.begin();
	     it != m_timers.end(); ++it)
		sceKernelDeleteTimer(it->first);
	m_timers.clear();
	return ret;
}

/* 0x813E4718 */
TelephonyResult TelTimerManager::Terminate()
{
	TelephonyResult ret;
	TelTimerManager *manager = g_timerManager;

	if (manager != NULL) {
		{
			TelephonyResult result;

			result = manager->CancelAllTimers();
			manager->m_mutex.Lock();
			sceKernelDeleteCallback(manager->m_callbackId);
			paf::common::MainThreadCallList::Unregister(MainThreadPoll, g_timerManager);
			manager->m_mutex.Unlock();
			ret = result;
		}
		delete g_timerManager;
		g_timerManager = NULL;
	}
	return ret;
}

/* 0x813E47DC */
TelTimerManager *TelTimerManager::GetInstance()
{
	return g_timerManager;
}

/* 0x813E47E8 */
TelephonyResult TelTimerManager::StartTimer(SceUInt32 msec, TelObserver *observer,
					    SceUID *outTimerId, const TelEventInfo &event)
{
	paf::thread::RMutexLock lock(&m_mutex);
	TelephonyResult ret;
	paf::string timerName = telFormatString("SceTelTimer%x", event.GetEventId());
	SceUID timerId = sceKernelCreateTimer(timerName.c_str(), 0, NULL);

	*outTimerId = timerId;
	if (timerId < 0) {
		ret.SetCode(timerId);
		return ret;
	}
	if (sceKernelRegisterCallbackToEvent(*outTimerId, m_callbackId) != 0) {
		ret.SetCode(*outTimerId);
		return ret;
	}

	SceKernelSysClock interval;

	interval.quad = msec * 1000;
	int err = sceKernelSetTimerEvent(*outTimerId, 1, &interval, 0);

	if (err != 0) {
		sceKernelDeleteTimer(*outTimerId);
		ret.SetCode(err);
		return ret;
	}
	err = sceKernelStartTimer(*outTimerId);
	if (err != 0) {
		sceKernelDeleteTimer(*outTimerId);
		ret.SetCode(err);
		return ret;
	}

	/* the observer gets a copy of the event whose argument is the timer */
	TelTimerEntry entry = {
		paf::common::static_pointer_cast<TelEventInfo>(event.Clone()), observer
	};

	entry.event->SetEventArg(*outTimerId);
	m_timers.insert(paf::map<SceUID, TelTimerEntry>::value_type(*outTimerId, entry));
	return ret;
}

#ifdef TEL_RESULT_OUT_OF_LINE
/* SceTelReg 0x8102981C */
TelephonyResult TelTimerManager::StartTimer(SceUInt32 msec, TelObserver *observer,
					    SceUID *outTimerId)
{
	return StartTimer(msec, observer, outTimerId, TelEventInfo(kTimeoutEvent, -1, -1));
}
#endif

/* 0x813E4AD2 */
TelephonyResult TelTimerManager::CancelTimer(SceUID timerId)
{
	paf::thread::RMutexLock lock(&m_mutex);
	TelephonyResult ret;

	if (m_timers.find(timerId) != m_timers.end()) {
		m_timers.erase(timerId);
		int err = sceKernelDeleteTimer(timerId);

		if (err != 0)
			ret.SetCode(err);
	}
	return ret;
}

/* 0x813E4B84 */
void TelTimerManager::OnTimerFired(SceUID timerId)
{
	m_mutex.Lock();
	paf::map<SceUID, TelTimerEntry>::iterator it = m_timers.find(timerId);

	if (it == m_timers.end()) {
		m_mutex.Unlock();
		return;
	}

	it->second.observer->OnNotify(*it->second.event);
	m_mutex.Unlock();
	CancelTimer(timerId);
}

} /* namespace telephony */
