/*
 * tel_bbmc_adapter_loopback.cpp: Hardware-free loopback BBMC modem adapter,
 * state-machine core, and periodic thread for telephony_plugin
 * (3.650.011-CEX: 0x813D6B20..0x813D982B).
 */
#include "tel_bbmc_adapter.h"
#include "../sms_pdu_transcoder/tel_sms_pdu_transcoder.h"

#include <stdlib.h>
#include <string.h>

namespace telephony {

struct TelBbmcLoopbackSeqEntry {
	int delay;
	int actionCode;
	int actionValue;
};

static const char *s_loopbackPhoneNumber = "09012345678";
static TelPukCode s_loopbackDefaultPuk(paf::string("11111111"));
static paf::string s_loopbackDefaultImsi("001011234567890");
static TelBbmcLoopbackSeqEntry s_loopbackSeq[64];

static void appendLoopbackString(paf::string *dst, const paf::string &src)
{
	dst->append(src);
}

/* -------------------------------------------------------------------------- */
/* TelBbmcAdapterLoopbackCore (0x813D8478..0x813D9657)                        */
/* -------------------------------------------------------------------------- */

/* 0x813D8478 */
TelBbmcAdapterLoopbackCore::TelBbmcAdapterLoopbackCore()
	: m_notifyQueue("SceTelLoopbackNotifyQ", 32),
	  m_mutex("SceTelBbmcHandler", 0),
	  m_config(),
	  m_failBoot(false),
	  m_overheated(false),
	  m_overheatTicks(100),
	  m_currentState(0),
	  m_targetState(0),
	  m_pinEnabledState(0),
	  m_lpmDesired(0),
	  m_devInfoReady(false),
	  m_awaitingOnlineReady(true),
	  m_devInfoRequested(false)
{
	m_config.simInserted = true;
	m_config.pinStatus = 0;
	m_config.pinCode = "0000";
	m_config.pukCode = "11111111";
	m_config.pinRetries = 3;
	m_config.simLockState = 1;
	m_config.simBlockType = 0;
	m_config.initialCheckEnabled = 0;
	m_config.unlockCode = "00000000";
	m_config.unblockCode = "11111111";
	m_config.ckRetries = 10;

	m_notifyQueue.Activate();
}

/* 0x813D862E / 0x813D8726 */
TelBbmcAdapterLoopbackCore::~TelBbmcAdapterLoopbackCore()
{
	m_notifyQueue.Deactivate();
}

/* 0x813D8736 */
void TelBbmcAdapterLoopbackCore::ApplyConfig(const TelBbmcLoopbackConfig &config)
{
	m_config.simInserted = config.simInserted;
	m_config.pinStatus = config.pinStatus;
	m_config.pinCode = config.pinCode;
	m_config.pukCode = config.pukCode;
	m_config.pinRetries = config.pinRetries;
	m_config.simLockState = config.simLockState;
	m_config.simBlockType = config.simBlockType;
	m_config.initialCheckEnabled = config.initialCheckEnabled;
	m_config.unlockCode = config.unlockCode;
	m_config.unblockCode = config.unblockCode;
	m_config.ckRetries = config.ckRetries;
}

/* 0x813D8798 */
TelephonyResult TelBbmcAdapterLoopbackCore::PushEvent(int eventId, int eventArg)
{
	TelBbmcNotifyItem item;
	item.eventId = eventId;
	item.eventArg = eventArg;
	return m_notifyQueue.Push(item);
}

/* 0x813D87C8 */
void TelBbmcAdapterLoopbackCore::Step()
{
	m_mutex.Lock();

	int cur = m_currentState;
	if (cur != 7 && m_overheated) {
		if (m_overheatTicks > 0) {
			--m_overheatTicks;
			if (m_overheatTicks == 0) {
				m_overheated = false;
				TelBbmcNotifyItem item;
				item.eventId = TEL_BBMC_EVENT_TEMP_NORMAL;
				item.eventArg = 0;
				m_notifyQueue.Push(item);
				cur = m_currentState;
			}
		}
	}

	int target = m_targetState;
	if (cur != target) {
		int prev = cur;
		m_currentState = target;
		TelBbmcNotifyItem item;
		item.eventArg = 0;

		switch (target) {
		case 0:
			item.eventId = TEL_BBMC_EVENT_MODEM_FAILURE;
			m_notifyQueue.Push(item);
			m_pinEnabledState = 0;
			m_devInfoReady = false;
			break;
		case 1:
			item.eventId = TEL_BBMC_EVENT_MODEM_POWER_ON;
			m_notifyQueue.Push(item);
			m_targetState = 2;
			break;
		case 2:
			item.eventId = m_overheated ? TEL_BBMC_EVENT_TEMP_HIGH : TEL_BBMC_EVENT_TEMP_NORMAL;
			m_notifyQueue.Push(item);
			if (m_config.simInserted) {
				item.eventId = TEL_BBMC_EVENT_SIM_INSERTED;
				m_notifyQueue.Push(item);
				m_pinEnabledState = (m_config.pinStatus == 0) ? 2 : 1;
				switch (m_config.pinStatus) {
				case 0:
				case 4:
					item.eventId = TEL_BBMC_EVENT_SIM_READY;
					m_notifyQueue.Push(item);
					m_targetState = 3;
					break;
				case 1:
					item.eventId = TEL_BBMC_EVENT_PUK_REQUIRED;
					m_notifyQueue.Push(item);
					break;
				case 2:
					item.eventId = TEL_BBMC_EVENT_PIN_REQUIRED;
					m_notifyQueue.Push(item);
					break;
				case 3:
					item.eventId = TEL_BBMC_EVENT_SIM_BLOCKED;
					m_notifyQueue.Push(item);
					break;
				default:
					break;
				}
				if (prev == 1) {
					item.eventId = TEL_BBMC_EVENT_PIN_STATUS_INIT;
					m_notifyQueue.Push(item);
				}
			} else {
				item.eventId = TEL_BBMC_EVENT_SIM_REMOVED;
				m_notifyQueue.Push(item);
				m_targetState = 4;
			}
			break;
		case 3:
		case 4:
			if (m_config.simLockState == 3) {
				item.eventId = TEL_BBMC_EVENT_SIM_PERMANENT_LOCKED;
				m_notifyQueue.Push(item);
			} else if (m_config.simBlockType != 0) {
				item.eventId = TEL_BBMC_EVENT_SIM_LOCKED;
				m_notifyQueue.Push(item);
			} else if (target == 3) {
				m_targetState = 5;
			}
			item.eventId = TEL_BBMC_EVENT_CK_STATUS_UPDATED;
			m_notifyQueue.Push(item);
			break;
		case 5:
			m_targetState = 6;
			break;
		case 7:
			item.eventId = TEL_BBMC_EVENT_ENTER_ONLINE;
			m_notifyQueue.Push(item);
			break;
		default:
			break;
		}

		cur = m_currentState;
		if (prev == 7 && cur < 7) {
			item.eventId = TEL_BBMC_EVENT_LEAVE_ONLINE;
			m_notifyQueue.Push(item);
			cur = m_currentState;
		}
		if (cur < 5) {
			m_awaitingOnlineReady = true;
			m_devInfoRequested = false;
		}
	}

	if (m_awaitingOnlineReady && cur >= 5) {
		TelBbmcNotifyItem item;
		item.eventArg = 0;
		if (m_devInfoReady) {
			m_devInfoRequested = false;
			m_awaitingOnlineReady = false;
			item.eventId = TEL_BBMC_EVENT_MODEM_ONLINE_READY;
			m_notifyQueue.Push(item);
			cur = m_currentState;
		} else if (!m_devInfoRequested) {
			m_devInfoRequested = true;
			item.eventId = TEL_BBMC_EVENT_DEVINFO_NEEDED;
			m_notifyQueue.Push(item);
			cur = m_currentState;
		}
	}

	if (cur == 7) {
		if (m_lpmDesired != 2)
			m_targetState = 6;
	} else if (cur == 6 && m_lpmDesired == 2 && m_devInfoReady) {
		m_targetState = 7;
	}

	m_mutex.Unlock();
}

/* 0x813D8B9C */
void TelBbmcAdapterLoopbackCore::InjectSequenceEvent(int actionCode, int actionValue)
{
	m_mutex.Lock();
	TelBbmcNotifyItem item;
	item.eventArg = 0;

	switch (actionCode) {
	case 1:
		m_targetState = 0;
		break;
	case 2:
		if (m_overheated) {
			m_overheatTicks = actionValue;
		} else {
			m_overheatTicks = actionValue;
			m_overheated = true;
			item.eventId = TEL_BBMC_EVENT_TEMP_HIGH;
			m_notifyQueue.Push(item);
		}
		break;
	case 3:
		if (m_overheated)
			m_overheatTicks = 1;
		break;
	case 4:
		if (m_config.simInserted) {
			m_config.simInserted = false;
			m_targetState = 2;
		}
		break;
	case 5:
		if (!m_config.simInserted) {
			m_config.simInserted = true;
			m_targetState = 2;
		}
		break;
	case 6:
		item.eventId = TEL_BBMC_EVENT_VOLTAGE_LOW;
		m_notifyQueue.Push(item);
		break;
	case 7:
		item.eventId = TEL_BBMC_EVENT_VOLTAGE_NORMAL;
		m_notifyQueue.Push(item);
		break;
	default:
		break;
	}
	m_mutex.Unlock();
}

/* 0x813D8CB2 */
TelephonyResult TelBbmcAdapterLoopbackCore::PopEvent(TelBbmcNotifyItem *outItem)
{
	if (!m_notifyQueue.Pop(outItem))
		return TelephonyResult((int)0x80102803u);
	return TelephonyResult();
}

/* 0x813D8CDE */
__attribute__((noinline)) TelephonyResult TelBbmcAdapterLoopbackCore::TurnOn()
{
	TelephonyResult res;
	int nextState = m_failBoot ? 0 : 1;
	m_mutex.Lock();
	m_targetState = nextState;
	m_mutex.Unlock();
	return res;
}

/* 0x813D8D08 */
TelephonyResult TelBbmcAdapterLoopbackCore::TurnOff()
{
	m_mutex.Lock();
	m_failBoot = false;
	m_currentState = 0;
	m_targetState = 0;
	TelBbmcNotifyItem item;
	item.eventId = TEL_BBMC_EVENT_MODEM_POWER_OFF;
	item.eventArg = 0;
	m_notifyQueue.Push(item);
	m_mutex.Unlock();
	return TelephonyResult();
}

/* 0x813D8D6C */
__attribute__((noinline)) TelephonyResult TelBbmcAdapterLoopbackCore::SetLowPowerMode(bool enableLpm)
{
	TelephonyResult res;
	m_mutex.Lock();
	int target = m_targetState;
	if (enableLpm) {
		m_lpmDesired = 1;
		if (target == 7)
			m_targetState = 6;
	} else {
		m_lpmDesired = 2;
		if (target == 6)
			m_targetState = 7;
	}
	m_mutex.Unlock();
	return res;
}

/* 0x813D8DB2 */
int TelBbmcAdapterLoopbackCore::GetCurrentState()
{
	m_mutex.Lock();
	int st = m_currentState;
	m_mutex.Unlock();
	return st;
}

/* 0x813D8DCE */
TelephonyResult TelBbmcAdapterLoopbackCore::VerifyPin(const TelPinCode &pin, bool silent)
{
	m_mutex.Lock();
	int st = m_currentState;
	m_mutex.Unlock();
	if (st < 2)
		return TelephonyResult((int)0x80102823u);

	m_mutex.Lock();
	int ps = m_config.pinStatus;
	if (ps == 1 || ps == 3) {
		m_mutex.Unlock();
		return TelephonyResult((int)0x80102823u);
	}

	TelephonyResult res;
	const char *inPin = pin.GetCode().c_str();
	const char *curPin = m_config.pinCode.c_str();
	if (*curPin == *inPin && sce_paf_strcmp(curPin, inPin) == 0) {
		m_config.pinStatus = 4;
		m_config.pinRetries = 3;
		if (m_currentState == 2)
			m_targetState = 3;
		if (!silent) {
			TelBbmcNotifyItem item;
			item.eventId = TEL_BBMC_EVENT_PIN_VERIFY_OK;
			item.eventArg = 0;
			m_notifyQueue.Push(item);
		}
	} else {
		--m_config.pinRetries;
		if (m_config.pinRetries == 0) {
			m_config.pinStatus = 1;
			m_config.pinRetries = 10;
			m_targetState = 2;
		}
		TelBbmcNotifyItem item;
		item.eventId = TEL_BBMC_EVENT_PIN_VERIFY_FAIL;
		item.eventArg = (int)0x80102825u;
		m_notifyQueue.Push(item);
		res = TelephonyResult((int)0x80102825u);
	}
	m_mutex.Unlock();
	return res;
}

/* 0x813D8F12 */
TelephonyResult TelBbmcAdapterLoopbackCore::UnblockPin(const TelPukCode &puk,
						       const TelPinCode &newPin)
{
	m_mutex.Lock();
	int st = m_currentState;
	m_mutex.Unlock();
	if (st < 2)
		return TelephonyResult((int)0x80102823u);

	m_mutex.Lock();
	if (m_config.pinStatus != 1) {
		m_mutex.Unlock();
		return TelephonyResult((int)0x80102823u);
	}

	TelephonyResult res;
	const char *inPuk = puk.GetCode().c_str();
	const char *curPuk = m_config.pukCode.c_str();
	if (*curPuk == *inPuk && sce_paf_strcmp(curPuk, inPuk) == 0) {
		m_config.pinStatus = 2;
		m_config.pinRetries = 3;
		m_config.pinCode = newPin.GetCode();
		TelBbmcNotifyItem item;
		item.eventId = TEL_BBMC_EVENT_PIN_REQUIRED;
		item.eventArg = 0;
		m_notifyQueue.Push(item);
	} else {
		--m_config.pinRetries;
		if (m_config.pinRetries == 0) {
			m_config.pinStatus = 3;
			TelBbmcNotifyItem item;
			item.eventId = TEL_BBMC_EVENT_SIM_BLOCKED;
			item.eventArg = 0;
			m_notifyQueue.Push(item);
		}
		TelBbmcNotifyItem item;
		item.eventId = TEL_BBMC_EVENT_PUK_UNBLOCK_FAIL;
		item.eventArg = (int)0x80102826u;
		m_notifyQueue.Push(item);
		res = TelephonyResult((int)0x80102826u);
	}
	m_mutex.Unlock();
	return res;
}

/* 0x813D905E */
TelephonyResult TelBbmcAdapterLoopbackCore::GetPinStatus(int *outStatus)
{
	m_mutex.Lock();
	int st = m_currentState;
	m_mutex.Unlock();
	if (st < 2)
		return TelephonyResult((int)0x80102822u);

	m_mutex.Lock();
	*outStatus = m_config.pinStatus;
	m_mutex.Unlock();
	return TelephonyResult();
}

/* 0x813D90AC */
TelephonyResult TelBbmcAdapterLoopbackCore::ChangePin(const TelPinCode &oldPin,
						      const TelPinCode &newPin)
{
	TelephonyResult res = VerifyPin(oldPin, true);
	if (res.GetCode() == 0) {
		m_mutex.Lock();
		m_config.pinCode = newPin.GetCode();
		m_config.pinRetries = 3;
		m_mutex.Unlock();
	}
	return res;
}

/* 0x813D912C */
TelephonyResult TelBbmcAdapterLoopbackCore::GetPinEnabled(bool *outEnabled)
{
	m_mutex.Lock();
	int st = m_currentState;
	m_mutex.Unlock();
	if (st < 2)
		return TelephonyResult((int)0x80102822u);

	m_mutex.Lock();
	int ps = m_config.pinStatus;
	m_mutex.Unlock();

	if (ps == 3) {
		*outEnabled = true;
		return TelephonyResult((int)0x8010282Du);
	}

	TelephonyResult res;
	m_mutex.Lock();
	if (m_pinEnabledState == 1) {
		*outEnabled = true;
	} else if (m_pinEnabledState == 2) {
		*outEnabled = false;
	} else {
		*outEnabled = true;
		res = TelephonyResult((int)0x8010282Du);
	}
	m_mutex.Unlock();
	return res;
}

/* 0x813D920A */
TelephonyResult TelBbmcAdapterLoopbackCore::SetPinEnabled(const bool *enable,
							  const TelPinCode &pin)
{
	TelephonyResult res = VerifyPin(pin, true);
	if (res.GetCode() != 0)
		return res;

	bool curEnabled = false;
	res = GetPinEnabled(&curEnabled);
	if (res.GetCode() == 0 && curEnabled != *enable) {
		m_mutex.Lock();
		int nextState = 1;
		if (!*enable) {
			m_config.pinStatus = 0;
			nextState = 2;
		}
		m_pinEnabledState = nextState;
		m_mutex.Unlock();
	}
	return res;
}

/* 0x813D92B4 */
TelephonyResult TelBbmcAdapterLoopbackCore::GetPinRetryCount(SceUInt16 *outRetries)
{
	m_mutex.Lock();
	*outRetries = static_cast<SceUInt16>(m_config.pinRetries);
	m_mutex.Unlock();
	return TelephonyResult();
}

/* 0x813D92D6 */
TelephonyResult TelBbmcAdapterLoopbackCore::CheckSimCondition()
{
	TelephonyResult res;
	m_mutex.Lock();
	if (m_currentState <= 0)
		res = TelephonyResult((int)0x80102822u);
	else if (!m_config.simInserted)
		res = TelephonyResult((int)0x80102827u);
	m_mutex.Unlock();
	return res;
}

/* 0x813D931E */
TelephonyResult TelBbmcAdapterLoopbackCore::GetControlKeyState(int *outState)
{
	m_mutex.Lock();
	*outState = m_config.simLockState;
	m_mutex.Unlock();
	return TelephonyResult();
}

/* 0x813D9340 */
TelephonyResult TelBbmcAdapterLoopbackCore::GetControlKeyBlockType(int *outBlockType)
{
	TelephonyResult res;
	m_mutex.Lock();
	if (m_config.pinStatus == 4 || m_config.pinStatus == 0)
		*outBlockType = m_config.simBlockType;
	else
		res = TelephonyResult((int)0x80102822u);
	m_mutex.Unlock();
	return res;
}

/* 0x813D9384 */
TelephonyResult TelBbmcAdapterLoopbackCore::GetControlKeyRetries(int *outRetries)
{
	m_mutex.Lock();
	*outRetries = m_config.ckRetries;
	m_mutex.Unlock();
	return TelephonyResult();
}

/* 0x813D93A6 */
TelephonyResult TelBbmcAdapterLoopbackCore::DepersonalizeControlKey(const TelControlKey &key)
{
	m_mutex.Lock();
	int st = m_currentState;
	m_mutex.Unlock();
	if (st < 3)
		return TelephonyResult((int)0x80102823u);

	m_mutex.Lock();
	int lockState = m_config.simLockState;
	if (lockState == 0 || (lockState > 1 && lockState <= 3)) {
		m_mutex.Unlock();
		return TelephonyResult((int)0x80102823u);
	}

	TelephonyResult res;
	const char *inKey = key.GetKey().c_str();
	const char *curKey = m_config.unlockCode.c_str();
	if (*curKey == *inKey && sce_paf_strcmp(curKey, inKey) == 0) {
		m_config.simLockState = 0;
		m_config.simBlockType = 0;
		m_config.ckRetries = 10;
		if (m_currentState == 3)
			m_targetState = 5;
	} else {
		--m_config.ckRetries;
		if (m_config.ckRetries == 0) {
			m_config.simLockState = 2;
			m_config.ckRetries = 32;
			if (m_config.simBlockType == 0) {
				m_config.simBlockType = 1;
				TelBbmcNotifyItem item;
				item.eventId = TEL_BBMC_EVENT_SIM_LOCKED;
				item.eventArg = 0;
				m_notifyQueue.Push(item);
			}
			m_targetState = m_config.simInserted ? 3 : 4;
		}
		res = TelephonyResult((int)0x80102834u);
	}

	TelBbmcNotifyItem item;
	item.eventId = TEL_BBMC_EVENT_CK_STATUS_UPDATED;
	item.eventArg = 0;
	m_notifyQueue.Push(item);
	m_mutex.Unlock();
	return res;
}

/* 0x813D94FA */
TelephonyResult TelBbmcAdapterLoopbackCore::UnblockControlKey(const TelControlKey &key)
{
	m_mutex.Lock();
	int st = m_currentState;
	m_mutex.Unlock();
	if (st < 3)
		return TelephonyResult((int)0x80102823u);

	m_mutex.Lock();
	int lockState = m_config.simLockState;
	if (lockState == 0 || lockState == 1 || lockState == 3) {
		m_mutex.Unlock();
		return TelephonyResult((int)0x80102823u);
	}

	TelephonyResult res;
	const char *inKey = key.GetKey().c_str();
	const char *curKey = m_config.unblockCode.c_str();
	if (*curKey == *inKey && sce_paf_strcmp(curKey, inKey) == 0) {
		m_config.simLockState = 0;
		m_config.simBlockType = 0;
		m_config.ckRetries = 10;
		if (m_currentState == 3)
			m_targetState = 5;
	} else {
		--m_config.ckRetries;
		if (m_config.ckRetries == 0) {
			m_config.simLockState = 3;
			m_targetState = m_config.simInserted ? 3 : 4;
			TelBbmcNotifyItem item;
			item.eventId = TEL_BBMC_EVENT_SIM_PERMANENT_LOCKED;
			item.eventArg = 0;
			m_notifyQueue.Push(item);
		}
		res = TelephonyResult((int)0x80102834u);
	}

	TelBbmcNotifyItem item;
	item.eventId = TEL_BBMC_EVENT_CK_STATUS_UPDATED;
	item.eventArg = 0;
	m_notifyQueue.Push(item);
	m_mutex.Unlock();
	return res;
}

/* 0x813D963C */
void TelBbmcAdapterLoopbackCore::MarkDeviceInfoReady()
{
	m_mutex.Lock();
	m_devInfoReady = true;
	m_mutex.Unlock();
}

/* -------------------------------------------------------------------------- */
/* TelBbmcAdapterPeriodicThread (0x813D965C..0x813D982B)                      */
/* -------------------------------------------------------------------------- */

/* 0x813D965C */
TelBbmcAdapterPeriodicThread::TelBbmcAdapterPeriodicThread(const char *name, SceSize stackSize)
	: TelThread(name, 0x1000010E, stackSize),
	  m_core(NULL),
	  m_autoRecvSms(false)
{
}

/* 0x813D9684 / 0x813D96A0 */
TelBbmcAdapterPeriodicThread::~TelBbmcAdapterPeriodicThread()
{
}

/* 0x813D96C0 */
void TelBbmcAdapterPeriodicThread::StartPeriodic(TelMessageThread *targetThread,
						 TelBbmcAdapterLoopbackCore *core,
						 bool autoRecvSms)
{
	m_core = core;
	m_autoRecvSms = autoRecvSms;
	StartThread(targetThread);
}

/* 0x813D96FA */
int TelBbmcAdapterPeriodicThread::Run(void *userArg)
{
	TelMessageThread *target = static_cast<TelMessageThread *>(userArg);
	int periodicArg = 0;
	int periodicTicks = 0;
	int smsTicks = 0;

	while (IsThreadCanceled() != 1) {
		m_core->Step();

		TelBbmcNotifyItem item;
		while (m_core->PopEvent(&item).GetCode() == 0) {
			TelEventInfo ev(item.eventId, item.eventArg, -1);
			target->PostMessage(ev);
		}

		if (periodicTicks >= 10) {
			TelEventInfo ev(TEL_BBMC_EVENT_LOOPBACK_PERIODIC, periodicArg, -1);
			target->PostMessage(ev);
			periodicTicks = 0;
			++periodicArg;
		} else {
			++periodicTicks;
		}

		if (m_autoRecvSms) {
			if (smsTicks > 100) {
				TelEventInfo ev(TEL_BBMC_EVENT_LOOPBACK_AUTO_SMS, -1, -1);
				target->PostMessage(ev);
				smsTicks = 0;
			}
			++smsTicks;
		}

		SleepMs(100);
	}
	return 0;
}

/* -------------------------------------------------------------------------- */
/* TelBbmcAdapterLoopback (0x813D6B20..0x813D8477)                            */
/* -------------------------------------------------------------------------- */

/* 0x813D6B20 */
TelBbmcAdapterLoopback::TelBbmcAdapterLoopback()
	: TelBbmcAdapterInterface(),
	  TelMessageThread("SceTelBbmcAdapterLoopback", 0x1000010E, 0x4000),
	  m_core(),
	  m_smsInbox(),
	  m_periodicThread("SceTelBbmcLoopbackPeriodic", 0x4000),
	  m_signalLevel(0),
	  m_networkType(0),
	  m_roamingState(0),
	  m_bearerType(0),
	  m_simInserted(true),
	  m_mcc(1),
	  m_mnc(1),
	  m_pduGenerator(NULL),
	  m_autoRecvSms(false),
	  m_unusedCounter(0),
	  m_unusedFlag(0),
	  m_seqIndex(-1),
	  m_seqCount(0),
	  m_seqCountdown(0),
	  m_seqScale(0),
	  m_registrationState(1)
{
}

/* 0x813D6C28 / 0x813D6CCC */
TelBbmcAdapterLoopback::~TelBbmcAdapterLoopback()
{
}

/* 0x813D6CDC */
TelephonyResult TelBbmcAdapterLoopback::Initialize()
{
	TelephonyResult res = TelBbmcSharedData::Initialize();
	if (res.GetCode() != 0)
		return res;

	TelBbmcLoopbackConfig cfg;
	cfg.simInserted = true;
	cfg.pinStatus = 0;
	cfg.pinCode = "0000";
	cfg.pukCode = "11111111";
	cfg.pinRetries = 3;
	cfg.simLockState = 1;
	cfg.simBlockType = 0;
	cfg.initialCheckEnabled = 0;
	cfg.unlockCode = "00000000";
	cfg.unblockCode = "11111111";
	cfg.ckRetries = 10;

	IniFileProcessor ini;
	IniConfig iniCfg;
	ini.initialize(&iniCfg);

	char key[256];
	char val[256];
	sce_paf_memset(key, 0, sizeof(key));
	sce_paf_memset(val, 0, sizeof(val));

	int seqCount = 0;
	if (ini.open("vs0:vsh/shell/telephony/tel_config.ini", "r", 0) == 0) {
		while (ini.next(key, val, sizeof(key)) == 0) {
			m_core.ApplyConfig(cfg);
			char partA[256];
			char partB[256];
			sce_paf_memset(partA, 0, sizeof(partA));
			sce_paf_memset(partB, 0, sizeof(partB));

			if (sce_paf_strncmp(key, "BBMC_LOOPBACK_AUTO_RECV", 0x18) == 0) {
				bool enable = (res.GetCode() == 0) && (sce_paf_atoi(val) == 1);
				m_autoRecvSms = enable;
				if (enable) {
					sce_paf_printf_dummy();
					res = TelSmsPduGeneratorFactory::Create(1, &m_pduGenerator);
				}
			} else if (sce_paf_strncmp(key, "BBMC_LOOPBACK_PIN_STATUS", 0x19) == 0) {
				cfg.pinStatus = sce_paf_atoi(val);
			} else if (sce_paf_strncmp(key, "BBMC_LOOPBACK_SIM_LOCK_STATE", 0x1D) == 0) {
				cfg.simLockState = sce_paf_atoi(val);
			} else if (sce_paf_strncmp(key, "BBMC_LOOPBACK_SIM_BLOCK_TYPE", 0x1D) == 0) {
				cfg.simBlockType = sce_paf_atoi(val);
			} else if (sce_paf_strncmp(key, "INITIAL_CHECK_ENABLED", 0x16) == 0) {
				cfg.initialCheckEnabled = sce_paf_atoi(val);
			} else if (sce_paf_strncmp(key, "BBMC_LOOPBACK_PIN_CODE", 0x17) == 0) {
				cfg.pinCode = val;
			} else if (sce_paf_strncmp(key, "BBMC_LOOPBACK_PUK_CODE", 0x17) == 0) {
				cfg.pukCode = val;
			} else if (sce_paf_strncmp(key, "BBMC_LOOPBACK_PIN_REMAIN", 0x19) == 0) {
				cfg.pinRetries = sce_paf_atoi(val);
			} else if (sce_paf_strncmp(key, "BBMC_LOOPBACK_UNLOCK_CODE", 0x1A) == 0) {
				cfg.unlockCode = val;
			} else if (sce_paf_strncmp(key, "BBMC_LOOPBACK_UNBLOCK_CODE", 0x1B) == 0) {
				cfg.unblockCode = val;
			} else if (sce_paf_strncmp(key, "BBMC_LOOPBACK_SEQ", 0x12) == 0) {
				int i = 0;
				while (i < 256 && val[i] != ',') {
					partA[i] = val[i];
					++i;
				}
				if (i == 256) {
					s_loopbackSeq[seqCount].delay = 0;
				} else {
					int delay = sce_paf_atoi(partA);
					s_loopbackSeq[seqCount].delay = (delay < 0) ? 0 : delay;
					int j = 0;
					++i;
					while (i < 256 && j < 256 && val[i] != '\0') {
						partB[j++] = val[i++];
					}
					s_loopbackSeq[seqCount].actionCode = (j == 256) ? 0 : sce_paf_atoi(partB);
				}
				++seqCount;
			}
		}
	}

	ini.close();
	ini.terminate();

	m_seqIndex = 0;
	m_seqScale = 1;
	m_seqCount = seqCount;
	m_seqCountdown = s_loopbackSeq[0].delay;
	TelMessageThread::StartThread(NULL);
	m_periodicThread.StartPeriodic(this, &m_core, m_autoRecvSms);
	return res;
}

/* 0x813D71DE */
TelephonyResult TelBbmcAdapterLoopback::Terminate()
{
	m_periodicThread.StopThread();
	TelMessageThread::StopThread();
	if (m_autoRecvSms && m_pduGenerator != NULL) {
		delete m_pduGenerator;
		m_pduGenerator = NULL;
	}
	return TelBbmcSharedData::Terminate();
}

/* 0x813D725A */
TelephonyResult TelBbmcAdapterLoopback::TurnOnDefault()
{
	m_core.SetLowPowerMode(false);
	return m_core.TurnOn();
}

/* 0x813D725A */
TelephonyResult TelBbmcAdapterLoopback::TurnOn(bool lpmEnabled)
{
	m_core.SetLowPowerMode(lpmEnabled);
	return m_core.TurnOn();
}

/* 0x813D729C */
TelephonyResult TelBbmcAdapterLoopback::TurnOff(bool forceStop)
{
	(void)forceStop;
	return m_core.TurnOff();
}

/* 0x813D72A6 */
TelephonyResult TelBbmcAdapterLoopback::VerifyPin(const TelPinCode &pin)
{
	return m_core.VerifyPin(pin, false);
}

/* 0x813D72F4 */
TelephonyResult TelBbmcAdapterLoopback::UnblockPin(const TelPukCode &puk, const TelPinCode &newPin)
{
	return m_core.UnblockPin(puk, newPin);
}

/* 0x813D7346 */
TelephonyResult TelBbmcAdapterLoopback::GetPinStatus(int *outStatus)
{
	return m_core.GetPinStatus(outStatus);
}

/* 0x813D7392 */
TelephonyResult TelBbmcAdapterLoopback::GetPhoneNumber(TelPhoneNumber *outNumber)
{
	TelephonyResult res;
	outNumber->SetDigits(s_loopbackPhoneNumber);
	return res;
}

/* 0x813D73AC */
TelephonyResult TelBbmcAdapterLoopback::SetLowPowerModeSync(bool enableLpm)
{
	return m_core.SetLowPowerMode(enableLpm);
}

/* 0x813D73AC */
TelephonyResult TelBbmcAdapterLoopback::SetLowPowerModeAsync(bool enableLpm)
{
	return m_core.SetLowPowerMode(enableLpm);
}

/* 0x813D73F8 */
TelephonyResult TelBbmcAdapterLoopback::ChangePin(const TelPinCode &oldPin, const TelPinCode &newPin)
{
	return m_core.ChangePin(oldPin, newPin);
}

/* 0x813D744A */
TelephonyResult TelBbmcAdapterLoopback::SetPinEnabled(const bool *enable, const TelPinCode &pin)
{
	return m_core.SetPinEnabled(enable, pin);
}

/* 0x813D749C */
TelephonyResult TelBbmcAdapterLoopback::GetPinEnabled(bool *outEnabled)
{
	return m_core.GetPinEnabled(outEnabled);
}

/* 0x813D7792 */
TelephonyResult TelBbmcAdapterLoopback::SendSms(const TelSmsProtocolDataUnit &pdu)
{
	SceUInt8 buf[256];
	pdu.GetBytes(buf, sizeof(buf));
	m_smsInbox.push_back(pdu);
	TelEventInfo ev(TEL_BBMC_EVENT_SMS_RECEIVED, -1, -1);
	ForwardEvent(ev);
	return TelephonyResult();
}

/* 0x813D77FE */
TelephonyResult TelBbmcAdapterLoopback::ReadSms(TelSmsProtocolDataUnit *outPdu, SceUInt32 *outIndex)
{
	TelephonyResult res;
	if (m_smsInbox.size() == 0) {
		res = TelephonyResult((int)0x80102803u);
		return res;
	}

	*outPdu = m_smsInbox.front();
	m_smsInbox.pop_front();

	TelPhoneNumber sender("00000000000");
	TelPhoneNumber dest;
	TelSmsProtocolDataUnit tempPdu(*outPdu);
	telConvertSubmitPduToLoopbackDeliver(sender, &tempPdu, &dest);
	telConvertSubmitPduToLoopbackDeliver(dest, outPdu, &sender);

	*outIndex = 0;
	return res;
}

/* 0x813D7968 */
TelephonyResult TelBbmcAdapterLoopback::DeleteSms(const SceUInt32 *memoryIndex)
{
	(void)memoryIndex;
	return TelephonyResult();
}

/* 0x813D7968 */
TelephonyResult TelBbmcAdapterLoopback::GetPinRetryCount(SceUInt16 *outRetries)
{
	return m_core.GetPinRetryCount(outRetries);
}

/* 0x813D79B4 */
TelephonyResult TelBbmcAdapterLoopback::GetSignalLevel(TelAntennaLevelThreshold *outLevel)
{
	TelephonyResult res;
	outLevel->SetThreshold(m_signalLevel);
	return res;
}

/* 0x813D79F2 */
TelephonyResult TelBbmcAdapterLoopback::GetNetworkInfo(TelNetworkInfo *outInfo)
{
	TelephonyResult res;
	outInfo->SetNetworkType(m_networkType);
	outInfo->SetRegistrationState(m_registrationState);
	outInfo->SetPlmnCodes(m_mcc, m_mnc);
	outInfo->SetSignalRssi(m_signalLevel != 0 ? 2 : 0);
	outInfo->SetSignalLevel(m_signalLevel);
	outInfo->SetRoamingState(m_roamingState);
	outInfo->SetOperatorName(paf::string(""));
	return res;
}

/* 0x813D7AE2 */
TelephonyResult TelBbmcAdapterLoopback::GetRoamingInfo(TelRoamingInfo *outRoaming)
{
	TelephonyResult res;
	outRoaming->SetState(m_roamingState);
	return res;
}

/* 0x813D7B20 */
TelephonyResult TelBbmcAdapterLoopback::GetServingPlmn(TelephonyPlmn *outPlmn)
{
	outPlmn->SetMccMnc(m_mcc, m_mnc);
	return TelephonyResult();
}

/* 0x813D7B3A */
TelephonyResult TelBbmcAdapterLoopback::SetApnCredentials(const TelephonyOperator &credentials)
{
	(void)credentials;
	return TelephonyResult();
}

/* 0x813D7B3A */
TelephonyResult TelBbmcAdapterLoopback::GetImsi(TelImeiInfo *outImsi)
{
	outImsi->SetImei(paf::string("001011234567890"));
	return TelephonyResult();
}

/* 0x813D7B7A */
TelephonyResult TelBbmcAdapterLoopback::StartNetworkScan()
{
	return m_core.PushEvent(TEL_BBMC_EVENT_NET_SCAN_DONE, 0);
}

/* 0x813D7BBA */
TelephonyResult TelBbmcAdapterLoopback::GetNetworkScanResult(TelNetScanInfoList *outList)
{
	(void)outList;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::AbortNetworkScan()
{
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::RegisterNetworkManual(const TelephonyPlmn &plmn,
							      int radioCapability)
{
	(void)plmn;
	(void)radioCapability;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::RegisterNetworkAuto()
{
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::SetRssiThresholds(const paf::vector<int> &thresholds)
{
	(void)thresholds;
	return TelephonyResult();
}

/* 0x813D7BBA */
TelephonyResult TelBbmcAdapterLoopback::GetImei(paf::string *outImei)
{
	*outImei = "012345678901234";
	return TelephonyResult();
}

/* 0x813D7BDC */
TelephonyResult TelBbmcAdapterLoopback::GetIccid(paf::string *outIccid)
{
	*outIccid = "01234567890123456789";
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::GetHomePlmn(TelephonyPlmn *outPlmn)
{
	outPlmn->SetMccMnc(m_mcc, m_mnc);
	return TelephonyResult();
}

/* 0x813D7C00 */
TelephonyResult TelBbmcAdapterLoopback::CheckSimCondition()
{
	return m_core.CheckSimCondition();
}

/* 0x813D7C40 */
TelephonyResult TelBbmcAdapterLoopback::GetControlKeyState(int *outState)
{
	return m_core.GetControlKeyState(outState);
}

/* 0x813D7C4A */
TelephonyResult TelBbmcAdapterLoopback::GetControlKeyBlockType(int *outBlockType)
{
	return m_core.GetControlKeyBlockType(outBlockType);
}

/* 0x813D7C54 */
TelephonyResult TelBbmcAdapterLoopback::GetControlKeyVerifyRetries(int *outRetries)
{
	return m_core.GetControlKeyRetries(outRetries);
}

/* 0x813D7C5E */
TelephonyResult TelBbmcAdapterLoopback::GetControlKeyUnblockRetries(int *outRetries)
{
	return m_core.GetControlKeyRetries(outRetries);
}

/* 0x813D7C68 */
TelephonyResult TelBbmcAdapterLoopback::DepersonalizeControlKey(const TelControlKey &key)
{
	return m_core.DepersonalizeControlKey(key);
}

/* 0x813D7CB4 */
TelephonyResult TelBbmcAdapterLoopback::UnblockControlKey(const TelControlKey &key)
{
	return m_core.UnblockControlKey(key);
}

/* 0x813D7D18 */
TelephonyResult TelBbmcAdapterLoopback::FetchDeviceInformation()
{
	m_core.MarkDeviceInfoReady();
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::FetchDefaultProfileSettings()
{
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::SetRoamingControlBit(bool enable)
{
	(void)enable;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::SetPacketControlBit(bool enable)
{
	(void)enable;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::ClearSuspendControlBit()
{
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::SetSuspendControlBit()
{
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::GetPacketBearerInfo(TelPacketBearerInfo *outBearer)
{
	(void)outBearer;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::GetCallEndReasonInfo(TelCallEndReasonInfo *outReason)
{
	(void)outReason;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::ReleasePdpContext()
{
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::GetLatestArchiveVersion(SceUInt32 *outVersion)
{
	(void)outVersion;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::GetArchiveVersion(SceUInt32 *outVersion)
{
	(void)outVersion;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::CheckComVersion(bool *outMatches)
{
	(void)outMatches;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::SyncGeneralHandler()
{
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::GetPlmnModeBit(int *outModeBit)
{
	(void)outModeBit;
	return TelephonyResult();
}

/* 0x813D7D2A */
TelephonyResult TelBbmcAdapterLoopback::GetNetworkStatusReport(paf::string *outReport)
{
	*outReport = "";
	if (m_core.GetCurrentState() == 7) {
		appendLoopbackString(outReport, paf::string("mcc: ") + telFormatString("%03d\n", 1));
		*outReport += "mnc: ";
		appendLoopbackString(outReport, telFormatString("%02d\n", 1));
	}
	appendLoopbackString(outReport, telFormatString("ST: %d\n", m_core.GetCurrentState()));
	return TelephonyResult();
}

/* 0x813D8028 */
TelephonyResult TelBbmcAdapterLoopback::GetDeviceInfoReport(paf::string *outReport)
{
	*outReport = "software version: N/A\n";
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::StartUsbExtIf()
{
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::StopUsbExtIf()
{
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::SetShellDebugMedia(int media)
{
	(void)media;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::SetModemDebugMedia(int media)
{
	(void)media;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::SetDriverDebugMedia(int media)
{
	(void)media;
	return TelephonyResult();
}

TelephonyResult TelBbmcAdapterLoopback::GetFirmwareRevision(paf::string *outRevision)
{
	*outRevision = "";
	return TelephonyResult();
}

/* 0x813D834E */
void TelBbmcAdapterLoopback::OnHandleEvent(const TelEventInfo &event)
{
	int id = event.GetEventId();
	if (id == TEL_BBMC_EVENT_LOOPBACK_PERIODIC) {
		ProcessPeriodicTick();
	} else if (id == TEL_BBMC_EVENT_LOOPBACK_AUTO_SMS) {
		GenerateAutoRecvSms();
	} else {
		ForwardEvent(event);
	}
}

/* 0x813D74E8 */
void TelBbmcAdapterLoopback::ForwardEvent(const TelEventInfo &event)
{
	int id = event.GetEventId();
	if (id == TEL_BBMC_EVENT_CALL_END_REASON || id == TEL_BBMC_EVENT_BEARER_TECH)
		return;

	if (id == TEL_BBMC_EVENT_LEAVE_ONLINE) {
		TelNetworkInfo info;
		info.SetNetworkType(0);
		info.SetRegistrationState(0);
		info.SetPlmnCodes(0, 0);
		info.SetSignalRssi(0);
		info.SetSignalLevel(0);
		info.SetRoamingState(0);
		TelBbmcNetworkEvent ev;
		ev.SetEventData(info);
		ForwardEvent(ev);
	} else if (id == TEL_BBMC_EVENT_SIM_INSERTED || id == TEL_BBMC_EVENT_SIM_REMOVED) {
		FetchDeviceInformation();
	}

	NotifyObservers(event);
}

/* 0x813D804A */
void TelBbmcAdapterLoopback::GenerateAutoRecvSms()
{
	TelSmsMessage msg;
	msg.SetBody(paf::wstring(L"auto recieved message."));

	TelPhoneNumber sender("08012345678");
	TelSmsAddress addr(sender, "");
	TelSmsPeerInfo peer(addr, 0, false, false, 4);
	msg.SetSinglePeer(peer);

	TelSmsProtocolDataUnit pdu;
	m_pduGenerator->Generate(msg, &pdu);
	m_smsInbox.push_back(pdu);

	TelEventInfo ev(TEL_BBMC_EVENT_SMS_RECEIVED, -1, -1);
	ForwardEvent(ev);
}

/* 0x813D817C */
void TelBbmcAdapterLoopback::ProcessPeriodicTick()
{
	if (m_seqIndex >= 0 && m_seqCount > 0) {
		if (m_seqCountdown > 0)
			--m_seqCountdown;
		while (m_seqCountdown == 0) {
			m_core.InjectSequenceEvent(s_loopbackSeq[m_seqIndex].actionCode,
						   s_loopbackSeq[m_seqIndex].actionValue);
			++m_seqIndex;
			if (m_seqIndex < m_seqCount) {
				int delay = s_loopbackSeq[m_seqIndex].delay;
				if (m_seqScale != 0)
					delay *= m_seqScale;
				m_seqCountdown = delay;
			} else {
				m_seqIndex = -1;
				m_seqCountdown = -1;
			}
		}
	}

	if (m_core.GetCurrentState() == 7) {
		TelNetworkInfo info;
		info.SetSignalRssi(2);
		m_signalLevel = 6;
		info.SetSignalLevel(m_signalLevel);
		m_networkType = 2;
		info.SetNetworkType(m_networkType);
		m_roamingState = 0;
		info.SetRoamingState(0);
		info.SetPlmnCodes(1, 1);
		m_registrationState = 1;
		info.SetRegistrationState(m_registrationState);

		TelBbmcNetworkEvent ev;
		ev.SetEventData(info);
		ForwardEvent(ev);
	}
}

} /* namespace telephony */
