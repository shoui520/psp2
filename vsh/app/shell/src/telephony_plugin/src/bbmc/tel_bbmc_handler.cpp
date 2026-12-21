/*
 * Base BBMC feature handler and shared power/suspend status singleton for
 * telephony_plugin (3.650.011-CEX: 0x813D2E10..0x813D355B).
 */

#include <kernel/threadmgr.h>
#include <scetypes.h>
#include <string.h>

#include "tel_bbmc_adapter.h"

extern "C" {
int sceBbmcSubscribeFeatureId(SceUInt32 featureId, SceUInt32 eventMask, SceUID cbId);
int sceBbmcUnsubscribeFeature(int subId);
int sceBbmcClearEvent(int subId, SceUInt32 eventMask);
int sceBbmcResumeSubscriberCallback(int subId);
}

namespace telephony {

TelBbmcSharedStatus *g_telBbmcSharedStatus = NULL;
int g_telBbmcSharedStatusRefCount = 0;

namespace {

static const int kTelErrNotFound = (int)0x80102803u;
static const int kTelErrIoFailed = (int)0x80102806u;
static const int kTelErrModemBusy = (int)0x80102821u;
static const int kTelErrBbmcDriver = (int)0x80102823u;
static const int kTelErrPowerOff = (int)0x80102829u;
static const int kTelErrPowerFailure = (int)0x8010282Au;

static const int kCtzTable[8] = { 7, 0, 5, 1, 6, 4, 3, 2 };

static int countTrailingZeros(SceUInt32 value)
{
	int shift = 0;
	while (value != 0) {
		SceUInt32 low = value & 0xFFu;
		if (low != 0)
			return kCtzTable[(SceUInt8)(58u * low) >> 5] + shift;
		value >>= 8;
		shift += 8;
	}
	return -1;
}

} /* anonymous namespace */

/* -------------------------------------------------------------------------
 * TelBbmcSharedStatus (0x813D3408..0x813D355B)
 * ------------------------------------------------------------------------- */

__attribute__((noinline)) TelBbmcSharedStatus::TelBbmcSharedStatus()
	: m_mutex("SceTelBbmcSharedData", 0),
	  m_powerStatus(TEL_BBMC_POWER_OFF)
{
	m_flags[0] = false;
	m_flags[1] = false;
	m_flags[2] = false;
}

TelBbmcSharedStatus::~TelBbmcSharedStatus()
{
}

TelBbmcSharedStatus *TelBbmcSharedStatus::Acquire()
{
	if (g_telBbmcSharedStatusRefCount == 0 && g_telBbmcSharedStatus == NULL) {
		g_telBbmcSharedStatus = new (telGetAllocator()) TelBbmcSharedStatus();
	}
	++g_telBbmcSharedStatusRefCount;
	return g_telBbmcSharedStatus;
}

TelephonyResult TelBbmcSharedStatus::CheckReady() const
{
	if (m_powerStatus <= 1) {
		if (m_powerStatus > 0)
			return TelephonyResult(kTelErrPowerOff);
	} else if (m_powerStatus <= 2) {
		return TelephonyResult(kTelErrModemBusy);
	} else if (m_powerStatus <= 3) {
		return TelephonyResult(kTelErrPowerFailure);
	}
	return TelephonyResult();
}

void TelBbmcSharedStatus::SetPowerStatus(int status)
{
	m_mutex.Lock();
	m_powerStatus = status;
	m_mutex.Unlock();
}

bool TelBbmcSharedStatus::LatchSmsDuringSuspend()
{
	m_mutex.Lock();
	bool latched = m_flags[TEL_BBMC_FLAG_SMS_PENDING_SUSPEND];
	if (m_flags[TEL_BBMC_FLAG_SUSPENDING]) {
		latched = true;
		m_flags[TEL_BBMC_FLAG_SMS_PENDING_SUSPEND] = true;
	}
	m_mutex.Unlock();
	return latched;
}

void TelBbmcSharedStatus::SetFlag(int flagIndex, bool value)
{
	m_mutex.Lock();
	m_flags[flagIndex] = value;
	m_mutex.Unlock();
}

bool TelBbmcSharedStatus::GetFlag(int flagIndex)
{
	m_mutex.Lock();
	bool value = m_flags[flagIndex];
	m_mutex.Unlock();
	return value;
}

/* -------------------------------------------------------------------------
 * TelBbmcHandler (0x813D2E10..0x813D3407)
 * ------------------------------------------------------------------------- */

TelBbmcHandler::TelBbmcHandler(TelBbmcSharedData *sharedData)
	: m_taskMutex("SceTelBbmcHandler", 0),
	  m_subscriberEvf(-1),
	  m_pendingTasks(0),
	  m_broadcastFlags(0),
	  m_syncTimedOut(false),
	  m_subscriberId(-1),
	  m_callbackId(-1),
	  m_notifyQueue("SceTelBbmcNotifyQ", 64),
	  m_maxRetries(10),
	  m_remainingRetries(0),
	  m_retryDelayMs(20),
	  m_clearedEvents(0),
	  m_sharedData(sharedData)
{
	if (g_telBbmcSharedStatusRefCount == 0 && g_telBbmcSharedStatus == NULL) {
		g_telBbmcSharedStatus = new (telGetAllocator()) TelBbmcSharedStatus();
	}
	++g_telBbmcSharedStatusRefCount;

	m_notifyQueue.Activate();
	sce_paf_memset(m_taskRetryCounters, 0, sizeof(m_taskRetryCounters));
}

TelBbmcHandler::~TelBbmcHandler()
{
	--g_telBbmcSharedStatusRefCount;
	m_notifyQueue.Deactivate();
	if (g_telBbmcSharedStatusRefCount == 0 && g_telBbmcSharedStatus != NULL) {
		delete g_telBbmcSharedStatus;
		g_telBbmcSharedStatus = NULL;
	}
}

TelephonyResult TelBbmcHandler::Subscribe(SceUID subscriberEvf)
{
	m_subscriberEvf = subscriberEvf;
	m_callbackId = sceKernelCreateCallback(
		"SceTelBbmcHandlerCb", 0, CallbackEntry, this);
	if (m_callbackId < 0)
		return TelephonyResult(kTelErrIoFailed);

	int subId = sceBbmcSubscribeFeatureId(GetFeatureId(), GetEventMask(), m_callbackId);
	if (subId < 0) {
		Unsubscribe();
		return TelephonyResult(kTelErrIoFailed);
	}
	m_subscriberId = subId;
	return TelephonyResult();
}

TelephonyResult TelBbmcHandler::Unsubscribe()
{
	if (m_subscriberId >= 0) {
		sceBbmcUnsubscribeFeature(m_subscriberId);
		m_subscriberId = -1;
	}
	if (m_callbackId >= 0) {
		sceKernelDeleteCallback(m_callbackId);
		m_callbackId = -1;
	}
	return TelephonyResult();
}

TelephonyResult TelBbmcHandler::PopNotify(TelBbmcNotifyItem *outItem)
{
	if (!m_notifyQueue.Pop(outItem))
		return TelephonyResult(kTelErrNotFound);
	return TelephonyResult();
}

void TelBbmcHandler::HandleEvfWake(SceUInt32 evfBits)
{
	if (((GetSubscriberEvfBit() | 0xC0000000u) & evfBits) == 0)
		return;

	m_taskMutex.Lock();
	SceUInt32 tasks = m_pendingTasks;
	m_pendingTasks = 0;
	m_taskMutex.Unlock();

	if ((evfBits & 0x80000000u) != 0)
		tasks |= 0x20000000u;

	if ((evfBits & 0x40000000u) != 0 && CanProcessTimerRetry()) {
		tasks |= m_retryTasks;
		m_retryTasks = 0;
	}

	ProcessTasks(tasks);
}

void TelBbmcHandler::DispatchBroadcast(SceUInt32 flags)
{
	if (flags != 0)
		OnBroadcastFlags(flags);
}

bool TelBbmcHandler::ShouldRetryResult(const TelephonyResult &res)
{
	return res.GetCode() == kTelErrBbmcDriver;
}

void TelBbmcHandler::ResetClearedEvents()
{
	m_clearedEvents = 0;
}

SceUInt32 TelBbmcHandler::GetClearedEvents()
{
	return m_clearedEvents;
}

TelephonyResult TelBbmcHandler::PushNotify(int eventId, int eventArg)
{
	TelBbmcNotifyItem item;
	item.eventId = eventId;
	item.eventArg = eventArg;
	return m_notifyQueue.Push(item);
}

int TelBbmcHandler::PostTask(SceUInt32 taskBit)
{
	m_taskMutex.Lock();
	m_pendingTasks |= taskBit;
	int ret = sceKernelSetEventFlag(m_subscriberEvf, GetSubscriberEvfBit());
	m_taskMutex.Unlock();
	return ret;
}

void TelBbmcHandler::SignalSyncError(SceUInt32 eventMask, int status)
{
	m_sync.Signal(eventMask, status);
}

void TelBbmcHandler::ClearAndSignalEvent(SceUInt32 eventMask)
{
	if (eventMask != 0) {
		sceBbmcClearEvent(m_subscriberId, eventMask);
		m_clearedEvents |= eventMask;
	}
	m_sync.Signal(eventMask, 0);
}

void TelBbmcHandler::BeginSyncWait(SceUInt32 waitMask)
{
	m_sync.BeginWait(waitMask);
}

SceUInt32 TelBbmcHandler::WaitSync(SceUInt32 *outLastEvent, int *outStatus, int timeoutUsec)
{
	m_syncTimedOut = false;
	bool timedOut = m_sync.Wait(timeoutUsec);
	if (timedOut)
		m_syncTimedOut = true;
	*outLastEvent = m_sync.GetLastEventMask();
	*outStatus = m_sync.GetLastStatus();
	return m_sync.GetMatchedMask();
}

void TelBbmcHandler::SetMaxRetries(int count)
{
	m_maxRetries = count;
}

void TelBbmcHandler::ResetRetryCount(int count)
{
	if (count < 0)
		count = m_maxRetries;
	m_remainingRetries = count;
}

void TelBbmcHandler::SetRetryDelayMs(int delayMs)
{
	m_retryDelayMs = delayMs;
}

bool TelBbmcHandler::ConsumeRetryAndDelay(const TelephonyResult &res)
{
	if (m_remainingRetries <= 0)
		return false;

	if (!ShouldRetryResult(res)) {
		m_remainingRetries = 0;
		return false;
	}

	if (g_telBbmcSharedStatus->GetFlag(TEL_BBMC_FLAG_SUSPENDING)) {
		while (g_telBbmcSharedStatus->GetFlag(TEL_BBMC_FLAG_SUSPENDING))
			sceKernelDelayThread((SceUInt32)(1000 * m_retryDelayMs));
		return true;
	}

	--m_remainingRetries;
	sceKernelDelayThread((SceUInt32)(1000 * m_retryDelayMs));
	return true;
}

void TelBbmcHandler::SetTaskRetryBudget(SceUInt32 taskBit, int retries)
{
	int index = countTrailingZeros(taskBit);
	if (retries < 0)
		retries = m_maxRetries;
	m_taskRetryCounters[index][0] = (SceInt8)retries;
	m_taskRetryCounters[index][1] = 0;
}

bool TelBbmcHandler::ScheduleTaskRetry(SceUInt32 taskBit)
{
	int index = countTrailingZeros(taskBit);
	if (m_taskRetryCounters[index][0] <= 0)
		return false;
	m_retryTasks |= taskBit;
	--m_taskRetryCounters[index][0];
	return true;
}

int TelBbmcHandler::CallbackEntry(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	TelBbmcHandler *self = static_cast<TelBbmcHandler *>(common);
	if (self == NULL)
		return 0;

	int resumeRet = 0;
	SceUInt32 taskBits = 0;
	int cbRet = self->HandleCallbackEvent(notifyCount, (SceUInt32)notifyArg, &taskBits);
	taskBits |= 0x40000000u;

	self->m_taskMutex.Lock();
	self->m_pendingTasks |= taskBits;
	sceKernelSetEventFlag(self->m_subscriberEvf, self->GetSubscriberEvfBit());
	self->m_taskMutex.Unlock();

	if (self->m_callbackId >= 0)
		resumeRet = sceBbmcResumeSubscriberCallback(self->m_subscriberId);

	return (cbRet != 0) ? cbRet : resumeRet;
}

} /* namespace telephony */
