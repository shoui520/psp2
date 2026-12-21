/*
 * BBMC packet data, bearer tech, call-end reason, and control-flag handler
 * for telephony_plugin (3.650.011-CEX: 0x813D355C..0x813D3E3F).
 */

#include <scetypes.h>
#include <string.h>

#include "tel_bbmc_adapter.h"

namespace telephony {

namespace {

static const int kTelErrBbmcDriver = (int)0x80102823u;
static const int kTelErrTimeout = (int)0x8010282Eu;
static const int kTelErrCallEnded = (int)0x8010283Bu;
static const int kTelErrPdpNotActive = (int)0x8010283Cu;
static const int kTelErrPdpBusy = (int)0x8010283Du;

static const int kBbmcErrPdpNotActive = (int)0x80330507u;
static const int kBbmcErrPdpBusy = (int)0x80330508u;

} /* anonymous namespace */

TelBbmcPacketHandler::TelBbmcPacketHandler(TelBbmcSharedData *sharedData)
	: TelBbmcHandler(sharedData),
	  m_stateMutex("SceTelBbmcPacketHandler", 0),
	  m_controlFlags(0),
	  m_controlSetCount(0),
	  m_controlEventCount(0)
{
	sce_paf_memset(&m_callEndReason, 0, sizeof(m_callEndReason));
	sce_paf_memset(&m_bearerTech, 0, sizeof(m_bearerTech));
	Register(3);
}

TelBbmcPacketHandler::~TelBbmcPacketHandler()
{
	Unregister();
}

TelephonyResult TelBbmcPacketHandler::SetPacketControlBit(bool enable)
{
	TelephonyResult res;
	m_sync.Lock();
	m_sync.IncrementActiveCount();
	BeginSyncWait(4u);
	int ret = PostTask(enable ? 0x10u : 0x80u);
	if (ret < 0) {
		res.SetCode(kTelErrBbmcDriver);
	} else {
		SceUInt32 lastEvent = 0;
		int status = 0;
		WaitSync(&lastEvent, &status, 30000000);
		if (status < 0)
			res.SetCode(kTelErrBbmcDriver);
		else if (m_syncTimedOut)
			res.SetCode(kTelErrTimeout);
	}
	m_sync.DecrementActiveCount();
	m_sync.Unlock();
	return res;
}

TelephonyResult TelBbmcPacketHandler::SetRoamingControlBit(bool enable)
{
	TelephonyResult res;
	m_sync.Lock();
	m_sync.IncrementActiveCount();
	BeginSyncWait(4u);
	int ret = PostTask(enable ? 0x20u : 0x100u);
	if (ret < 0) {
		res.SetCode(kTelErrBbmcDriver);
	} else {
		SceUInt32 lastEvent = 0;
		int status = 0;
		WaitSync(&lastEvent, &status, 30000000);
		if (status < 0)
			res.SetCode(kTelErrBbmcDriver);
		else if (m_syncTimedOut)
			res.SetCode(kTelErrTimeout);
	}
	m_sync.DecrementActiveCount();
	m_sync.Unlock();
	return res;
}

TelephonyResult TelBbmcPacketHandler::SetSuspendControlBit(bool enable)
{
	TelephonyResult res;
	m_sync.Lock();
	m_sync.IncrementActiveCount();
	BeginSyncWait(4u);
	int ret = PostTask(enable ? 0x40u : 0x200u);
	if (ret < 0) {
		res.SetCode(kTelErrBbmcDriver);
	} else {
		SceUInt32 lastEvent = 0;
		int status = 0;
		WaitSync(&lastEvent, &status, 30000000);
		if (status < 0)
			res.SetCode(kTelErrBbmcDriver);
		else if (m_syncTimedOut)
			res.SetCode(kTelErrTimeout);
	}
	m_sync.DecrementActiveCount();
	m_sync.Unlock();
	return res;
}

TelephonyResult TelBbmcPacketHandler::GetLastCallEndReason(SceBbmcCallEndReason *outReason)
{
	m_stateMutex.Lock();
	sce_paf_memcpy(outReason, &m_callEndReason, sizeof(*outReason));
	m_stateMutex.Unlock();
	return TelephonyResult();
}

TelephonyResult TelBbmcPacketHandler::GetCurrentBearerTech(SceBbmcBearerTech *outBearer)
{
	m_stateMutex.Lock();
	sce_paf_memcpy(outBearer, &m_bearerTech, sizeof(*outBearer));
	m_stateMutex.Unlock();
	return TelephonyResult();
}

TelephonyResult TelBbmcPacketHandler::ReleasePdpContext()
{
	TelephonyResult result;
	int ret = sceBbmcPacketReleasePDPContext(m_subscriberId);
	LogResult(5, ret);
	switch (ret) {
	case 0:
		break;
	case kBbmcErrPdpNotActive:
		result.SetCode(kTelErrPdpNotActive);
		break;
	case kBbmcErrPdpBusy:
		result.SetCode(kTelErrPdpBusy);
		break;
	default:
		result.SetCode(kTelErrBbmcDriver);
		break;
	}
	return result;
}

bool TelBbmcPacketHandler::IsPacketCallActive() const
{
	return TelBbmcSharedStatus::GetInstance()->GetFlag(TEL_BBMC_FLAG_PACKET_ACTIVE);
}

SceUInt32 TelBbmcPacketHandler::GetControlFlagValue()
{
	m_stateMutex.Lock();
	SceUInt32 flags = m_controlFlags;
	m_stateMutex.Unlock();
	return flags;
}

int TelBbmcPacketHandler::GetControlSetCount()
{
	m_stateMutex.Lock();
	int count = m_controlSetCount;
	m_stateMutex.Unlock();
	return count;
}

int TelBbmcPacketHandler::GetControlEventCount()
{
	m_stateMutex.Lock();
	int count = m_controlEventCount;
	m_stateMutex.Unlock();
	return count;
}

bool TelBbmcPacketHandler::CanProcessTimerRetry()
{
	return !TelBbmcSharedStatus::GetInstance()->GetFlag(TEL_BBMC_FLAG_SUSPENDING);
}

SceUInt32 TelBbmcPacketHandler::GetFeatureId()
{
	return 5u;
}

SceUInt32 TelBbmcPacketHandler::GetEventMask()
{
	return 0x3Fu;
}

SceUInt32 TelBbmcPacketHandler::GetSubscriberEvfBit()
{
	return 1u << GetFeatureId();
}

void TelBbmcPacketHandler::ProcessTasks(SceUInt32 taskBits)
{
	if ((taskBits & 4u) != 0) {
		TelBbmcSharedStatus::GetInstance()->SetFlag(TEL_BBMC_FLAG_PACKET_ACTIVE, true);
		taskBits |= 2u;
	}

	if ((taskBits & 1u) != 0) {
		TelBbmcSharedStatus::GetInstance()->SetFlag(TEL_BBMC_FLAG_PACKET_ACTIVE, false);
		taskBits |= 2u;
		m_stateMutex.Lock();
		int ret = sceBbmcPacketGetLastCallEndReason(m_subscriberId, &m_callEndReason);
		LogResult(0, ret);
		if (ret >= 0)
			PushNotify(1076, 0);
		m_stateMutex.Unlock();
	}

	if ((taskBits & 2u) != 0) {
		m_stateMutex.Lock();
		int ret = sceBbmcPacketGetCurrentBearerTech(m_subscriberId, &m_bearerTech);
		LogResult(1, ret);
		if (ret >= 0)
			PushNotify(1077, 0);
		m_stateMutex.Unlock();
	}

	if ((taskBits & 0x70u) != 0) {
		SceUInt32 flags = 0;
		if ((taskBits & 0x10u) != 0)
			flags |= 1u;
		if ((taskBits & 0x20u) != 0)
			flags |= 2u;
		if ((taskBits & 0x40u) != 0)
			flags |= 4u;
		int ret = sceBbmcPacketIfSetControlFlag(m_subscriberId, flags);
		LogResult(2, ret);
		if (ret != 0) {
			SignalSyncError(4u, ret);
		} else {
			m_stateMutex.Lock();
			++m_controlSetCount;
			m_stateMutex.Unlock();
		}
	}

	if ((taskBits & 0x380u) != 0) {
		SceUInt32 flags = 0;
		if ((taskBits & 0x80u) != 0)
			flags |= 1u;
		if ((taskBits & 0x100u) != 0)
			flags |= 2u;
		if ((taskBits & 0x200u) != 0)
			flags |= 4u;
		int ret = sceBbmcPacketIfClearControlFlag(m_subscriberId, flags);
		LogResult(3, ret);
		if (ret != 0) {
			SignalSyncError(4u, ret);
		} else {
			m_stateMutex.Lock();
			++m_controlSetCount;
			m_stateMutex.Unlock();
		}
	}

	if ((taskBits & 8u) != 0) {
		m_stateMutex.Lock();
		int ret = sceBbmcPacketIfGetControlFlag(m_subscriberId, &m_controlFlags);
		LogResult(4, ret);
		m_stateMutex.Unlock();
	}
}

void TelBbmcPacketHandler::OnBroadcastFlags(SceUInt32 flags)
{
	(void)flags;
}

int TelBbmcPacketHandler::HandleCallbackEvent(int notifyCount, SceUInt32 eventBits,
					      SceUInt32 *outTaskBits)
{
	(void)notifyCount;
	LogEventMask(eventBits);

	SceUInt32 handled = 0;
	if ((eventBits & 1u) != 0) {
		handled |= 1u;
		*outTaskBits |= 4u;
	}
	if ((eventBits & 2u) != 0) {
		handled |= 2u;
		*outTaskBits |= 1u;
	}
	if ((eventBits & 4u) != 0) {
		handled |= 4u;
		*outTaskBits |= 8u;
		m_stateMutex.Lock();
		++m_controlEventCount;
		m_stateMutex.Unlock();
	}
	if ((eventBits & 8u) != 0) {
		handled |= 8u;
		*outTaskBits |= 2u;
	}
	if ((eventBits & 0x10u) != 0) {
		handled |= 0x10u;
		PushNotify(1087, kTelErrCallEnded);
	}
	if ((eventBits & 0x20u) != 0) {
		handled |= 0x20u;
		PushNotify(1088, 0);
	}
	if (eventBits != handled)
		handled = eventBits;

	ClearAndSignalEvent(handled);
	return 0;
}

const char *TelBbmcPacketHandler::GetLogTagName(int tagId) const
{
	switch (tagId) {
	case 0:
		return "CER";
	case 1:
		return "BT";
	case 2:
		return "SCF";
	case 3:
		return "CCF";
	case 4:
		return "GCF";
	case 5:
		return "RPDPC";
	default:
		return "";
	}
}

} /* namespace telephony */
