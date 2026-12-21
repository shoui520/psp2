/*
 * BBMC request/response synchronizer and subscriber event-flag worker thread
 * for telephony_plugin (3.650.011-CEX: 0x813D64C8..0x813D6B1F).
 */

#include <kernel/threadmgr.h>
#include <scetypes.h>

namespace telephony {
void *telMalloc(SceSize size);
void telFree(void *ptr);
}
#define PAF_NODE_ALLOC(size)		telephony::telMalloc(size)
#define PAF_NODE_FREE(ptr)		telephony::telFree(ptr)
#define PAF_NODE_REPORT_FAILURE()

#include <common/string_util.h>

#include "tel_bbmc_adapter.h"

namespace telephony {

namespace {

static const int kTelErrNotSupported = (int)0x80102802u;
static const int kTelErrBbmcDriver = (int)0x80102823u;
static const SceInt32 kKernelErrWaitTimeout = (SceInt32)0x80028005u;

} /* anonymous namespace */

/* -------------------------------------------------------------------------
 * TelBbmcNotifyQueue (0x81452FF8..0x81453295)
 * ------------------------------------------------------------------------- */

TelBbmcNotifyQueue::TelBbmcNotifyQueue(const char *name, SceSize maxCount)
	: m_maxCount(maxCount),
	  m_active(false),
	  m_mutex(name, 0),
	  m_notFullCond(m_mutex, paf::common::FormatString("%sFull", name).c_str(), 0),
	  m_notEmptyCond(m_mutex, paf::common::FormatString("%sEmpty", name).c_str(), 0)
{
	if (m_items.capacity() < m_maxCount)
		m_items.reserve(m_maxCount);
}

void TelBbmcNotifyQueue::Deactivate()
{
	m_mutex.Lock();
	m_active = false;
	m_items.clear();
	m_notFullCond.Notify();
	m_notEmptyCond.Notify();
	m_mutex.Unlock();
}

TelephonyResult TelBbmcNotifyQueue::Push(const TelBbmcNotifyItem &item)
{
	TelephonyResult res;
	m_mutex.Lock();
	while (m_items.size() == m_maxCount && m_active)
		m_notFullCond.Wait(0);
	if (!m_active) {
		res = TelephonyResult(kTelErrNotSupported);
		m_mutex.Unlock();
		return res;
	}
	m_items.push_back(item);
	m_notEmptyCond.Notify();
	m_mutex.Unlock();
	return res;
}

bool TelBbmcNotifyQueue::Pop(TelBbmcNotifyItem *outItem)
{
	m_mutex.Lock();
	if (m_items.empty()) {
		m_mutex.Unlock();
		return false;
	}
	*outItem = m_items[0];
	paf::vector<TelBbmcNotifyItem>::iterator first = m_items.begin();
	paf::vector<TelBbmcNotifyItem>::iterator next = first;
	++next;
	m_items.erase(first, next);
	m_notFullCond.Notify();
	m_mutex.Unlock();
	return true;
}

/* -------------------------------------------------------------------------
 * TelBbmcLoopbackQueue
 * ------------------------------------------------------------------------- */

TelBbmcLoopbackQueue::TelBbmcLoopbackQueue(const char *name, SceSize maxCount)
	: m_maxCount(maxCount),
	  m_active(false),
	  m_mutex(name, 0),
	  m_notFullCond(m_mutex, paf::common::FormatString("%sFull", name).c_str(), 0),
	  m_notEmptyCond(m_mutex, paf::common::FormatString("%sEmpty", name).c_str(), 0)
{
	if (m_items.capacity() < m_maxCount)
		m_items.reserve(m_maxCount);
}

void TelBbmcLoopbackQueue::Deactivate()
{
	m_mutex.Lock();
	m_active = false;
	m_items.clear();
	m_notFullCond.Notify();
	m_notEmptyCond.Notify();
	m_mutex.Unlock();
}

TelephonyResult TelBbmcLoopbackQueue::Push(const TelBbmcNotifyItem &item)
{
	TelephonyResult res;
	m_mutex.Lock();
	while (m_items.size() == m_maxCount && m_active)
		m_notFullCond.Wait(0);
	if (!m_active) {
		res = TelephonyResult(kTelErrNotSupported);
		m_mutex.Unlock();
		return res;
	}
	TelBbmcLoopbackItem lbItem;
	lbItem.eventId = item.eventId;
	lbItem.eventArg = item.eventArg;
	m_items.push_back(lbItem);
	m_notEmptyCond.Notify();
	m_mutex.Unlock();
	return res;
}

bool TelBbmcLoopbackQueue::Pop(TelBbmcNotifyItem *outItem)
{
	m_mutex.Lock();
	if (m_items.empty()) {
		m_mutex.Unlock();
		return false;
	}
	TelBbmcLoopbackItem lbItem = m_items[0];
	outItem->eventId = lbItem.eventId;
	outItem->eventArg = lbItem.eventArg;
	paf::vector<TelBbmcLoopbackItem>::iterator first = m_items.begin();
	paf::vector<TelBbmcLoopbackItem>::iterator next = first;
	++next;
	m_items.erase(first, next);
	m_notFullCond.Notify();
	m_mutex.Unlock();
	return true;
}

/* -------------------------------------------------------------------------
 * TelBbmcSync (0x813D6A74..0x813D6B1F)
 * ------------------------------------------------------------------------- */

TelBbmcSync::TelBbmcSync()
	: m_mutex("SceTelBbmcSync", 0),
	  m_cond(m_mutex, "SceTelBbmcSync", 0),
	  m_activeCount(0),
	  m_waitMask(0),
	  m_matchedMask(0),
	  m_lastEventMask(0),
	  m_lastStatus(0)
{
}

TelBbmcSync::~TelBbmcSync()
{
}

void TelBbmcSync::BeginWait(SceUInt32 waitMask)
{
	m_waitMask = waitMask;
	m_lastStatus = 0;
}

bool TelBbmcSync::Wait(int timeoutUsec)
{
	bool timedOut = m_cond.Wait(timeoutUsec / 1000);
	m_waitMask = 0;
	return timedOut;
}

void TelBbmcSync::Signal(SceUInt32 eventMask, int status)
{
	m_mutex.Lock();
	SceUInt32 matched = m_waitMask & eventMask;
	m_lastEventMask = eventMask;
	if (matched == 0) {
		m_mutex.Unlock();
		return;
	}
	m_matchedMask = matched;
	if (status != 0)
		m_lastStatus = status;
	m_mutex.Unlock();
	m_cond.NotifyAll();
}

/* -------------------------------------------------------------------------
 * TelBbmcSubscriberThread (0x813D64C8..0x813D6A73)
 * ------------------------------------------------------------------------- */

TelBbmcSubscriberThread::TelBbmcSubscriberThread(const char *name, int priority,
						 SceSize stackSize)
	: TelThread(name, priority, stackSize),
	  m_startSema(NULL),
	  m_eventFlag(-1),
	  m_timerCallback(-1),
	  m_retryTimer(-1)
{
}

TelBbmcSubscriberThread::~TelBbmcSubscriberThread()
{
}

TelephonyResult TelBbmcSubscriberThread::StartSubscriber(TelBbmcAdapter *adapter)
{
	m_startSema = new (telGetAllocator()) paf::thread::Semaphore(
		"SceTelBbmcSubscriberSema", 0, 1, 0);
	if (m_startSema == NULL)
		return TelephonyResult(kTelErrBbmcDriver);

	TelephonyResult res = TelThread::StartThread(adapter);
	if (res.GetCode() == 0) {
		m_startSema->Acquire();
		if (IsThreadCanceled())
			res = TelephonyResult(kTelErrBbmcDriver);
		if (m_eventFlag < 0)
			res = TelephonyResult(kTelErrBbmcDriver);
	}

	delete m_startSema;
	m_startSema = NULL;
	return res;
}

TelephonyResult TelBbmcSubscriberThread::StopThread()
{
	TelThread::StopThread();
	if (m_eventFlag >= 0)
		sceKernelSetEventFlag(m_eventFlag, 0x20000000u);
	TelThread::JoinThread();
	return TelephonyResult();
}

void TelBbmcSubscriberThread::AddHandler(TelBbmcHandler *handler)
{
	m_handlers.push_back(handler);
}

void TelBbmcSubscriberThread::DispatchHandlers(SceUInt32 evfBits)
{
	SceUInt32 broadcastFlags = 0;

	for (paf::vector<TelBbmcHandler *>::iterator it = m_handlers.begin();
	     it != m_handlers.end(); ++it) {
		(*it)->HandleEvfWake(evfBits);
		if ((*it)->CanProcessTimerRetry()) {
			if ((*it)->GetPendingRetryTasks() != 0)
				StartRetryTimer();
		} else {
			StopRetryTimer();
		}
		broadcastFlags |= (*it)->TakeBroadcastFlags();
	}

	if (broadcastFlags != 0) {
		for (paf::vector<TelBbmcHandler *>::iterator it = m_handlers.begin();
		     it != m_handlers.end(); ++it) {
			(*it)->DispatchBroadcast(broadcastFlags);
		}
	}
}

TelephonyResult TelBbmcSubscriberThread::SubscribeAll()
{
	TelephonyResult res;
	for (paf::vector<TelBbmcHandler *>::iterator it = m_handlers.begin();
	     it != m_handlers.end(); ++it) {
		res = (*it)->Subscribe(m_eventFlag);
		if (res.GetCode() != 0) {
			for (paf::vector<TelBbmcHandler *>::iterator uit = m_handlers.begin();
			     uit != it; ++uit) {
				(*uit)->Unsubscribe();
			}
			break;
		}
	}
	return res;
}

int TelBbmcSubscriberThread::Run(void *userArg)
{
	TelBbmcAdapter *adapter = static_cast<TelBbmcAdapter *>(userArg);

	m_eventFlag = sceKernelCreateEventFlag("SceTelBbmcSubscriberEvf", 0x1000, 0, NULL);
	if (m_eventFlag < 0) {
		m_startSema->Release();
		return m_eventFlag;
	}

	m_timerCallback = sceKernelCreateCallback(
		"SceTelBbmcTimerCb", 0, TimerCallback, this);
	if (m_timerCallback < 0) {
		sceKernelDeleteEventFlag(m_eventFlag);
		m_eventFlag = -1;
		m_startSema->Release();
		return m_timerCallback;
	}

	TelephonyResult subRes = SubscribeAll();
	if (subRes.GetCode() != 0)
		StopThread();
	m_startSema->Release();

	int watchdog = 6;
	while (!IsThreadCanceled()) {
		SceUInt32 outBits = 0;
		SceUInt32 timeout = 5000000;
		SceInt32 waitRes = sceKernelWaitEventFlagCB(
			m_eventFlag, 0xFFFFFFFFu, 3u, &outBits, &timeout);
		if (waitRes == kKernelErrWaitTimeout) {
			outBits |= 0x80000000u;
			if (--watchdog <= 0)
				watchdog = 6;
		}
		if (outBits != 0)
			DispatchHandlers(outBits);

		for (paf::vector<TelBbmcHandler *>::iterator it = m_handlers.begin();
		     it != m_handlers.end(); ++it) {
			TelBbmcNotifyItem item;
			while ((*it)->PopNotify(&item).GetCode() == 0) {
				if (adapter != NULL)
					adapter->HandleHandlerEvent(item.eventId, item.eventArg);
			}
		}
	}

	StopRetryTimer();
	for (paf::vector<TelBbmcHandler *>::iterator it = m_handlers.begin();
	     it != m_handlers.end(); ++it) {
		(*it)->Unsubscribe();
	}

	sceKernelDeleteCallback(m_timerCallback);
	SceUID evf = m_eventFlag;
	m_eventFlag = -1;
	sceKernelDeleteEventFlag(evf);
	return 0;
}

bool TelBbmcSubscriberThread::StartRetryTimer()
{
	if (m_retryTimer < 0) {
		SceUID timerId = sceKernelCreateTimer("SceTelBbmcTimer", 0, 0);
		if (timerId >= 0) {
			if (sceKernelRegisterCallbackToEvent(timerId, m_timerCallback) >= 0) {
				SceKernelSysClock interval;
				interval.quad = 100000;
				if (sceKernelSetTimerEvent(timerId, 1, &interval, 0) >= 0 &&
				    sceKernelStartTimer(timerId) >= 0) {
					m_retryTimer = timerId;
					return true;
				}
			}
			sceKernelDeleteTimer(timerId);
		}
	}
	return false;
}

void TelBbmcSubscriberThread::StopRetryTimer()
{
	if (m_retryTimer >= 0) {
		sceKernelDeleteTimer(m_retryTimer);
		m_retryTimer = -1;
	}
}

int TelBbmcSubscriberThread::TimerCallback(int notifyId, int notifyCount,
					   int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	TelBbmcSubscriberThread *self = static_cast<TelBbmcSubscriberThread *>(common);
	if (self != NULL) {
		self->StopRetryTimer();
		if (self->m_eventFlag >= 0)
			sceKernelSetEventFlag(self->m_eventFlag, 0x40000000u);
	}
	return 0;
}

} /* namespace telephony */
