#ifndef TEL_GUI_JOB_ITEM_H
#define TEL_GUI_JOB_ITEM_H

#include <job/job.h>
#include <thread/thread.h>
#include "tel_common.h"
#include "tel_observable_impl.h"
#include "tel_set_shell_service_client_wrapper.h"

namespace telephony {
namespace settings {

class TelNetworkInfoEvent : public TelEventInfo {
public:
	TelNetworkInfoEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(11);
	}
	TelNetworkInfoEvent(const TelNetworkInfoEvent &other)
		: TelEventInfo(other), m_networkInfo(other.m_networkInfo)
	{
		SetCategory(11);
	}
	virtual ~TelNetworkInfoEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelNetworkInfoEvent(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_networkInfo.IsValid(); }
	virtual void SetNetworkInfo(const TelNetworkInfo &info) { m_networkInfo = info; }
	virtual void GetNetworkInfoCopy(TelNetworkInfo *outInfo) const
	{
		*outInfo = m_networkInfo;
	}
	virtual const TelNetworkInfo &GetNetworkInfoRef() const { return m_networkInfo; }

	const TelNetworkInfo &GetNetworkInfo() const { return GetNetworkInfoRef(); }

private:
	TelNetworkInfo m_networkInfo;
};

class TelApnInfoEvent : public TelEventInfo {
public:
	TelApnInfoEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(18);
	}
	TelApnInfoEvent(const TelApnInfoEvent &other)
		: TelEventInfo(other), m_apnList(other.m_apnList), m_currentApn(other.m_currentApn)
	{
		SetCategory(18);
	}
	virtual ~TelApnInfoEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelApnInfoEvent(*this)));
	}
	virtual bool IsValid() const
	{
		return TelEventInfo::IsValid() && m_apnList.IsValid() && m_currentApn.IsValid();
	}
	virtual const TelObjectList<TelOperatorApnInfo> &GetApnListRef() const { return m_apnList; }

	TelObjectList<TelOperatorApnInfo> &GetApnList() { return m_apnList; }
	const TelObjectList<TelOperatorApnInfo> &GetApnList() const { return m_apnList; }
	TelephonyOperator &GetCurrentApn() { return m_currentApn; }
	const TelephonyOperator &GetCurrentApn() const { return m_currentApn; }

private:
	TelObjectList<TelOperatorApnInfo> m_apnList;
	TelephonyOperator m_currentApn;
};

class TelNetScanInfoEvent : public TelEventInfo {
public:
	TelNetScanInfoEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(21);
	}
	TelNetScanInfoEvent(const TelNetScanInfoEvent &other)
		: TelEventInfo(other), m_list(other.m_list)
	{
		SetCategory(21);
	}
	virtual ~TelNetScanInfoEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			static_cast<TelObject *>(new (telGetAllocator()) TelNetScanInfoEvent(*this)));
	}
	virtual bool IsValid() const { return TelEventInfo::IsValid() && m_list.IsValid(); }
	virtual void SetNetScanInfoList(const TelObjectList<TelNetScanInfo> &list) { m_list = list; }
	virtual void GetNetScanInfoListCopy(TelObjectList<TelNetScanInfo> *outList) const
	{
		*outList = m_list;
	}
	virtual const TelObjectList<TelNetScanInfo> &GetNetScanInfoListRef() const { return m_list; }

	const TelObjectList<TelNetScanInfo> &GetNetScanInfoList() const { return GetNetScanInfoListRef(); }

private:
	TelObjectList<TelNetScanInfo> m_list;
};

