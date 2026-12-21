/*
 * BBMC SIM, PIN, PUK, control-key, PLMN-mode-bit, and file-refresh handler
 * for telephony_plugin (3.650.011-CEX: 0x813D3E40..0x813D5ADB).
 */

#include <kernel/threadmgr.h>
#include <scetypes.h>
#include <string.h>

#include "tel_bbmc_adapter.h"

namespace telephony {

namespace {

static const int kTelErrNoMemory = (int)0x80102801u;
static const int kTelErrBufferTooSmall = (int)0x80102807u;
static const int kTelErrModemBusy = (int)0x80102821u;
static const int kTelErrNotAvailable = (int)0x80102822u;
static const int kTelErrBbmcDriver = (int)0x80102823u;
static const int kTelErrInvalidPin = (int)0x80102825u;
static const int kTelErrInvalidPuk = (int)0x80102826u;
static const int kTelErrNoSim = (int)0x80102827u;
static const int kTelErrAborted = (int)0x8010282Au;
static const int kTelErrSimUnusable = (int)0x8010282Du;
static const int kTelErrTimeout = (int)0x8010282Eu;
static const int kTelErrCkFailed = (int)0x80102834u;

struct PinEnablePayload {
	SceUInt8 version;
	SceUInt8 enable;
	SceUInt8 pinLen;
	SceUInt8 pad;
	SceUInt8 pin[12];
};

struct PinChangePayload {
	SceUInt8 version;
	SceUInt8 oldPinLen;
	SceUInt8 newPinLen;
	SceUInt8 pad;
	SceUInt8 oldPin[12];
	SceUInt8 newPin[12];
};

} /* anonymous namespace */

TelBbmcSimHandler::TelBbmcSimHandler(TelBbmcSharedData *sharedData)
	: TelBbmcHandler(sharedData),
	  m_stateMutex("SceTelBbmcSimHandler", 0),
	  m_modemFatal(false),
	  m_setupKind(2),
	  m_setupBuffer(NULL),
	  m_setupSize(0)
{
	sce_paf_memset(&m_ckStatus, 0, sizeof(m_ckStatus));
	m_sharedData->SetInt(524303, 0u);
	Register(2);
}

TelBbmcSimHandler::~TelBbmcSimHandler()
{
	Unregister();
}

TelephonyResult TelBbmcSimHandler::VerifyPin(const TelPinCode &pin)
{
	TelephonyResult res;
	if (!pin.IsValid()) {
		res.SetCode(kTelErrInvalidPin);
		return res;
	}

	ResetRetryCount(-1);
	do {
		res = TelBbmcSharedStatus::GetInstance()->CheckReady();
		if (res.GetCode() != 0)
			return res;
		res = m_sharedData->CheckSimCondition();
		if (res.GetCode() != 0)
			return res;

		m_sync.Lock();
		m_sync.IncrementActiveCount();
		BeginSyncWait(0x51Eu);
		m_pinString = pin.GetCode();

		if (PostTask(2u) < 0) {
			res.SetCode(kTelErrBbmcDriver);
		} else {
			SceUInt32 lastEvent = 0;
			int status = 0;
			WaitSync(&lastEvent, &status, 30000000);
			if ((lastEvent & 0x800u) != 0) {
				res.SetCode(kTelErrInvalidPin);
				ResetRetryCount(0);
			} else if ((lastEvent & 2u) != 0) {
				res.SetCode(kTelErrNoSim);
				ResetRetryCount(0);
			} else if (status < 0) {
				res.SetCode(kTelErrBbmcDriver);
			}
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();

		for (int i = 0;
		     (m_sharedData->GetInt(524299) == 3 ||
		      m_sharedData->GetInt(524296) < 2 ||
		      !m_sharedData->GetBool(524289)) &&
		     i < 1500;
		     ++i) {
			if (m_modemFatal) {
				res.SetCode(kTelErrAborted);
				ResetRetryCount(0);
				break;
			}
			sceKernelDelayThread(20000);
		}
	} while (ConsumeRetryAndDelay(res));

	return res;
}

TelephonyResult TelBbmcSimHandler::UnblockPin(const TelPukCode &puk,
					      const TelPinCode &newPin)
{
	TelephonyResult res;
	if (!puk.IsValid()) {
		res.SetCode(kTelErrInvalidPuk);
		return res;
	}
	if (!newPin.IsValid()) {
		res.SetCode(kTelErrInvalidPin);
		return res;
	}

	ResetRetryCount(-1);
	do {
		res = TelBbmcSharedStatus::GetInstance()->CheckReady();
		if (res.GetCode() != 0)
			return res;
		res = m_sharedData->CheckSimCondition();
		if (res.GetCode() != 0)
			return res;

		m_sync.Lock();
		m_sync.IncrementActiveCount();
		BeginSyncWait(0x3A6u);
		sce_paf_memset(&m_unblockParam, 0, sizeof(m_unblockParam));
		m_unblockParam.pukLength = (SceUInt8)puk.GetCode().size();
		sce_paf_memcpy(m_unblockParam.puk, puk.GetCode().c_str(), m_unblockParam.pukLength);
		m_unblockParam.pinLength = (SceUInt8)newPin.GetCode().size();
		sce_paf_memcpy(m_unblockParam.pin, newPin.GetCode().c_str(),
			       m_unblockParam.pinLength);

		if (PostTask(4u) < 0) {
			res.SetCode(kTelErrBbmcDriver);
		} else {
			SceUInt32 lastEvent = 0;
			int status = 0;
			WaitSync(&lastEvent, &status, 30000000);
			if ((lastEvent & 0x800u) != 0) {
				res.SetCode(kTelErrInvalidPuk);
				ResetRetryCount(0);
			} else if ((lastEvent & 2u) != 0) {
				res.SetCode(kTelErrNoSim);
				ResetRetryCount(0);
			} else if (status < 0) {
				res.SetCode(kTelErrBbmcDriver);
			}
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();

		for (int i = 0;
		     (m_sharedData->GetInt(524299) == 3 ||
		      m_sharedData->GetInt(524296) < 2 ||
		      !m_sharedData->GetBool(524289)) &&
		     i < 1500;
		     ++i) {
			if (m_modemFatal) {
				res.SetCode(kTelErrAborted);
				ResetRetryCount(0);
				break;
			}
			sceKernelDelayThread(20000);
		}
	} while (ConsumeRetryAndDelay(res));

	return res;
}

TelephonyResult TelBbmcSimHandler::GetPinStatus(int *outStatus)
{
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0)
		return res;

	if (!m_sharedData->GetBool(524290)) {
		res.SetCode(kTelErrNotAvailable);
		return res;
	}

	switch (m_sharedData->GetInt(524298)) {
	case 0:
		*outStatus = 0;
		break;
	case 1:
		*outStatus = 1;
		break;
	case 2:
		*outStatus = 2;
		break;
	case 3:
		*outStatus = 3;
		break;
	case 4:
		*outStatus = 4;
		break;
	default:
		res.SetCode(kTelErrNotAvailable);
		break;
	}
	return res;
}

TelephonyResult TelBbmcSimHandler::GetPinRetryCount(int *outRetries)
{
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0)
		return res;

	if (!m_sharedData->GetBool(524290)) {
		res.SetCode(kTelErrNotAvailable);
		return res;
	}

	*outRetries = (SceUInt16)m_sharedData->GetInt(524308);
	return res;
}

TelephonyResult TelBbmcSimHandler::SetupSetPinValue(SceUInt32 kind,
						    const void *buffer,
						    SceSize size)
{
	TelephonyResult res;
	ResetRetryCount(-1);

	do {
		res = TelBbmcSharedStatus::GetInstance()->CheckReady();
		if (res.GetCode() != 0)
			break;
		res = m_sharedData->CheckSimCondition();
		if (res.GetCode() != 0)
			break;

		m_sync.Lock();
		m_sync.IncrementActiveCount();
		m_setupKind = kind;
		m_setupBuffer = buffer;
		m_setupSize = size;
		BeginSyncWait(0x06000000u);

		if (PostTask(0x100u) < 0) {
			res.SetCode(kTelErrBbmcDriver);
		} else {
			SceUInt32 lastEvent = 0;
			int status = 0;
			SceUInt32 matched = WaitSync(&lastEvent, &status, 30000000);
			if ((matched & 0x04000000u) != 0) {
				if ((lastEvent & 0x800u) != 0) {
					res.SetCode(kTelErrInvalidPin);
					ResetRetryCount(0);
				} else {
					res.SetCode(kTelErrBbmcDriver);
				}
			} else if (status < 0) {
				res.SetCode(kTelErrBbmcDriver);
			} else if (m_syncTimedOut) {
				res.SetCode(kTelErrTimeout);
			}
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();
	} while (ConsumeRetryAndDelay(res));

	return res;
}

TelephonyResult TelBbmcSimHandler::ChangePin(const TelPinCode &oldPin,
					     const TelPinCode &newPin)
{
	if (!oldPin.IsValid() || !newPin.IsValid())
		return TelephonyResult(kTelErrInvalidPin);

	PinChangePayload *payload = static_cast<PinChangePayload *>(
		telMalloc(sizeof(PinChangePayload)));
	if (payload == NULL)
		return TelephonyResult(kTelErrNoMemory);

	sce_paf_memset(payload, 0, sizeof(*payload));
	payload->version = 1;
	payload->oldPinLen = (oldPin.GetCode().size() < 12)
				     ? (SceUInt8)oldPin.GetCode().size()
				     : 12;
	sce_paf_memcpy(payload->oldPin, oldPin.GetCode().c_str(), payload->oldPinLen);
	payload->newPinLen = (newPin.GetCode().size() < 12)
				     ? (SceUInt8)newPin.GetCode().size()
				     : 12;
	sce_paf_memcpy(payload->newPin, newPin.GetCode().c_str(), payload->newPinLen);

	TelephonyResult res = SetupSetPinValue(3u, payload, sizeof(*payload));
	telFree(payload);

	for (int i = 0;
	     (m_sharedData->GetInt(524299) == 3 ||
	      m_sharedData->GetInt(524296) < 2 ||
	      !m_sharedData->GetBool(524289)) &&
	     i < 1500 && !m_modemFatal;
	     ++i) {
		sceKernelDelayThread(20000);
	}
	return res;
}

TelephonyResult TelBbmcSimHandler::SetPinEnabled(const bool *enable,
						 const TelPinCode &pin)
{
	if (!pin.IsValid())
		return TelephonyResult(kTelErrInvalidPin);

	PinEnablePayload *payload = static_cast<PinEnablePayload *>(
		telMalloc(sizeof(PinEnablePayload)));
	if (payload == NULL)
		return TelephonyResult(kTelErrNoMemory);

	sce_paf_memset(payload, 0, sizeof(*payload));
	payload->version = 1;
	payload->enable = (*enable) ? 1 : 0;
	payload->pinLen = (pin.GetCode().size() < 12)
				  ? (SceUInt8)pin.GetCode().size()
				  : 12;
	sce_paf_memcpy(payload->pin, pin.GetCode().c_str(), payload->pinLen);

	TelephonyResult res = SetupSetPinValue(2u, payload, sizeof(*payload));
	telFree(payload);

	for (int i = 0;
	     (m_sharedData->GetInt(524299) == 3 ||
	      m_sharedData->GetInt(524296) < 2 ||
	      !m_sharedData->GetBool(524289)) &&
	     i < 1500 && !m_modemFatal;
	     ++i) {
		sceKernelDelayThread(20000);
	}
	return res;
}

TelephonyResult TelBbmcSimHandler::GetPinEnabled(bool *outEnabled)
{
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0)
		return res;

	res = m_sharedData->CheckSimCondition();
	if (res.GetCode() != 0)
		return res;

	int simState = m_sharedData->GetInt(524299);
	if (simState <= 1) {
		if (simState > 0) {
			*outEnabled = true;
			return res;
		}
	} else if (simState <= 2) {
		*outEnabled = false;
		return res;
	} else if (simState <= 3) {
		return TelephonyResult(kTelErrNotAvailable);
	}

	if (m_sharedData->GetInt(524298) == 3)
		return TelephonyResult(kTelErrSimUnusable);
	return TelephonyResult(kTelErrNotAvailable);
}

TelephonyResult TelBbmcSimHandler::DepersonalizeControlKey(const paf::string &key)
{
	TelephonyResult res;
	SceSize len = key.size();
	if (len > 20) {
		res.SetCode(kTelErrBufferTooSmall);
		return res;
	}

	m_stateMutex.Lock();
	int savedRetries = m_ckStatus.verifyRetries;
	m_stateMutex.Unlock();

	ResetRetryCount(-1);
	do {
		res = TelBbmcSharedStatus::GetInstance()->CheckReady();
		if (res.GetCode() != 0)
			return res;

		if (m_sharedData->GetInt(524301) == 0) {
			res.SetCode(kTelErrModemBusy);
			return res;
		}

		m_sync.Lock();
		m_sync.IncrementActiveCount();
		sce_paf_memset(&m_ckParam, 0, sizeof(m_ckParam));
		m_ckParam.controlKeyLength = (SceUInt8)len;
		m_ckParam.featureId = 0;
		sce_paf_strncpy(m_ckParam.controlKey, key.c_str(), 20);
		BeginSyncWait(0x01C00000u);

		if (PostTask(0x10u) < 0) {
			res.SetCode(kTelErrBbmcDriver);
		} else {
			SceUInt32 lastEvent = 0;
			int status = 0;
			WaitSync(&lastEvent, &status, 30000000);
			if (status < 0)
				res.SetCode(kTelErrBbmcDriver);
			while (m_sharedData->GetInt(524301) == 4)
				sceKernelDelayThread(10000);
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();
	} while (ConsumeRetryAndDelay(res));

	m_stateMutex.Lock();
	if (savedRetries > m_ckStatus.verifyRetries)
		res.SetCode(kTelErrCkFailed);
	m_stateMutex.Unlock();
	return res;
}

TelephonyResult TelBbmcSimHandler::UnblockControlKey(const paf::string &key)
{
	TelephonyResult res;
	SceSize len = key.size();
	if (len > 20) {
		res.SetCode(kTelErrBufferTooSmall);
		return res;
	}

	m_stateMutex.Lock();
	int savedRetries = m_ckStatus.unblockRetries;
	m_stateMutex.Unlock();

	ResetRetryCount(-1);
	do {
		res = TelBbmcSharedStatus::GetInstance()->CheckReady();
		if (res.GetCode() != 0)
			return res;

		if (m_sharedData->GetInt(524301) == 0) {
			res.SetCode(kTelErrModemBusy);
			return res;
		}

		m_sync.Lock();
		m_sync.IncrementActiveCount();
		sce_paf_memset(&m_ckParam, 0, sizeof(m_ckParam));
		m_ckParam.controlKeyLength = (SceUInt8)len;
		m_ckParam.featureId = 0;
		sce_paf_strncpy(m_ckParam.controlKey, key.c_str(), 20);
		BeginSyncWait(0x01C00000u);

		if (PostTask(0x20u) < 0) {
			res.SetCode(kTelErrBbmcDriver);
		} else {
			SceUInt32 lastEvent = 0;
			int status = 0;
			WaitSync(&lastEvent, &status, 30000000);
			if (status < 0)
				res.SetCode(kTelErrBbmcDriver);
			while (m_sharedData->GetInt(524301) == 4)
				sceKernelDelayThread(10000);
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();
	} while (ConsumeRetryAndDelay(res));

	m_stateMutex.Lock();
	if (savedRetries > m_ckStatus.unblockRetries)
		res.SetCode(kTelErrCkFailed);
	m_stateMutex.Unlock();
	return res;
}

TelephonyResult TelBbmcSimHandler::GetControlKeyStatus(SceBbmcControlKeyStatus *outStatus)
{
	TelephonyResult res;
	int state = m_sharedData->GetInt(524301);
	if ((state > 0 && state <= 2) || (state > 2 && state <= 3)) {
		m_stateMutex.Lock();
		sce_paf_memcpy(outStatus, &m_ckStatus, sizeof(*outStatus));
		m_stateMutex.Unlock();
		return res;
	}
	res.SetCode(kTelErrNotAvailable);
	return res;
}

TelephonyResult TelBbmcSimHandler::QueryPlmnModeBitUnlocked(int *outModeBit)
{
	TelephonyResult res;
	SceUInt32 modeBit = 0;
	int ret = sceBbmcSimGetPLMNModeBit(m_subscriberId, &modeBit);
	LogResult(9, ret);
	if (ret < 0)
		return TelephonyResult(kTelErrBbmcDriver);

	*outModeBit = 2;
	if (modeBit == 0) {
		*outModeBit = 0;
	} else if (modeBit == 1) {
		*outModeBit = 1;
	} else {
		res = TelephonyResult(kTelErrNotAvailable);
	}
	LogU16(9, (SceUInt16)modeBit);
	return res;
}

TelephonyResult TelBbmcSimHandler::GetPlmnModeBit(int *outModeBit)
{
	m_sync.Lock();
	m_sync.IncrementActiveCount();
	TelephonyResult res = QueryPlmnModeBitUnlocked(outModeBit);
	m_sync.DecrementActiveCount();
	m_sync.Unlock();
	return res;
}

TelephonyResult TelBbmcSimHandler::RequestFileRefresh()
{
	if (PostTask(0x200u) < 0)
		return TelephonyResult(kTelErrBbmcDriver);
	return TelephonyResult();
}

bool TelBbmcSimHandler::CanProcessTimerRetry()
{
	return !TelBbmcSharedStatus::GetInstance()->GetFlag(TEL_BBMC_FLAG_SUSPENDING);
}

SceUInt32 TelBbmcSimHandler::GetFeatureId()
{
	return 2u;
}

SceUInt32 TelBbmcSimHandler::GetEventMask()
{
	return 0x0FFFFFFFu;
}

SceUInt32 TelBbmcSimHandler::GetSubscriberEvfBit()
{
	return 1u << GetFeatureId();
}

void TelBbmcSimHandler::ProcessTasks(SceUInt32 taskBits)
{
	if ((taskBits & 8u) != 0) {
		m_stateMutex.Lock();
		int ret = sceBbmcGetCKStatus(m_subscriberId, 0, &m_ckStatus);
		LogResult(1, ret);
		if (ret < 0) {
			if (ScheduleTaskRetry(8u))
				m_sharedData->SetControlKeyAttributes(4u, 3u);
			else
				m_sharedData->SetControlKeyAttributes(0u, 0u);
		} else {
			SceUInt32 blockType = 0;
			if (m_ckStatus.blockType == 0)
				blockType = 1u;
			else if (m_ckStatus.blockType == 1)
				blockType = 2u;

			switch (m_ckStatus.state) {
			case 0:
				m_sharedData->SetControlKeyAttributes(1u, blockType);
				break;
			case 1:
				m_sharedData->SetControlKeyAttributes(2u, blockType);
				break;
			case 2:
				m_sharedData->SetControlKeyAttributes(3u, blockType);
				break;
			default:
				m_sharedData->SetControlKeyAttributes(0u, 0u);
				break;
			}
		}
		m_stateMutex.Unlock();

		if (m_sharedData->GetInt(524301) != 0) {
			PushNotify(1083, 0);
			m_stateMutex.Lock();
			m_stateMutex.Unlock();
		}
	}

	if ((taskBits & 1u) != 0) {
		SceUInt32 pinStatus = 0;
		SceUInt16 retries = 0;
		int ret = sceBbmcGetPinStatus(m_subscriberId, &pinStatus, &retries);
		LogResult(0, ret);
		if (ret < 0) {
			if (ScheduleTaskRetry(1u))
				m_sharedData->SetInt(524299, 3u);
			else
				m_sharedData->SetInt(524299, 0u);
		} else {
			bool hadPinStatus = m_sharedData->GetBool(524290);
			m_sharedData->SetInt(524298, (SceUInt32)pinStatus);
			m_sharedData->SetInt(524308, retries);
			m_sharedData->SetBool(524290, true);

			SceUInt32 readyState = 0;
			if (pinStatus == 0)
				readyState = 2u;
			else if ((pinStatus > 0 && pinStatus <= 2) || pinStatus == 4)
				readyState = 1u;

			if (!hadPinStatus)
				PushNotify(776, 0);
			m_sharedData->SetInt(524299, readyState);
			LogU16(0, (SceUInt16)pinStatus);
		}
	}

	if ((taskBits & 2u) != 0) {
		int ret = sceBbmcVerifyPin(m_subscriberId, m_pinString.c_str(), m_pinString.size());
		LogResult(2, ret);
		if (ret < 0)
			SignalSyncError(0x400u, ret);
	}

	if ((taskBits & 4u) != 0) {
		int ret = sceBbmcUnblockPin(m_subscriberId, &m_unblockParam);
		LogResult(3, ret);
		if (ret < 0)
			SignalSyncError(0x200u, ret);
	}

	if ((taskBits & 0x10u) != 0) {
		int ret = sceBbmcDepersonalizeCK(m_subscriberId, &m_ckParam);
		LogResult(4, ret);
		if (ret < 0)
			SignalSyncError(0x400000u, ret);
	}

	if ((taskBits & 0x20u) != 0) {
		int ret = sceBbmcUnblockCK(m_subscriberId, &m_ckParam);
		LogResult(5, ret);
		if (ret < 0)
			SignalSyncError(0x400000u, ret);
	}

	if ((taskBits & 0x100u) != 0) {
		int ret = sceBbmcSetupSetValue(
			m_subscriberId, m_setupKind, m_setupBuffer, m_setupSize);
		LogResult(6, ret);
		if (ret < 0)
			SignalSyncError(0x04000000u, ret);
	}

	if ((taskBits & 0x200u) != 0) {
		int ret = sceBbmcGetFileRefreshDetail(m_subscriberId, &m_refreshDetail);
		LogResult(8, ret);
		if (ret < 0) {
			ScheduleTaskRetry(0x200u);
			return;
		}

		bool refreshPhone = false;
		bool refreshPlmn = false;
		int mode = m_refreshDetail.mode;
		int i = 0;
		for (; i < m_refreshDetail.fileCount && !refreshPhone; ++i) {
			switch (m_refreshDetail.files[i].fileId) {
			case 2:
			case 0xD:
			case 0xE:
			case 0xF:
			case 0x10:
				refreshPhone = true;
				break;
			case 0x11:
				refreshPlmn = true;
				break;
			default:
				break;
			}
		}

		int responseMode = -1;
		if (mode == 0)
			responseMode = 1;
		else if (mode == 1)
			responseMode = 2;
		else if (mode == 3)
			responseMode = 3;

		if (responseMode >= 0) {
			if (sceBbmcFileRefreshResponse(m_subscriberId, responseMode) < 0)
				ScheduleTaskRetry(0x200u);
		}

		if (refreshPhone) {
			m_sharedData->SetString(524318, paf::string(""));
			if (m_sharedData->GetInt(524296) >= 5)
				PushNotify(519, 0);
		}
		if (refreshPlmn) {
			int plmnBit = 0;
			if (QueryPlmnModeBitUnlocked(&plmnBit).GetCode() == 0)
				PushNotify(1086, plmnBit);
		}
	}
}

void TelBbmcSimHandler::OnBroadcastFlags(SceUInt32 flags)
{
	if ((flags & 2u) != 0)
		m_modemFatal = false;
	if ((flags & 1u) != 0) {
		m_modemFatal = true;
		if ((m_sync.GetWaitMask() & 0x200u) != 0)
			SignalSyncError(0x200u, kTelErrAborted);
		if ((m_sync.GetWaitMask() & 0x400u) != 0)
			SignalSyncError(0x400u, kTelErrAborted);
	}
}

int TelBbmcSimHandler::HandleCallbackEvent(int notifyCount, SceUInt32 eventBits,
					   SceUInt32 *outTaskBits)
{
	(void)notifyCount;
	LogEventMask(eventBits);

	SceUInt32 handled = 0;
	bool simRemoved = false;
	bool hasErr = (eventBits & 0x800u) != 0;
	bool simReady = (eventBits & 2u) != 0;

	if ((eventBits & 0x08000003u) != 0) {
		int curState = m_sharedData->GetInt(524300);
		int nextState = curState;
		if ((eventBits & 0x08000000u) != 0) {
			handled |= 0x08000000u;
			simRemoved = true;
		}
		if ((eventBits & 1u) != 0) {
			handled |= 1u;
			if (curState != 1 || simRemoved) {
				nextState = 1;
				m_sharedData->ResetDeviceInfoAttributes();
				m_sharedData->SetBool(524293, true);
				if (m_sharedData->GetInt(524303) != 1 || simRemoved)
					PushNotify(1028, 0);
			}
			m_sharedData->AddInt(524309, 1);
			m_sharedData->SetInt(524303, 1u);
		}
		if (simReady) {
			handled |= 2u;
			if (nextState != 2) {
				nextState = 2;
				if (m_sharedData->GetInt(524303) != 2)
					PushNotify(1029, 0);
			}
			simRemoved = false;
			m_sharedData->AddInt(524310, 1);
			m_sharedData->SetInt(524299, 0u);
			m_sharedData->ResetDeviceInfoAttributes();
			m_sharedData->ResetPinAttributes();
			m_sharedData->SetInt(524303, 2u);
		}
		m_sharedData->SetSimStateAttributes((SceUInt32)nextState, simRemoved);
	}

	if ((eventBits & 4u) != 0) {
		*outTaskBits |= 1u;
		handled |= 4u;
		m_sharedData->SetBool(524293, true);
		m_sharedData->SetBool(524289, true);
		PushNotify(1033, 0);
	}
	if ((eventBits & 8u) != 0) {
		*outTaskBits |= 1u;
		handled |= 8u;
		m_sharedData->SetBool(524293, true);
		m_sharedData->SetBool(524289, true);
		PushNotify(1034, hasErr ? kTelErrInvalidPin : 0);
	}
	if ((eventBits & 0x10u) != 0) {
		*outTaskBits |= 1u;
		handled |= 0x10u;
		PushNotify(1035, 0);
	}
	if ((eventBits & 0x20u) != 0) {
		*outTaskBits |= 1u;
		handled |= 0x20u;
		PushNotify(1036, 0);
	}
	if ((eventBits & 0x40u) != 0) {
		*outTaskBits |= 1u;
		handled |= 0x40u;
		m_sharedData->SetBool(524293, true);
		m_sharedData->SetBool(524289, true);
		PushNotify(1037, 0);
	}
	if ((eventBits & 0x80u) != 0) {
		*outTaskBits |= 1u;
		handled |= 0x80u;
		m_sharedData->SetBool(524293, true);
		m_sharedData->SetBool(524289, true);
		if (m_sharedData->GetInt(524300) == 0) {
			m_sharedData->SetSimStateAttributes(2u, false);
			m_sharedData->AddInt(524310, 1);
			PushNotify(1029, 0);
		}
		PushNotify(1038, hasErr ? kTelErrInvalidPuk : 0);
	}
	if ((eventBits & 0x100u) != 0) {
		*outTaskBits |= 1u;
		handled |= 0x100u;
	}
	if ((eventBits & 0x200u) != 0) {
		*outTaskBits |= 1u;
		handled |= 0x200u;
	}
	if ((eventBits & 0x400u) != 0) {
		*outTaskBits |= 1u;
		handled |= 0x400u;
	}
	if (hasErr)
		handled |= 0x800u;
	if ((eventBits & 0x1000u) != 0)
		handled |= 0x1000u;
	if ((eventBits & 0x2000u) != 0)
		handled |= 0x2000u;
	if ((eventBits & 0x4000u) != 0)
		handled |= 0x4000u;
	if ((eventBits & 0x8000u) != 0) {
		*outTaskBits |= 0x200u;
		handled |= 0x8000u;
		SetTaskRetryBudget(0x200u, -1);
	}
	if ((eventBits & 0x10000u) != 0)
		handled |= 0x10000u;
	if ((eventBits & 0x20000u) != 0)
		handled |= 0x20000u;
	if ((eventBits & 0x40000u) != 0)
		handled |= 0x40000u;
	if ((eventBits & 0x80000u) != 0)
		handled |= 0x80000u;
	if ((eventBits & 0x100000u) != 0)
		handled |= 0x100000u;
	if ((eventBits & 0x200000u) != 0)
		handled |= 0x200000u;
	if ((eventBits & 0x400000u) != 0) {
		*outTaskBits |= 8u;
		handled |= 0x400000u;
	}
	if ((eventBits & 0x800000u) != 0) {
		*outTaskBits |= 8u;
		handled |= 0x800000u;
		m_sharedData->AddInt(524307, 1);
		PushNotify(772, 0);
	}
	if ((eventBits & 0x1000000u) != 0) {
		*outTaskBits |= 8u;
		handled |= 0x1000000u;
		m_sharedData->SetBool(524291, true);
		m_sharedData->AddInt(524307, 1);
		PushNotify(773, 0);
		PushNotify(772, 0);
	}
	if ((eventBits & 0x2000000u) != 0) {
		*outTaskBits |= 1u;
		handled |= 0x2000000u;
	}
	if ((eventBits & 0x4000000u) != 0) {
		*outTaskBits |= 1u;
		handled |= 0x4000000u;
	}

	if ((*outTaskBits & 8u) != 0) {
		m_sharedData->SetControlKeyAttributes(4u, 3u);
		SetTaskRetryBudget(8u, -1);
	}
	if ((*outTaskBits & 1u) != 0) {
		m_sharedData->SetInt(524299, 3u);
		SetTaskRetryBudget(1u, -1);
	}
	if (simReady && !m_sharedData->GetBool(524293) &&
	    (SceUInt32)m_sharedData->GetInt(524311) <= 1u) {
		m_sharedData->SetBool(524293, true);
		m_sharedData->SetBool(524292, true);
	}

	if (eventBits != handled)
		handled = eventBits;

	ClearAndSignalEvent(handled);
	return 0;
}

bool TelBbmcSimHandler::ShouldRetryResult(const TelephonyResult &res)
{
	(void)res;
	return false;
}

const char *TelBbmcSimHandler::GetLogTagName(int tagId) const
{
	switch (tagId) {
	case 0:
		return "PinST";
	case 1:
		return "GetCK";
	case 2:
		return "Verify";
	case 3:
		return "Unblock";
	case 4:
		return "DCK";
	case 5:
		return "UCK";
	case 6:
		return "SetV";
	case 7:
		return "Refresh";
	case 8:
		return "Res";
	case 9:
		return "PLMN";
	default:
		return "";
	}
}

} /* namespace telephony */
