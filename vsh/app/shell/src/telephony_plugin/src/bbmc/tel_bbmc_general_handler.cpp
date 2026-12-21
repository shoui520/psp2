/*
 * BBMC general modem lifecycle, network/PLMN/signal, device-info, setup
 * key/value, network-scan, temperature, reject-cause, and DL-updater handler
 * for telephony_plugin (3.650.011-CEX: 0x813CFC1A..0x813D2DFB).
 */

#include <kernel/threadmgr.h>
#include <scetypes.h>
#include <string.h>

#include "tel_bbmc_adapter.h"

namespace telephony {

namespace {

static const int kTelErrNoMemory = (int)0x80102801u;
static const int kTelErrNotAvailable = (int)0x80102822u;
static const int kTelErrBbmcDriver = (int)0x80102823u;
static const int kTelErrScanCancelled = (int)0x80102824u;
static const int kTelErrModemOff = (int)0x80102829u;
static const int kTelErrAborted = (int)0x8010282Au;
static const int kTelErrTimeout = (int)0x8010282Eu;
static const int kTelErrCommandFailed = (int)0x8010282Fu;
static const int kTelErrStateMismatch = (int)0x80102835u;
static const int kTelErrSimFailure = (int)0x80102837u;
static const int kTelErrSimRemoved = (int)0x80102838u;
static const int kTelErrSimInvalid = (int)0x80102839u;

static const int kBbmcErrBusyOrSame = (int)0x80330006u;
static const int kBbmcErrInvalidSubscriber = (int)0x8033070Fu;

static const SceUInt32 kSignalLevelTable[11] = {
	1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11
};

static int mapSignalLevel(SceInt32 rawLevel)
{
	if (rawLevel >= 0 && rawLevel <= 10)
		return (int)kSignalLevelTable[rawLevel];
	return 0;
}

static int mapRoamingState(SceUInt32 rawRoaming)
{
	if (rawRoaming == 0)
		return 2;
	if (rawRoaming == 1)
		return 1;
	if (rawRoaming == 2)
		return 3;
	return 0;
}

static __attribute__((noinline)) void validateNetworkInfo(SceBbmcNetworkInfo *info)
{
	for (int i = 0; i < 8; ++i) {
		switch (info->serving.radioInterfaces[i]) {
		case 0:
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
		case 7:
		case 8:
			break;
		default:
			break;
		}
	}
	for (int i = 0; i < 8; ++i) {
		switch (info->serving.dataCapabilities[i]) {
		case 0:
		case 1:
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
		case 7:
		case 8:
		case 9:
		case 10:
		case 11:
		case 12:
		case 13:
			break;
		default:
			break;
		}
	}
	SceBbmcSignalStrengthInfo signalCopy;
	sce_paf_memcpy(&signalCopy, &info->signal, sizeof(signalCopy));
}

} /* anonymous namespace */

TelBbmcGeneralHandler::TelBbmcGeneralHandler(TelBbmcSharedData *sharedData)
	: TelBbmcHandler(sharedData),
	  m_stateMutex("SceTelBbmcGeneralHandler", 0),
	  m_operationMode(1),
	  m_lpmRequested(true),
	  m_activeSetupCount(0),
	  m_powerCommand(0),
	  m_powerTransition(0),
	  m_powerError(0),
	  m_fatalNotified(false),
	  m_forceStop(false),
	  m_turnOffPending(false),
	  m_getSetupKind(0),
	  m_getSetupBuffer(NULL),
	  m_getSetupSize(0),
	  m_setSetupKind(0),
	  m_setSetupBuffer(NULL),
	  m_setSetupSize(0),
	  m_validCacheMask(0),
	  m_awaitingOnlineReady(true),
	  m_devInfoRequested(false),
	  m_scanState(0),
	  m_scanResultEvent(0),
	  m_scanDoneRetries(0),
	  m_scanActive(false),
	  m_scanResultValid(false),
	  m_scanInProgress(false),
	  m_scanAbortCount(0),
	  m_debugFlags(0)
{
	sce_paf_memset(&m_regParam, 0, sizeof(m_regParam));
	sce_paf_memset(&m_rejectCause, 0, sizeof(m_rejectCause));
	sce_paf_memset(&m_scanInfo, 0, sizeof(m_scanInfo));
	m_regParam.action = 2;
	m_regParam.radioInterface = 5;
	sce_paf_memset(&m_failureInfo, 0, sizeof(m_failureInfo));
	ResetState();
	Register(1);
}

TelBbmcGeneralHandler::~TelBbmcGeneralHandler()
{
	Unregister();
}

void TelBbmcGeneralHandler::ResetState()
{
	TelBbmcSharedStatus::GetInstance()->SetPowerStatus(TEL_BBMC_POWER_OFF);
	m_sharedData->ResetPinAttributes();
	m_sharedData->SetControlKeyAttributes(0u, 0u);
	m_sharedData->SetBool(524289, false);
	m_sharedData->ResetDeviceInfoAttributes();
	m_sharedData->SetSimStateAttributes(0u, false);
	m_sharedData->SetInt(524304, 2u);
	m_sharedData->SetInt(524305, 1u);
	m_sharedData->SetInt(524306, 0u);
	TelBbmcSharedStatus::GetInstance()->SetFlag(0u, false);

	m_lpmRequested = true;
	m_operationMode = 1u;
	m_validCacheMask = 0u;
	sce_paf_memset(&m_driverInfo, 0, sizeof(m_driverInfo));
	m_driverInfo.currentState = -1;
	m_driverInfo.targetState = -1;
	sce_paf_memset(&m_curNetworkInfo, 0, sizeof(m_curNetworkInfo));
	sce_paf_memset(&m_rejectCause, 0, sizeof(m_rejectCause));
	m_scanState = 0;
	m_scanResultEvent = 0;
	m_scanDoneRetries = 0;
	m_scanActive = false;
	m_scanResultValid = false;
	sce_paf_memset(&m_scanInfo, 0, sizeof(m_scanInfo));
	m_scanInProgress = false;
	m_scanAbortCount = 0;
}

TelephonyResult TelBbmcGeneralHandler::TurnOn()
{
	TelephonyResult res;
	m_stateMutex.Lock();
	m_powerCommand = 2;
	m_stateMutex.Unlock();

	for (;;) {
		if (PostTask(0x10000u) < 0) {
			res.SetCode(kTelErrBbmcDriver);
			return res;
		}

		int waitCount = 0;
		while (m_sharedData->GetInt(524296) < 2) {
			m_stateMutex.Lock();
			if (m_powerError != 0) {
				res.SetCode(m_powerError);
				m_stateMutex.Unlock();
				break;
			}
			if (m_forceStop) {
				res.SetCode(kTelErrModemOff);
				m_stateMutex.Unlock();
				break;
			}
			if (m_powerCommand == 5) {
				res.SetCode(kTelErrAborted);
				m_stateMutex.Unlock();
				break;
			}
			if (m_powerCommand != 2) {
				res.SetCode(kTelErrModemOff);
				m_stateMutex.Unlock();
				break;
			}
			m_stateMutex.Unlock();

			if (waitCount >= 1500) {
				res.SetCode(kTelErrTimeout);
				break;
			}
			sceKernelDelayThread(20000);
			++waitCount;
		}

		if (res.GetCode() == kTelErrAborted &&
		    m_sharedData->GetInt(524311) == 0 &&
		    (SceUInt32)m_sharedData->GetInt(524312) < 3u &&
		    !m_fatalNotified) {
			res.SetCode(0);
			m_stateMutex.Lock();
			m_powerCommand = 2;
			m_stateMutex.Unlock();
			continue;
		}
		break;
	}

	if (res.GetCode() != 0 &&
	    m_sharedData->GetInt(524311) == 0 &&
	    !m_fatalNotified) {
		m_fatalNotified = true;
		if (m_sharedData->GetInt(524312) != 0 &&
		    res.GetCode() != kTelErrAborted) {
			PushNotify(1025, (int)m_failureInfo.errorCode);
			PostTask(1u);
		}
	}
	return res;
}

TelephonyResult TelBbmcGeneralHandler::AbortNetworkScan()
{
	TelephonyResult res;
	m_stateMutex.Lock();
	if (m_scanInProgress) {
		++m_scanAbortCount;
		if (PostTask(0x400u) < 0) {
			--m_scanAbortCount;
			res.SetCode(kTelErrBbmcDriver);
		}
	} else {
		res.SetCode(kTelErrModemOff);
	}
	m_stateMutex.Unlock();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::TurnOff(bool forceStop)
{
	TelephonyResult res;
	AbortNetworkScan();

	m_stateMutex.Lock();
	m_powerCommand = 1;
	if (!m_forceStop)
		m_forceStop = forceStop;
	m_turnOffPending = true;
	m_stateMutex.Unlock();

	if (PostTask(0x10000u) < 0) {
		res.SetCode(kTelErrBbmcDriver);
		return res;
	}

	int waitCount = 0;
	while (m_sharedData->GetInt(524296) > 0) {
		if (waitCount >= 1500) {
			res.SetCode(kTelErrTimeout);
			return res;
		}
		sceKernelDelayThread(20000);
		++waitCount;
	}
	return res;
}

TelephonyResult TelBbmcGeneralHandler::SetLowPowerMode(bool enableLpm, bool waitDone)
{
	TelephonyResult res;
	m_stateMutex.Lock();
	m_lpmRequested = enableLpm;
	m_stateMutex.Unlock();

	if (PostTask(0x10u) < 0)
		res.SetCode(kTelErrBbmcDriver);

	if (enableLpm && waitDone) {
		for (int i = 0; m_sharedData->GetInt(524296) > 6; ++i) {
			m_stateMutex.Lock();
			if (m_lpmRequested != enableLpm) {
				m_stateMutex.Unlock();
				break;
			}
			m_stateMutex.Unlock();

			if (i >= 500) {
				res.SetCode(kTelErrTimeout);
				return res;
			}
			sceKernelDelayThread(20000);
		}
	}
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetSignalLevel(TelAntennaLevelThreshold *outLevel)
{
	TelephonyResult res;
	m_stateMutex.Lock();
	res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0) {
		outLevel->SetThreshold(0);
	} else {
		int level = 0;
		if ((m_validCacheMask & 4u) != 0)
			level = mapSignalLevel(m_curNetworkInfo.signalLevel);
		outLevel->SetThreshold(level);
	}
	m_stateMutex.Unlock();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetNetworkInfo(TelNetworkInfo *outInfo)
{
	TelephonyResult res;
	m_stateMutex.Lock();
	outInfo->Reset();
	res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0 || (m_validCacheMask & 4u) == 0) {
		m_stateMutex.Unlock();
		return res;
	}

	if ((m_curNetworkInfo.signal.validMask & 1u) != 0 &&
	    m_curNetworkInfo.signal.strengthCount != 0) {
		int netType = 0;
		int rssi = 0;
		switch (m_curNetworkInfo.signal.strengths[0].radioInterface) {
		case 1:
			netType = 3;
			break;
		case 2:
			netType = 5;
			break;
		case 3:
			netType = 6;
			break;
		case 4:
			netType = 1;
			rssi = 1;
			break;
		case 5:
			netType = 2;
			rssi = 2;
			break;
		case 8:
			netType = 0;
			rssi = 3;
			break;
		default:
			break;
		}
		outInfo->SetNetworkType(netType);
		outInfo->SetSignalRssi(rssi);
	}

	int signalLevel = 0;
	if ((m_validCacheMask & 4u) != 0)
		signalLevel = mapSignalLevel(m_curNetworkInfo.signalLevel);
	outInfo->SetSignalLevel(signalLevel);

	int regState = 0;
	if ((m_validCacheMask & 4u) != 0) {
		switch (m_curNetworkInfo.serving.registrationState) {
		case 0:
		case 1:
		case 2:
		case 3:
		case 4:
			regState = (int)m_curNetworkInfo.serving.registrationState;
			break;
		default:
			regState = 0;
			break;
		}
	}
	outInfo->SetRegistrationState(regState);

	if ((m_curNetworkInfo.serving.validFlags & 1u) != 0) {
		int roaming = mapRoamingState(m_curNetworkInfo.serving.roamingIndicator);
		if (roaming != 0)
			outInfo->SetRoamingState(roaming);
	}

	if ((m_curNetworkInfo.serving.validFlags & 4u) != 0) {
		outInfo->SetPlmnCodes(m_curNetworkInfo.serving.mcc,
				      m_curNetworkInfo.serving.mnc);
		if (m_curNetworkInfo.serving.descriptionLength > 0) {
			m_curNetworkInfo.serving.description[67] = '\0';
			paf::string opName(m_curNetworkInfo.serving.description);
			outInfo->SetOperatorName(opName);
		}
	}

	m_stateMutex.Unlock();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetRoamingInfo(TelRoamingInfo *outRoaming)
{
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0) {
		outRoaming->SetState(0);
		return res;
	}

	int state = 0;
	if ((m_validCacheMask & 4u) != 0 &&
	    (m_curNetworkInfo.serving.validFlags & 1u) != 0) {
		state = mapRoamingState(m_curNetworkInfo.serving.roamingIndicator);
	}
	outRoaming->SetState(state);
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetServingPlmn(TelephonyPlmn *outPlmn)
{
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0)
		return res;

	m_stateMutex.Lock();
	if ((m_validCacheMask & 4u) != 0 &&
	    (m_curNetworkInfo.serving.validFlags & 4u) != 0) {
		outPlmn->SetMccMnc(m_curNetworkInfo.serving.mcc,
				   m_curNetworkInfo.serving.mnc);
		if (m_curNetworkInfo.serving.descriptionLength > 0) {
			m_curNetworkInfo.serving.description[67] = '\0';
			paf::string name(m_curNetworkInfo.serving.description);
			outPlmn->SetName(name);
		}
	} else {
		res = TelephonyResult(kTelErrNotAvailable);
	}
	m_stateMutex.Unlock();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetPhoneNumber(TelPhoneNumber *outNumber)
{
	outNumber->SetDigits("");
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0)
		return res;

	paf::string digits = m_sharedData->GetString(524318);
	if (digits.size() != 0)
		outNumber->SetDigits(digits.c_str());
	else
		res = TelephonyResult(kTelErrNotAvailable);
	return res;
}

TelephonyResult TelBbmcGeneralHandler::ReserveOperationMode(SceUInt32 opMode)
{
	TelephonyResult res;
	m_sync.Lock();
	m_operationMode = opMode;
	m_sync.IncrementActiveCount();
	ResetRetryCount(-1);

	do {
		res.SetCode(0);
		BeginSyncWait(0x3001u);
		if (PostTask(0x40u) < 0) {
			res.SetCode(kTelErrBbmcDriver);
		} else {
			SceUInt32 lastEvent = 0;
			int status = 0;
			SceUInt32 matched = WaitSync(&lastEvent, &status, 30000000);
			if (status < 0)
				res.SetCode(kTelErrBbmcDriver);
			else if ((matched & 0x2000u) != 0)
				res.SetCode(kTelErrCommandFailed);
			else if ((matched & 1u) != 0)
				res.SetCode(kTelErrAborted);
		}
	} while (ConsumeRetryAndDelay(res));

	m_sync.DecrementActiveCount();
	m_sync.Unlock();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::SetupGetValue(SceUInt32 kind,
						     void *outBuf,
						     SceSize size)
{
	TelephonyResult res;
	int phase = 0;
	int pendingErr = 0;
	ResetRetryCount(-1);

	do {
		m_sync.Lock();
		m_sync.IncrementActiveCount();
		res.SetCode(0);

		if (phase == 0) {
			bool skipChecks = false;
			if (m_sharedData->GetInt(524310) != 0 && kind == 0) {
				if (m_sharedData->GetInt(524296) < 2) {
					res.SetCode(kTelErrNotAvailable);
					m_sync.DecrementActiveCount();
					m_sync.Unlock();
					return res;
				}
				skipChecks = true;
			}
			if (!skipChecks) {
				res = TelBbmcSharedStatus::GetInstance()->CheckReady();
				if (res.GetCode() != 0) {
					m_sync.DecrementActiveCount();
					m_sync.Unlock();
					return res;
				}
				res = m_sharedData->CheckSimCondition();
				if (res.GetCode() != 0) {
					m_sync.DecrementActiveCount();
					m_sync.Unlock();
					return res;
				}
			}

			m_getSetupKind = kind;
			m_getSetupBuffer = outBuf;
			m_getSetupSize = size;
			BeginSyncWait(0xC1u);

			m_stateMutex.Lock();
			++m_activeSetupCount;
			m_stateMutex.Unlock();

			if (PostTask(0x80u) < 0) {
				m_stateMutex.Lock();
				--m_activeSetupCount;
				if (m_activeSetupCount == 0)
					PostTask(0x10u);
				m_stateMutex.Unlock();
				pendingErr = kTelErrBbmcDriver;
			} else {
				SceUInt32 lastEvent = 0;
				int status = 0;
				SceUInt32 matched = WaitSync(&lastEvent, &status, 30000000);
				m_stateMutex.Lock();
				--m_activeSetupCount;
				if (m_activeSetupCount == 0)
					PostTask(0x10u);
				m_stateMutex.Unlock();

				phase = 1;
				if ((matched & 0x80u) != 0) {
					if (status < 0) {
						pendingErr = kTelErrBbmcDriver;
						phase = 0;
					} else {
						pendingErr = kTelErrCommandFailed;
					}
				} else if ((matched & 1u) != 0) {
					pendingErr = kTelErrAborted;
				} else if (status < 0) {
					pendingErr = kTelErrBbmcDriver;
				} else if (m_syncTimedOut) {
					pendingErr = kTelErrTimeout;
				}
				res.SetCode(pendingErr);
			}
		}

		if (phase == 1) {
			if (sceBbmcSetupGetValueDone(m_subscriberId,
						     m_getSetupKind,
						     m_getSetupBuffer,
						     m_getSetupSize) < 0) {
				res.SetCode(kTelErrBbmcDriver);
			} else if (pendingErr < 0) {
				res.SetCode(pendingErr);
				ResetRetryCount(0);
			}
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();
	} while (ConsumeRetryAndDelay(res));

	return res;
}

TelephonyResult TelBbmcGeneralHandler::FetchDeviceInformation()
{
	TelephonyResult res;
	if (m_sharedData->GetInt(524310) != 0) {
		if (m_sharedData->GetBool(524295))
			return res;
	} else if (m_sharedData->GetBool(524295)) {
		paf::string existing = m_sharedData->GetString(524318);
		if (existing.size() != 0 && sce_paf_strcmp(existing.c_str(), "") != 0)
			return res;
	}

	SceBbmcDeviceInformation *info = static_cast<SceBbmcDeviceInformation *>(
		telMalloc(sizeof(SceBbmcDeviceInformation)));
	if (info == NULL) {
		res.SetCode(kTelErrNoMemory);
		return res;
	}

	sce_paf_memset(info, 0, sizeof(*info));
	res = SetupGetValue(0, info, sizeof(*info));
	if (res.GetCode() == 0) {
		m_sharedData->SetStringIfEmpty(524313, paf::string(info->revision));
		m_sharedData->SetString(524320, paf::string(info->imei));
		m_sharedData->SetString(524319, paf::string(info->esn));
		m_sharedData->SetStringIfEmpty(524321, paf::string(info->manufacturer));
		m_sharedData->SetStringIfEmpty(524322, paf::string(info->model));
		m_sharedData->SetString(524323, paf::string(info->msisdn));
		m_sharedData->SetString(524324, paf::string(info->meid));
		m_sharedData->SetInt(524325, info->messageProtocol);
		m_sharedData->SetInt(524326, info->prlVersion);
		m_sharedData->SetInt(524327, info->imeiSoftwareVersion);
		m_sharedData->SetInt(524314, info->homeNetwork.mcc);
		m_sharedData->SetInt(524315, info->homeNetwork.mnc);
		info->homeNetwork.description[67] = '\0';
		m_sharedData->SetString(524316, paf::string(info->homeNetwork.description));
		m_sharedData->SetString(524317, paf::string(info->iccid));
		m_sharedData->SetString(524318, paf::string(info->imsi));
		m_sharedData->SetBool(524295, true);

		m_stateMutex.Lock();
		if (m_awaitingOnlineReady)
			PostTask(1u);
		m_stateMutex.Unlock();
	}

	telFree(info);
	return res;
}

TelephonyResult TelBbmcGeneralHandler::SetupSetValue(SceUInt32 kind,
						     const void *inBuf,
						     SceSize size)
{
	TelephonyResult res;
	ResetRetryCount(-1);

	do {
		res.SetCode(0);
		if (kind != 6) {
			res = TelBbmcSharedStatus::GetInstance()->CheckReady();
			if (res.GetCode() != 0)
				break;
			res = m_sharedData->CheckSimCondition();
			if (res.GetCode() != 0)
				break;
		}

		m_sync.Lock();
		m_sync.IncrementActiveCount();
		m_setSetupKind = kind;
		m_setSetupBuffer = inBuf;
		m_setSetupSize = size;
		BeginSyncWait(0x301u);

		m_stateMutex.Lock();
		++m_activeSetupCount;
		m_stateMutex.Unlock();

		if (PostTask(0x100u) < 0) {
			m_stateMutex.Lock();
			--m_activeSetupCount;
			if (m_activeSetupCount == 0)
				PostTask(0x10u);
			m_stateMutex.Unlock();
			res.SetCode(kTelErrBbmcDriver);
		} else {
			SceUInt32 lastEvent = 0;
			int status = 0;
			SceUInt32 matched = WaitSync(&lastEvent, &status, 30000000);
			m_stateMutex.Lock();
			--m_activeSetupCount;
			if (m_activeSetupCount == 0)
				PostTask(0x10u);
			m_stateMutex.Unlock();

			if ((matched & 0x200u) != 0)
				res.SetCode(kTelErrCommandFailed);
			else if ((matched & 1u) != 0)
				res.SetCode(kTelErrAborted);
			else if (status < 0)
				res.SetCode(kTelErrBbmcDriver);
			else if (m_syncTimedOut)
				res.SetCode(kTelErrTimeout);
		}

		m_sync.DecrementActiveCount();
		m_sync.Unlock();
	} while (ConsumeRetryAndDelay(res));

	return res;
}

TelephonyResult TelBbmcGeneralHandler::SetProfileSettings(
	const SceBbmcProfileSettings *profile)
{
	TelephonyResult res;
	if (profile->validFields != 0)
		res = SetupSetValue(5u, profile, sizeof(*profile));
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetProfileSettings(
	SceBbmcProfileSettings *outProfile)
{
	SceBbmcProfileSettings *buf = static_cast<SceBbmcProfileSettings *>(
		telMalloc(sizeof(SceBbmcProfileSettings)));
	if (buf == NULL)
		return TelephonyResult(kTelErrNoMemory);

	TelephonyResult res = SetupGetValue(5u, buf, sizeof(*buf));
	if (res.GetCode() == 0 && outProfile != NULL)
		sce_paf_memcpy(outProfile, buf, sizeof(*outProfile));
	telFree(buf);
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetImsi(TelImeiInfo *outImsi)
{
	outImsi->SetImei(paf::string(""));
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0)
		return res;

	paf::string imsi = m_sharedData->GetString(524317);
	if (imsi.size() != 0)
		outImsi->SetImei(imsi);
	else
		res = TelephonyResult(kTelErrNotAvailable);
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetImei(paf::string *outImei)
{
	*outImei = "";
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0)
		return res;

	if (m_sharedData->GetBool(524295))
		*outImei = m_sharedData->GetString(524319);
	else
		res = TelephonyResult(kTelErrNotAvailable);
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetIccid(paf::string *outIccid)
{
	*outIccid = "";
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0)
		return res;

	if (m_sharedData->GetBool(524295))
		*outIccid = m_sharedData->GetString(524320);
	else
		res = TelephonyResult(kTelErrNotAvailable);
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetHomePlmn(TelephonyPlmn *outPlmn)
{
	TelephonyResult res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() != 0)
		return res;

	if (m_sharedData->GetBool(524295)) {
		SceUInt16 mcc = 0;
		SceUInt16 mnc = 0;
		m_sharedData->GetHomePlmn(&mcc, &mnc);
		outPlmn->SetMccMnc(mcc, mnc);
		outPlmn->SetName(m_sharedData->GetHomeDescription());
	} else {
		res = TelephonyResult(kTelErrNotAvailable);
	}
	return res;
}

TelephonyResult TelBbmcGeneralHandler::StartNetworkScan()
{
	TelephonyResult res;
	m_sync.Lock();
	m_sync.IncrementActiveCount();

	res = TelBbmcSharedStatus::GetInstance()->CheckReady();
	if (res.GetCode() == 0) {
		res = m_sharedData->CheckSimCondition();
		if (res.GetCode() == 0) {
			m_stateMutex.Lock();
			m_scanInProgress = true;
			m_scanResultValid = false;
			sce_paf_memset(&m_scanInfo, 0, sizeof(m_scanInfo));
			m_scanActive = true;
			m_stateMutex.Unlock();

			if (PostTask(0x200u) < 0)
				res = TelephonyResult(kTelErrBbmcDriver);
		}
	}

	m_sync.DecrementActiveCount();
	m_sync.Unlock();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetNetworkScanInfo(
	SceBbmcNetworkScanInfo *outScan)
{
	TelephonyResult res;
	m_stateMutex.Lock();
	if (m_scanResultValid) {
		if (outScan != NULL)
			sce_paf_memcpy(outScan, &m_scanInfo, sizeof(*outScan));
	} else {
		res = TelephonyResult(kTelErrNotAvailable);
	}
	m_stateMutex.Unlock();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::SetNetworkRegistration(
	const SceBbmcNetworkRegistration *reg)
{
	if (reg != NULL) {
		m_stateMutex.Lock();
		sce_paf_memcpy(&m_regParam, reg, sizeof(m_regParam));
		m_stateMutex.Unlock();
	}
	return SetupSetValue(6u, NULL, 0);
}

TelephonyResult TelBbmcGeneralHandler::RefreshNetworkInfo()
{
	TelephonyResult res;
	PollNetworkInfoLocked();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::SetRssiThresholds(
	const SceBbmcRssiThresholdList *thresholds)
{
	return SetupSetValue(7u, thresholds, sizeof(*thresholds));
}

TelephonyResult TelBbmcGeneralHandler::GetRawNetworkInfo(SceBbmcNetworkInfo *outRaw)
{
	TelephonyResult res;
	if ((m_validCacheMask & 4u) == 0)
		return TelephonyResult(kTelErrNotAvailable);

	m_stateMutex.Lock();
	sce_paf_memcpy(outRaw, &m_curNetworkInfo, sizeof(*outRaw));
	m_stateMutex.Unlock();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetLastRejectCause(SceBbmcRejectCause *outCause)
{
	TelephonyResult res;
	m_stateMutex.Lock();
	sce_paf_memcpy(outCause, &m_rejectCause, sizeof(*outCause));
	m_stateMutex.Unlock();
	return res;
}

TelephonyResult TelBbmcGeneralHandler::GetLatestArchiveVersion(SceUInt32 *outVersion)
{
	if (m_subscriberId < 0)
		return TelephonyResult(kBbmcErrInvalidSubscriber);
	return TelephonyResult(sceBbmcDLUpdaterGetLatestArchiveVersion(m_subscriberId, outVersion));
}

TelephonyResult TelBbmcGeneralHandler::GetArchiveVersion(SceUInt32 *outVersion)
{
	TelephonyResult res;
	if (m_subscriberId < 0) {
		res.SetCode(kBbmcErrInvalidSubscriber);
		return res;
	}
	res.SetCode(sceBbmcDLUpdaterGetArchiveVersion(m_subscriberId, outVersion));
	return res;
}

TelephonyResult TelBbmcGeneralHandler::CheckComVersion(bool *outMatches)
{
	TelephonyResult res;
	if (m_subscriberId < 0) {
		res.SetCode(kBbmcErrInvalidSubscriber);
		return res;
	}

	SceUInt32 match = 0;
	int ret = sceBbmcDLUpdaterCheckComVersion(m_subscriberId, &match);
	if (ret == 0)
		*outMatches = (match != 0);
	else
		res.SetCode(ret);
	return res;
}

TelephonyResult TelBbmcGeneralHandler::FetchComFirmVersion()
{
	TelephonyResult res;
	if (m_subscriberId < 0)
		return TelephonyResult(kTelErrNotAvailable);

	paf::string existing = m_sharedData->GetString(524313);
	if (existing.size() == 0 && sce_paf_strcmp(existing.c_str(), "") == 0) {
		char version[104];
		sce_paf_memset(version, 0, sizeof(version));
		if (sceBbmcGetComFirmVersion(m_subscriberId, version, sizeof(version)) != 0)
			return TelephonyResult(kTelErrBbmcDriver);
		m_sharedData->SetStringIfEmpty(524313, paf::string(version));
	}
	return res;
}

void TelBbmcGeneralHandler::SetDebugFlags(int flags)
{
	m_debugFlags = flags;
}

int TelBbmcGeneralHandler::CheckTemperatureStatus()
{
	return sceBbmcIsAbleToRunUnderCurrentTemp(m_subscriberId);
}

TelephonyResult TelBbmcGeneralHandler::SyncBarrier()
{
	TelephonyResult res;
	m_stateMutex.Lock();
	m_stateMutex.Unlock();
	return res;
}

bool TelBbmcGeneralHandler::CanProcessTimerRetry()
{
	return !TelBbmcSharedStatus::GetInstance()->GetFlag(TEL_BBMC_FLAG_SUSPENDING);
}

SceUInt32 TelBbmcGeneralHandler::GetFeatureId()
{
	return 1u;
}

SceUInt32 TelBbmcGeneralHandler::GetEventMask()
{
	return 0x0FFFFFFFu;
}

SceUInt32 TelBbmcGeneralHandler::GetSubscriberEvfBit()
{
	return 1u << GetFeatureId();
}

void TelBbmcGeneralHandler::PollNetworkInfoLocked()
{
	m_stateMutex.Lock();
	if ((m_validCacheMask & 1u) == 0) {
		m_stateMutex.Unlock();
		return;
	}

	sce_paf_memcpy(&m_prevNetworkInfo, &m_curNetworkInfo, sizeof(m_prevNetworkInfo));
	sceBbmcGetNetworkInfo(&m_curNetworkInfo);
	m_validCacheMask |= 4u;
	m_curNetworkInfo.serving.descriptionLength = 0;

	if (m_driverInfo.currentState != 7) {
		m_curNetworkInfo.signalLevel = -1;
		m_curNetworkInfo.signal.validMask &= ~1u;
		sce_paf_memset(&m_curNetworkInfo.signal.strengthCount, 0, 0x34u);
		m_curNetworkInfo.serving.validFlags &= 0xFAu;
	}

	validateNetworkInfo(&m_curNetworkInfo);

	if ((m_curNetworkInfo.signal.validMask & 1u) != 0 &&
	    m_curNetworkInfo.signal.strengthCount != 0) {
		for (int i = 0; i < m_curNetworkInfo.signal.strengthCount; ++i)
			LogU16(2, (SceUInt16)m_curNetworkInfo.signal.strengths[i].strength);
	}

	int changes = (m_curNetworkInfo.signalLevel != m_prevNetworkInfo.signalLevel) ? 1 : 0;
	if ((((m_curNetworkInfo.signal.validMask ^ m_prevNetworkInfo.signal.validMask) & 1u) != 0) ||
	    m_curNetworkInfo.signal.strengthCount != m_prevNetworkInfo.signal.strengthCount ||
	    m_curNetworkInfo.signal.strengths[0].radioInterface !=
		    m_prevNetworkInfo.signal.strengths[0].radioInterface) {
		++changes;
	}
	if ((((m_curNetworkInfo.serving.validFlags ^ m_prevNetworkInfo.serving.validFlags) & 1u) != 0) ||
	    m_curNetworkInfo.serving.roamingIndicator != m_prevNetworkInfo.serving.roamingIndicator) {
		++changes;
	}
	if ((((m_curNetworkInfo.serving.validFlags ^ m_prevNetworkInfo.serving.validFlags) & 4u) != 0) ||
	    m_curNetworkInfo.serving.mcc != m_prevNetworkInfo.serving.mcc ||
	    m_curNetworkInfo.serving.mnc != m_prevNetworkInfo.serving.mnc ||
	    m_curNetworkInfo.serving.descriptionLength != m_prevNetworkInfo.serving.descriptionLength ||
	    sce_paf_strncmp(m_curNetworkInfo.serving.description,
			    m_prevNetworkInfo.serving.description, 0x43u) != 0) {
		++changes;
	}
	if (m_curNetworkInfo.serving.registrationState != m_prevNetworkInfo.serving.registrationState)
		++changes;

	if (changes != 0)
		PushNotify(1089, 0);

	m_stateMutex.Unlock();
}

void TelBbmcGeneralHandler::ProcessTasks(SceUInt32 taskBits)
{
	bool fromFailure = false;
	if ((taskBits & 0x20000000u) != 0) {
		taskBits &= ~0x20000000u;
		fromFailure = true;
	}

	m_stateMutex.Lock();
	SceInt32 prevState = m_driverInfo.currentState;
	sceBbmcGetDriverInfo(m_subscriberId, &m_driverInfo);
	m_validCacheMask |= 1u;
	m_sharedData->SetInt(524296, (SceUInt32)m_driverInfo.currentState);
	m_sharedData->SetInt(524297, (SceUInt32)m_driverInfo.targetState);

	if (prevState != m_driverInfo.currentState) {
		LogTimestamp();
		LogU16(0, (SceUInt16)m_driverInfo.currentState);
		if (fromFailure && taskBits == 0)
			PushNotify(777, kTelErrStateMismatch);

		m_sharedData->RecordDriverState((SceUInt8)m_driverInfo.currentState);
		switch (m_driverInfo.currentState) {
		case 2:
			FetchComFirmVersion();
			break;
		case 4:
			if (!m_sharedData->GetBool(524293) &&
			    (SceUInt32)m_sharedData->GetInt(524311) <= 1u) {
				m_sharedData->SetBool(524292, true);
			}
			break;
		case 7:
			taskBits |= 2u;
			if (m_sharedData->IsRadioReady())
				PushNotify(769, 0);
			break;
		default:
			break;
		}

		if (prevState == 7 && m_driverInfo.currentState < 7)
			PushNotify(522, 0);

		SceInt32 cur = m_driverInfo.currentState;
		SceInt32 target = m_driverInfo.targetState;
		if (cur == 0 && target == 0)
			m_powerTransition = 1;
		else if (cur > target && target == 0)
			m_powerTransition = 4;
		else if (cur < target && cur < 2)
			m_powerTransition = 3;
		else
			m_powerTransition = 2;

		if (cur >= 2)
			TelBbmcSharedStatus::GetInstance()->SetPowerStatus(TEL_BBMC_POWER_READY);
		else
			m_sharedData->SetBool(524289, false);

		if (m_driverInfo.currentState >= 3) {
			m_sharedData->SetBool(524293, true);
			m_sharedData->SetBool(524289, true);
		}
		if (m_driverInfo.currentState < 5) {
			m_devInfoRequested = false;
			m_awaitingOnlineReady = true;
		}
	}

	if (m_awaitingOnlineReady && m_driverInfo.currentState >= 6) {
		if (m_sharedData->GetBool(524295) && m_sharedData->HasControlKeyStatus()) {
			m_awaitingOnlineReady = false;
			m_devInfoRequested = false;
			if (m_sharedData->GetInt(524310) == 0)
				PushNotify(517, 0);
		} else if (!m_devInfoRequested &&
			   m_sharedData->GetInt(524304) == 0 &&
			   m_sharedData->GetInt(524305) != 0) {
			if (m_sharedData->CheckSimCondition().GetCode() == 0) {
				m_devInfoRequested = true;
				PushNotify(519, 0);
			}
		}
	}
	m_stateMutex.Unlock();

	if ((taskBits & 0x10u) != 0) {
		taskBits |= 0x20u;
		SetTaskRetryBudget(0x20u, -1);
	}

	m_stateMutex.Lock();
	if ((m_driverInfo.currentState == 7 || m_driverInfo.currentState == 6) &&
	    m_activeSetupCount == 0) {
		if (m_driverInfo.currentState == 7) {
			if (m_lpmRequested && m_driverInfo.secondBootReply == 4u) {
				int ret = sceBbmcSetLPMMode(m_subscriberId, 1);
				LogResult(5, ret);
				if (ret < 0 && ret != kBbmcErrBusyOrSame)
					PushNotify(777, ret);
			}
		} else if (!m_lpmRequested &&
			   m_sharedData->IsRadioReady() &&
			   m_driverInfo.secondBootReply == 0u) {
			int ret = sceBbmcSetLPMMode(m_subscriberId, 0);
			LogResult(6, ret);
			if (ret < 0 && ret != kBbmcErrBusyOrSame)
				PushNotify(777, ret);
		}
	}

	if (m_forceStop && m_powerCommand != 1)
		m_powerCommand = 1;

	if (m_powerCommand == 1) {
		if (m_powerTransition == 2 || m_turnOffPending)
			taskBits |= 8u;
	} else if (m_powerCommand == 2 && m_powerTransition == 1) {
		if (m_powerError == 0 && !m_forceStop)
			taskBits |= 4u;
		else
			m_powerCommand = 0;
	}
	m_stateMutex.Unlock();

	if ((taskBits & 0x20u) != 0 && m_sharedData->GetInt(524306) == 1) {
		m_stateMutex.Lock();
		int ret = sceBbmcSetLPMMode(m_subscriberId, m_lpmRequested ? 1 : 0);
		LogResult(m_lpmRequested ? 5 : 6, ret);
		if (ret < 0 && ret != kBbmcErrBusyOrSame)
			ScheduleTaskRetry(0x20u);
		m_stateMutex.Unlock();
	}

	if ((taskBits & 2u) != 0)
		PollNetworkInfoLocked();

	if ((taskBits & 4u) != 0) {
		LogTimestamp();
		int ret = sceBbmcTurnOn(m_subscriberId);
		LogResult(3, ret);
		if (ret >= 0) {
			m_stateMutex.Lock();
			m_powerTransition = 3;
			TelBbmcSharedStatus::GetInstance()->SetPowerStatus(TEL_BBMC_POWER_STARTING);
			m_stateMutex.Unlock();
		}
	}

	if ((taskBits & 8u) != 0) {
		int ret = 0;
		if (m_powerTransition != 1) {
			LogTimestamp();
			ret = sceBbmcTurnOff(m_subscriberId);
			LogResult(4, ret);
			if (ret >= 0)
				m_powerTransition = 4;
		}
		m_stateMutex.Lock();
		m_turnOffPending = false;
		if (ret >= 0) {
			m_validCacheMask &= 1u;
			m_lpmRequested = true;
			m_sharedData->SetInt(524299, 0u);
		}
		m_stateMutex.Unlock();
	}

	if ((taskBits & 0x40u) != 0) {
		int ret = sceBbmcReserveOperationMode(m_subscriberId, m_operationMode);
		LogResult(1, ret);
		if (ret < 0)
			SignalSyncError(0x2000u, ret);
	}

	if ((taskBits & 0x80u) != 0) {
		int ret = sceBbmcSetupGetValueStart(m_subscriberId, m_getSetupKind);
		LogResult(7, ret);
		LogU16(7, (SceUInt16)m_getSetupKind);
		if (ret < 0)
			SignalSyncError(0x80u, ret);
	}

	if ((taskBits & 0x100u) != 0) {
		if (m_setSetupKind == 6u) {
			if (m_driverInfo.currentState != 7) {
				SignalSyncError(0x100u, 0);
			} else {
				int ret = sceBbmcSetupSetValue(
					m_subscriberId, 6u, &m_regParam, sizeof(m_regParam));
				LogResult(8, ret);
				LogU16(8, 6u);
				if (ret < 0)
					SignalSyncError(0x200u, ret);
			}
		} else {
			int ret = sceBbmcSetupSetValue(
				m_subscriberId, m_setSetupKind, m_setSetupBuffer, m_setSetupSize);
			LogResult(8, ret);
			LogU16(8, (SceUInt16)m_setSetupKind);
			if (ret < 0)
				SignalSyncError(0x200u, ret);
		}
	}

	if ((taskBits & 0x200u) != 0) {
		m_stateMutex.Lock();
		if (m_scanAbortCount <= 0) {
			sceBbmcNetworkScanDone(m_subscriberId, &m_scanInfo);
			int ret = sceBbmcNetworkScanStart(m_subscriberId);
			if (ret >= 0)
				m_scanState = 1;
			LogResult(9, ret);
			if (ret < 0) {
				m_scanState = 0;
				m_scanDoneRetries = 0;
				m_scanAbortCount = 0;
				m_scanInProgress = false;
				PushNotify(1064, ret);
			}
		} else {
			taskBits &= ~0x400u;
			if (m_scanActive) {
				m_scanState = 0;
				m_scanDoneRetries = 0;
				m_scanAbortCount = 0;
				m_scanInProgress = false;
				PushNotify(1064, kTelErrScanCancelled);
			}
		}
		m_stateMutex.Unlock();
	}

	if ((taskBits & 0x400u) != 0) {
		m_stateMutex.Lock();
		LogTimestamp();
		int ret = 0;
		if (m_scanState == 1)
			ret = sceBbmcNetworkScanAbort(m_subscriberId);
		LogResult(10, ret);
		m_stateMutex.Unlock();
	}

	if ((taskBits & 0x8000u) != 0) {
		m_stateMutex.Lock();
		LogTimestamp();
		int ret = 0;
		if (m_scanState == 2) {
			ret = sceBbmcNetworkScanDone(m_subscriberId, &m_scanInfo);
			if (ret >= 0) {
				if (m_scanResultEvent == 0x8000u) {
					m_scanResultValid = true;
				} else {
					m_scanResultValid = false;
					sce_paf_memset(&m_scanInfo, 0, sizeof(m_scanInfo));
				}
				m_scanState = 0;
			}
		}
		LogResult(11, ret);
		if (ret != 0) {
			if (m_scanDoneRetries <= 5) {
				++m_scanDoneRetries;
				m_pendingTasks |= 0x8000u;
			} else {
				m_scanState = 0;
				m_scanDoneRetries = 0;
				m_scanAbortCount = 0;
				m_scanInProgress = false;
				PushNotify(1064, ret);
			}
		} else {
			m_scanState = 0;
			m_scanDoneRetries = 0;
			m_scanAbortCount = 0;
			m_scanInProgress = false;
			PushNotify(m_scanResultValid ? 1063 : 1064, 0);
		}
		m_stateMutex.Unlock();
	}

	if ((taskBits & 0x4000u) != 0) {
		int temp = sceBbmcIsAbleToRunUnderCurrentTemp(m_subscriberId);
		if (temp < 0 || temp == 0) {
			m_sharedData->SetInt(524304, 1u);
			PushNotify(774, 0);
		} else {
			m_sharedData->SetInt(524304, 0u);
			PushNotify(775, 0);
		}
	}

	if ((taskBits & 0x2000u) != 0) {
		m_stateMutex.Lock();
		LogTimestamp();
		int ret = sceBbmcNetGetRejectCause(m_subscriberId, &m_rejectCause);
		LogResult(12, ret);
		if (ret >= 0) {
			LogU16(12, (SceUInt16)m_rejectCause.domain);
			LogU16(12, (SceUInt16)m_rejectCause.cause);
		}
		m_stateMutex.Unlock();
		if (ret >= 0)
			PushNotify(781, 0);
	}
}

void TelBbmcGeneralHandler::OnBroadcastFlags(SceUInt32 flags)
{
	(void)flags;
}

int TelBbmcGeneralHandler::HandleCallbackEvent(int notifyCount,
						SceUInt32 eventBits,
						SceUInt32 *outTaskBits)
{
	(void)notifyCount;
	SceUInt32 handled = 0;
	int simErr = kTelErrSimFailure;
	LogEventMask(eventBits);

	bool hadLowTemp = (eventBits & 0x200000u) != 0;
	bool hadNormalTemp = (eventBits & 0x400000u) != 0;

	if ((eventBits & 1u) != 0) {
		*outTaskBits |= 1u;
		handled |= 1u;
		m_sharedData->AddInt(524312, 1);
		TelBbmcSharedStatus::GetInstance()->SetPowerStatus(TEL_BBMC_POWER_FAILURE);

		m_stateMutex.Lock();
		m_powerCommand = 5;
		if (sceBbmcGetFailureInfo(&m_failureInfo) == 0) {
			LogTimestamp();
			LogU16(13, (SceUInt16)m_failureInfo.category);
			LogU16(13, (SceUInt16)m_failureInfo.stage);
			LogU32(13, m_failureInfo.detailCode);
			LogU32(13, m_failureInfo.errorCode);
		}
		if (m_sharedData->GetInt(524311) != 0 ||
		    (SceUInt32)m_sharedData->GetInt(524312) >= 3u ||
		    m_fatalNotified) {
			PushNotify(1025, (int)m_failureInfo.errorCode);
		}
		m_broadcastFlags |= 1u;
		m_stateMutex.Unlock();
	}

	if ((eventBits & 0x4000u) != 0) {
		handled |= 0x4000u;
		m_stateMutex.Lock();
		ResetState();
		m_stateMutex.Unlock();
		PushNotify(1089, 0);
		PushNotify(520, 0);
	}

	if ((eventBits & 2u) != 0) {
		handled |= 2u;
		*outTaskBits |= 1u;
	}
	if ((eventBits & 4u) != 0) {
		handled |= 4u;
		*outTaskBits |= 2u;
	}
	if ((eventBits & 0x400u) != 0) {
		simErr = kTelErrSimRemoved;
		handled |= 0x400u;
	}
	if ((eventBits & 0x800u) != 0) {
		simErr = kTelErrSimInvalid;
		handled |= 0x800u;
	}
	if ((eventBits & 8u) != 0) {
		m_stateMutex.Lock();
		m_powerError = 0;
		handled |= 8u;
		m_sharedData->AddInt(524311, 1);
		*outTaskBits |= 0x4000u;
		PushNotify(1030, 0);
		m_broadcastFlags |= 2u;
		m_stateMutex.Unlock();
	}
	if ((eventBits & 0x10u) != 0) {
		m_stateMutex.Lock();
		m_powerError = simErr;
		m_powerCommand = 1;
		handled |= 0x10u;
		PushNotify(1031, simErr);
		m_stateMutex.Unlock();
	}
	if ((eventBits & 0x20u) != 0) {
		m_stateMutex.Lock();
		m_powerTransition = 1;
		ResetState();
		m_broadcastFlags |= 4u;
		handled |= 0x20u;
		m_stateMutex.Unlock();
	}

	handled |= (eventBits & (0x40u | 0x80u | 0x100u | 0x200u | 0x1000u | 0x2000u));

	if ((eventBits & 0x8000u) != 0) {
		m_stateMutex.Lock();
		m_scanState = 2;
		m_scanResultEvent = 0x8000u;
		handled |= 0x8000u;
		if (m_scanActive)
			*outTaskBits |= 0x8000u;
		m_stateMutex.Unlock();
	}
	if ((eventBits & 0x10000u) != 0) {
		m_stateMutex.Lock();
		m_scanState = 2;
		m_scanResultEvent = 0x10000u;
		handled |= 0x10000u;
		if (m_scanActive)
			*outTaskBits |= 0x8000u;
		m_stateMutex.Unlock();
	}

	handled |= (eventBits & (0x20000u | 0x40000u));

	if ((eventBits & 0x80000u) != 0) {
		handled |= 0x80000u;
		TelBbmcSharedStatus::GetInstance()->SetFlag(0u, true);
		m_sharedData->SetInt(524304, 2u);
	}
	if ((eventBits & 0x100000u) != 0) {
		handled |= 0x100000u;
		TelBbmcSharedStatus::GetInstance()->SetFlag(0u, false);
		*outTaskBits |= 0x4000u;
		if (TelBbmcSharedStatus::GetInstance()->GetFlag(TEL_BBMC_FLAG_SMS_PENDING_SUSPEND)) {
			TelBbmcSharedStatus::GetInstance()->SetFlag(1u, false);
			PushNotify(261, 0);
		}
		if (TelBbmcSharedStatus::GetInstance()->GetFlag(2u)) {
			TelBbmcSharedStatus::GetInstance()->SetFlag(2u, false);
			PushNotify(1077, 0);
		}
	}

	if (hadLowTemp && hadNormalTemp) {
		handled |= 0x600000u;
		m_sharedData->SetInt(524304, 2u);
		*outTaskBits |= 0x4000u;
	} else {
		if (hadLowTemp) {
			handled |= 0x200000u;
			m_sharedData->SetInt(524304, 1u);
			PushNotify(774, 0);
		}
		if (hadNormalTemp) {
			handled |= 0x400000u;
			m_sharedData->SetInt(524304, 0u);
			PushNotify(775, 0);
		}
	}

	if ((eventBits & 0x800000u) != 0) {
		handled |= 0x800000u;
		m_sharedData->SetInt(524305, 0u);
		PushNotify(779, 0);
	}
	if ((eventBits & 0x1000000u) != 0) {
		handled |= 0x1000000u;
		m_sharedData->SetInt(524305, 1u);
		PushNotify(780, 0);
	}
	if ((eventBits & 0x2000000u) != 0) {
		handled |= 0x2000000u;
		*outTaskBits |= 0x2000u;
	}
	if ((eventBits & 0x4000000u) != 0) {
		handled |= 0x4000000u;
		m_sharedData->SetInt(524306, 1u);
		*outTaskBits |= 0x21u;
		SetTaskRetryBudget(0x20u, -1);
	}
	if ((eventBits & 0x8000000u) != 0) {
		handled |= 0x8000000u;
		m_sharedData->SetInt(524306, 0u);
		*outTaskBits |= 1u;
	}

	if (eventBits != handled)
		handled = eventBits;
	ClearAndSignalEvent(handled);
	return 0;
}

bool TelBbmcGeneralHandler::ShouldRetryResult(const TelephonyResult &res)
{
	(void)res;
	return false;
}

const char *TelBbmcGeneralHandler::GetLogTagName(int tagId) const
{
	switch (tagId) {
	case 0:  return "Drv";
	case 1:  return "ROpM";
	case 2:  return "RSSI";
	case 3:  return "ON";
	case 4:  return "OFF";
	case 5:  return "LPMON";
	case 6:  return "LPMOFF";
	case 7:  return "GetV";
	case 8:  return "SetV";
	case 9:  return "Scan";
	case 10: return "Abort";
	case 11: return "Done";
	case 12: return "Rej";
	case 13: return "Fail";
	default: return "";
	}
}

} /* namespace telephony */
