/*
 * BBMC SMS send, list, read, ack, and delete handler for telephony_plugin
 * (3.650.011-CEX: 0x813D5ADC..0x813D64C7).
 */

#include <scetypes.h>
#include <string.h>

#include "tel_bbmc_adapter.h"

namespace telephony {

namespace {

static const int kTelErrNotFound = (int)0x80102803u;
static const int kTelErrBbmcDriver = (int)0x80102823u;
static const int kTelErrSmsSend = (int)0x80102830u;
static const int kTelErrSmsList = (int)0x80102831u;
static const int kTelErrSmsRead = (int)0x80102832u;
static const int kTelErrSmsDelete = (int)0x80102833u;
static const int kTelErrSmsAck = (int)0x80102836u;

} /* anonymous namespace */

TelBbmcSmsHandler::TelBbmcSmsHandler(TelBbmcSharedData *sharedData)
	: TelBbmcHandler(sharedData),
	  m_stateMutex("SceTelBbmcSmsHandler", 0),
	  m_listCount(0)
{
	SetRetryDelayMs(100);
	SetMaxRetries(20);
	Register(4);
}

TelBbmcSmsHandler::~TelBbmcSmsHandler()
{
	Unregister();
}

TelephonyResult TelBbmcSmsHandler::SendSms(const TelSmsProtocolDataUnit &pdu)
{
	TelephonyResult res;
	ResetRetryCount(-1);

	do {
		m_sync.Lock();
		m_sync.IncrementActiveCount();

		m_sendLength = pdu.GetLength();
		sce_paf_memset(m_sendBuffer, 0, sizeof(m_sendBuffer));
		pdu.GetBytes(m_sendBuffer, sizeof(m_sendBuffer));

		res.SetCode(0);
		BeginSyncWait(0x28u);

		if (PostTask(1u) < 0) {
			res.SetCode(kTelErrBbmcDriver);
		} else {
			SceUInt32 lastEvent = 0;
			int status = 0;
			if ((WaitSync(&lastEvent, &status, 30000000) & 0x20u) != 0)
				res.SetCode(kTelErrSmsSend);
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();
	} while (ConsumeRetryAndDelay(res));

	return res;
}

TelephonyResult TelBbmcSmsHandler::AckSms(bool deleteMessage)
{
	TelephonyResult res;
	ResetRetryCount(-1);

	do {
		m_sync.Lock();
		m_sync.IncrementActiveCount();

		res.SetCode(0);
		int postRet;
		if (deleteMessage) {
			BeginSyncWait(0x110u);
			postRet = PostTask(0x10u);
		} else {
			BeginSyncWait(0xC0000000u);
			postRet = PostTask(8u);
		}

		if (postRet < 0) {
			res.SetCode(kTelErrBbmcDriver);
		} else {
			SceUInt32 lastEvent = 0;
			int status = 0;
			SceUInt32 matched = WaitSync(&lastEvent, &status, 30000000);
			if (deleteMessage) {
				if ((matched & 0x100u) != 0)
					res.SetCode(kTelErrSmsDelete);
			} else {
				if ((matched & 0x40000000u) != 0)
					res.SetCode(kTelErrSmsAck);
			}
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();
	} while (ConsumeRetryAndDelay(res));

	return res;
}

TelephonyResult TelBbmcSmsHandler::ReadSmsAtIndex()
{
	TelephonyResult res;
	bool started = false;
	ResetRetryCount(-1);

	do {
		m_sync.Lock();
		m_sync.IncrementActiveCount();
		res.SetCode(0);

		if (!started) {
			BeginSyncWait(0x84u);
			if (PostTask(4u) < 0) {
				res.SetCode(kTelErrBbmcDriver);
			} else {
				started = true;
				SceUInt32 lastEvent = 0;
				int status = 0;
				if ((WaitSync(&lastEvent, &status, 30000000) & 0x80u) != 0) {
					started = (status >= 0);
					res.SetCode(kTelErrSmsRead);
				}
			}
		}

		if (started) {
			m_stateMutex.Lock();
			sce_paf_memset(m_readBuffer, 0, sizeof(m_readBuffer));
			SceUInt32 param = 0;
			int ret = sceBbmcSMSReadDone(m_subscriberId, m_readBuffer, &param);
			m_readLength = ret;
			LogResult(3, ret);
			if (ret < 0)
				res.SetCode(kTelErrSmsRead);
			m_stateMutex.Unlock();
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();
	} while (ConsumeRetryAndDelay(res));

	return res;
}

TelephonyResult TelBbmcSmsHandler::FetchSmsList()
{
	TelephonyResult res;
	bool started = false;
	ResetRetryCount(-1);

	do {
		m_sync.Lock();
		m_sync.IncrementActiveCount();
		res.SetCode(0);

		if (!started) {
			BeginSyncWait(0x42u);
			if (PostTask(2u) < 0) {
				res.SetCode(kTelErrBbmcDriver);
			} else {
				started = true;
				SceUInt32 lastEvent = 0;
				int status = 0;
				if ((WaitSync(&lastEvent, &status, 30000000) & 0x40u) != 0) {
					started = (status >= 0);
					res.SetCode(kTelErrSmsList);
				}
			}
		}

		if (started) {
			m_stateMutex.Lock();
			int ret = sceBbmcSMSGetListDone(
				m_subscriberId, &m_listCount, &m_memoryIndex, 1);
			LogResult(1, ret);
			if (ret < 0)
				res.SetCode(kTelErrSmsList);
			m_stateMutex.Unlock();
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();
	} while (ConsumeRetryAndDelay(res));

	return res;
}

TelephonyResult TelBbmcSmsHandler::ReadNextSms(TelSmsProtocolDataUnit *outPdu,
					       SceUInt32 *outMemoryIndex)
{
	TelephonyResult res = FetchSmsList();
	if (res.GetCode() == 0) {
		if (m_listCount == 0) {
			res.SetCode(kTelErrNotFound);
		} else {
			*outMemoryIndex = m_memoryIndex;
			res = ReadSmsAtIndex();
			if (res.GetCode() == 0) {
				outPdu->SetBytes(m_readBuffer, (SceSize)m_readLength);
				res = AckSms(false);
			}
		}
	}
	return res;
}

TelephonyResult TelBbmcSmsHandler::DeleteSms(const SceUInt32 *memoryIndex)
{
	TelephonyResult res = FetchSmsList();
	if (res.GetCode() == 0) {
		if (m_listCount == 0) {
			res.SetCode(kTelErrNotFound);
		} else {
			m_memoryIndex = *memoryIndex;
			res = ReadSmsAtIndex();
			if (res.GetCode() == 0) {
				res = AckSms(true);
			}
		}
	}
	return res;
}

bool TelBbmcSmsHandler::CanProcessTimerRetry()
{
	return !TelBbmcSharedStatus::GetInstance()->GetFlag(TEL_BBMC_FLAG_SUSPENDING);
}

SceUInt32 TelBbmcSmsHandler::GetFeatureId()
{
	return 4u;
}

SceUInt32 TelBbmcSmsHandler::GetEventMask()
{
	return 0x1FFu;
}

SceUInt32 TelBbmcSmsHandler::GetSubscriberEvfBit()
{
	return 1u << GetFeatureId();
}

void TelBbmcSmsHandler::ProcessTasks(SceUInt32 taskBits)
{
	if ((taskBits & 1u) != 0) {
		int ret = sceBbmcSMSSend(m_subscriberId, m_sendBuffer, m_sendLength, 6);
		if (ret < 0)
			SignalSyncError(0x20u, ret);
	}

	if ((taskBits & 2u) != 0) {
		int ret = sceBbmcSMSGetListStart(m_subscriberId);
		LogResult(0, ret);
		if (ret < 0)
			SignalSyncError(0x40u, ret);
	}

	if ((taskBits & 4u) != 0) {
		int ret = sceBbmcSMSReadStart(m_subscriberId, m_memoryIndex);
		LogResult(2, ret);
		if (ret < 0)
			SignalSyncError(0x80u, ret);
	}

	if ((taskBits & 8u) != 0) {
		int ret = sceBbmcSMSReadAck(m_subscriberId, m_memoryIndex, 0);
		LogResult(4, ret);
		if (ret >= 0)
			SignalSyncError(0x80000000u, ret);
		else
			SignalSyncError(0x40000000u, ret);
	}

	if ((taskBits & 0x10u) != 0) {
		int ret = sceBbmcSMSReadAck(m_subscriberId, m_memoryIndex, 1);
		LogResult(5, ret);
		if (ret < 0)
			SignalSyncError(0x100u, ret);
	}
}

void TelBbmcSmsHandler::OnBroadcastFlags(SceUInt32 flags)
{
	(void)flags;
}

int TelBbmcSmsHandler::HandleCallbackEvent(int notifyCount, SceUInt32 eventBits,
					   SceUInt32 *outTaskBits)
{
	(void)notifyCount;
	(void)outTaskBits;
	LogEventMask(eventBits);

	SceUInt32 handled = 0;
	if ((eventBits & 1u) != 0) {
		handled |= 1u;
		if (!TelBbmcSharedStatus::GetInstance()->LatchSmsDuringSuspend())
			PushNotify(261, 0);
	}
	if ((eventBits & 2u) != 0)
		handled |= 2u;
	if ((eventBits & 4u) != 0)
		handled |= 4u;
	if ((eventBits & 8u) != 0)
		handled |= 8u;
	if ((eventBits & 0x20u) != 0)
		handled |= 0x20u;
	if ((eventBits & 0x10u) != 0)
		handled |= 0x10u;
	if ((eventBits & 0x40u) != 0)
		handled |= 0x40u;
	if ((eventBits & 0x80u) != 0)
		handled |= 0x80u;
	if ((eventBits & 0x100u) != 0)
		handled |= 0x100u;

	if (eventBits != handled)
		handled = eventBits;

	ClearAndSignalEvent(handled);
	return 0;
}

bool TelBbmcSmsHandler::ShouldRetryResult(const TelephonyResult &res)
{
	switch (res.GetCode()) {
	case kTelErrSmsSend:
	case kTelErrSmsList:
	case kTelErrSmsRead:
	case kTelErrSmsDelete:
	case kTelErrSmsAck:
		return true;
	default:
		return TelBbmcHandler::ShouldRetryResult(res);
	}
}

const char *TelBbmcSmsHandler::GetLogTagName(int tagId) const
{
	switch (tagId) {
	case 0:
		return "Lst";
	case 1:
		return "LstD";
	case 2:
		return "Rd";
	case 3:
		return "RdD";
	case 4:
		return "Ack";
	case 5:
		return "Del";
	default:
		return "";
	}
}

} /* namespace telephony */