class TelGuiJobItem
	: public paf::job::JobItem
	, public telephony::gui::common::TelObservableImpl<TelObservableInterface>
	, public TelObserver {
public:
	enum JobType {
		JOB_GET_NET_SCAN_INFO_LIST = 0,
		JOB_GET_APN_INFO_LIST = 1,
		JOB_GET_SIM_LOCK_STATUS = 2,
		JOB_UNLOCK_SIM = 3,
		JOB_UNBLOCK_SIM = 4,
		JOB_INIT_APN_INFO = 5,
		JOB_SET_PIN_PROTECTION = 6,
		JOB_CHANGE_PIN_CODE = 7,
		JOB_VERIFY_PIN = 8,
		JOB_UNBLOCK_PIN = 9,
		JOB_ENABLE_WWAN = 10,
		JOB_START_NET_SCAN = 11,
		JOB_CANCEL_NET_SCAN = 12,
		JOB_SELECT_OPERATOR = 13,
		JOB_SET_APN_INFO = 14,
		JOB_RESTORE_APN_INFO = 15,
		JOB_GET_PIN_STATUS = 16,
		JOB_GET_PIN_REMAIN = 17,
		JOB_IS_MANUAL_NETWORK_SELECTION = 18,
		JOB_IS_ENABLE_WWAN = 19,
		JOB_GET_FLIGHT_MODE = 20,
		JOB_SET_NETWORK_SELECTION_MODE = 21,
		JOB_SET_AUTO_NET_REGISTER = 22,
		JOB_GET_GENERAL_LOGIC_STATUS = 23,
		JOB_CHECK_SIM_CONDITION = 24,
		JOB_SET_DATA_ROAMING = 25,
		JOB_GET_NET_REGISTRATION_INFO = 27,
		JOB_COMPARE_NETWORK_INFO = 28,
		JOB_GET_SIM_UNLOCK_REMAIN = 29,
		JOB_GET_SIM_UNBLOCK_REMAIN = 30,
		JOB_IS_SHOW_APN_WHEN_SIM_LOCKED = 31,
		JOB_GET_CONTROL_KEY_STATE = 32,
		JOB_GET_CURRENT_NETWORK_INFO = 33,
		JOB_RELEASE_PDP_CONTEXT = 34,
		JOB_DELETE_SMS_MESSAGE = 35,
		JOB_DELETE_ALL_SMS_MESSAGE = 36,
		JOB_MARK_SMS_AS_READ = 37,
		JOB_IS_PERMIT_SIM_CARD_LOCK = 38,
		JOB_IS_FIRMWARE_UPDATE_AVAILABLE = 39
	};

	struct Param {
		TelCarrierLockKey unlockKey;
		TelControlKey unblockKey;
		TelPinCode pin1;
		TelPinCode pin2;
		TelPinCode pin3;
		TelPukCode puk;
		TelephonyOperator apnInfo;
		TelNetScanInfo netScanInfo;
		TelNetworkInfo networkInfo;
		int intParam;
		TelSmsMessageId smsMessageId;
		TelSmsMessage smsMessage;

		Param() { intParam = 0; }
	};

	TelGuiJobItem(int jobType, TelSetShellServiceClientInterface *client, const Param &param);
	virtual ~TelGuiJobItem();

	virtual int Run();
	virtual void Finish(int result);
	virtual void Cancel();
	virtual void OnNotify(const TelEventInfo &event);

private:
	int ExecGetNetScanInfoList();
	int ExecGetApnInfoList();
	int ExecGetSimLockStatus();
	int ExecUnlockSim();
	int ExecUnblockSim();
	int ExecInitApnInfo();
	int ExecSetPinProtection();
	int ExecChangePinCode();
	int ExecVerifyPin();
	int ExecUnblockPin();
	int ExecEnableWwan();
	int ExecStartNetScan();
	int ExecCancelNetScan();
	int ExecSelectOperator();
	int ExecSetApnInfo();
	int ExecRestoreApnInfo();
	int ExecGetPinStatus();
	int ExecGetPinRemain();
	int ExecIsManualNetworkSelection();
	int ExecIsEnableWwan();
	int ExecGetFlightMode();
	int ExecSetNetworkSelectionMode();
	int ExecSetAutoNetRegister();
	int ExecGetGeneralLogicStatus();
	int ExecCheckSimCondition();
	int ExecSetDataRoaming();
	int ExecGetNetRegistrationInfo();
	int ExecCompareNetworkInfo();
	int ExecGetSimUnlockRemain();
	int ExecGetSimUnblockRemain();
	int ExecIsShowApnWhenSimLocked();
	int ExecGetControlKeyState();
	int ExecGetCurrentNetworkInfo();
	int ExecReleasePdpContext();
	int ExecDeleteSmsMessage();
	int ExecDeleteAllSmsMessage();
	int ExecMarkSmsAsRead();
	int ExecIsPermitSimCardLock();
	int ExecIsFirmwareUpdateAvailable();

	TelSetShellServiceClientInterface *m_client;
	int m_jobType;
	paf::common::SharedPtr<TelEventInfo> m_resultEvent;
	TelCarrierLockKey m_unlockKey;
	TelControlKey m_unblockKey;
	TelPinCode m_pin1;
	TelPinCode m_pin2;
	TelPinCode m_pin3;
	TelPukCode m_puk;
	TelephonyOperator m_apnInfo;
	TelNetScanInfo m_netScanInfo;
	TelNetworkInfo m_networkInfo;
	int m_intParam;
	TelSmsMessageId m_smsMessageId;
	TelSmsMessage m_smsMessage;
	paf::thread::Mutex m_mutex;
	paf::thread::Cond m_cond;
	int m_pdpError;
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_GUI_JOB_ITEM_H */
