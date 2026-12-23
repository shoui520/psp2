#include "tel_gui_job_item.h"
#include "../common/tel_set_net_ctrl_adapter.h"
#include "../common/tel_set_operator_profile.h"
#include <std/algorithm>

namespace telephony {
namespace settings {

namespace {

enum {
	TEL_ERR_PIN_MISMATCH = -2146424030,       /* 0x80102B22 */
	TEL_ERR_INVALID_PIN = -2146424795,        /* 0x80102825 */
	TEL_ERR_INVALID_PUK = -2146424794,        /* 0x80102826 */
	TEL_ERR_INVALID_CTRL_KEY = -2146424780,   /* 0x80102834 */
	TEL_ERR_NET_SCAN_CANCEL = -2146424791,    /* 0x80102829 */
	TEL_ERR_PHONE_NUMBER_EMPTY = -2146424798, /* 0x80102822 */
	TEL_ERR_PDP_RELEASE_BUSY = -2146424773,   /* 0x8010283B */
	TEL_ERR_PDP_RELEASE_DONE = -2146424772,   /* 0x8010283C */
	TEL_ERR_PDP_RELEASE_FAIL = -2146424771    /* 0x8010283D */
};

} /* namespace */

/* 0x810FB4E0 */
TelGuiJobItem::TelGuiJobItem(int jobType, TelSetShellServiceClientInterface *client, const Param &param)
	: paf::job::JobItem("SceTelSetNetScanInfoJobItem", NULL)
	, telephony::gui::common::TelObservableImpl<TelObservableInterface>("SceTelSetNetScanInfoObservable")
	, m_client(client)
	, m_jobType(jobType)
	, m_resultEvent()
	, m_unlockKey(param.unlockKey)
	, m_unblockKey(param.unblockKey)
	, m_pin1(param.pin1)
	, m_pin2(param.pin2)
	, m_pin3(param.pin3)
	, m_puk(param.puk)
	, m_apnInfo(param.apnInfo)
	, m_netScanInfo(param.netScanInfo)
	, m_networkInfo(param.networkInfo)
	, m_intParam(param.intParam)
	, m_smsMessageId(param.smsMessageId)
	, m_smsMessage(param.smsMessage)
	, m_mutex("TelGuiJobItem", 0)
	, m_cond(m_mutex, "TelGuiJobItem", 0)
	, m_pdpError(0)
{
}

/* 0x810FB716 */
TelGuiJobItem::~TelGuiJobItem()
{
}

/* 0x81100C08 */
int TelGuiJobItem::Run()
{
	if (IsCanceled()) {
		return 0;
	}

	switch (m_jobType) {
	case JOB_GET_NET_SCAN_INFO_LIST:
		return ExecGetNetScanInfoList();
	case JOB_GET_APN_INFO_LIST:
		return ExecGetApnInfoList();
	case JOB_GET_SIM_LOCK_STATUS:
		return ExecGetSimLockStatus();
	case JOB_UNLOCK_SIM:
		return ExecUnlockSim();
	case JOB_UNBLOCK_SIM:
		return ExecUnblockSim();
	case JOB_INIT_APN_INFO:
		return ExecInitApnInfo();
	case JOB_SET_PIN_PROTECTION:
		return ExecSetPinProtection();
	case JOB_CHANGE_PIN_CODE:
		return ExecChangePinCode();
	case JOB_VERIFY_PIN:
		return ExecVerifyPin();
	case JOB_UNBLOCK_PIN:
		return ExecUnblockPin();
	case JOB_ENABLE_WWAN:
		return ExecEnableWwan();
	case JOB_START_NET_SCAN:
		return ExecStartNetScan();
	case JOB_CANCEL_NET_SCAN:
		return ExecCancelNetScan();
	case JOB_SELECT_OPERATOR:
		return ExecSelectOperator();
	case JOB_SET_APN_INFO:
		return ExecSetApnInfo();
	case JOB_RESTORE_APN_INFO:
		return ExecRestoreApnInfo();
	case JOB_GET_PIN_STATUS:
		return ExecGetPinStatus();
	case JOB_GET_PIN_REMAIN:
		return ExecGetPinRemain();
	case JOB_IS_MANUAL_NETWORK_SELECTION:
		return ExecIsManualNetworkSelection();
	case JOB_IS_ENABLE_WWAN:
		return ExecIsEnableWwan();
	case JOB_GET_FLIGHT_MODE:
		return ExecGetFlightMode();
	case JOB_SET_NETWORK_SELECTION_MODE:
		return ExecSetNetworkSelectionMode();
	case JOB_SET_AUTO_NET_REGISTER:
		return ExecSetAutoNetRegister();
	case JOB_GET_GENERAL_LOGIC_STATUS:
		return ExecGetGeneralLogicStatus();
	case JOB_CHECK_SIM_CONDITION:
		return ExecCheckSimCondition();
	case JOB_SET_DATA_ROAMING:
		return ExecSetDataRoaming();
	case JOB_GET_NET_REGISTRATION_INFO:
		return ExecGetNetRegistrationInfo();
	case JOB_COMPARE_NETWORK_INFO:
		return ExecCompareNetworkInfo();
	case JOB_GET_SIM_UNLOCK_REMAIN:
		return ExecGetSimUnlockRemain();
	case JOB_GET_SIM_UNBLOCK_REMAIN:
		return ExecGetSimUnblockRemain();
	case JOB_IS_SHOW_APN_WHEN_SIM_LOCKED:
		return ExecIsShowApnWhenSimLocked();
	case JOB_GET_CONTROL_KEY_STATE:
		return ExecGetControlKeyState();
	case JOB_GET_CURRENT_NETWORK_INFO:
		return ExecGetCurrentNetworkInfo();
	case JOB_RELEASE_PDP_CONTEXT:
		return ExecReleasePdpContext();
	case JOB_DELETE_SMS_MESSAGE:
		return ExecDeleteSmsMessage();
	case JOB_DELETE_ALL_SMS_MESSAGE:
		return ExecDeleteAllSmsMessage();
	case JOB_MARK_SMS_AS_READ:
		return ExecMarkSmsAsRead();
	case JOB_IS_PERMIT_SIM_CARD_LOCK:
		return ExecIsPermitSimCardLock();
	case JOB_IS_FIRMWARE_UPDATE_AVAILABLE:
		return ExecIsFirmwareUpdateAvailable();
	default:
		return 0;
	}
}

/* 0x81100DB0 */
void TelGuiJobItem::Finish(int result)
{
	(void)result;
	if (m_resultEvent.get() != NULL && !IsCanceled()) {
		NotifyObservers(*m_resultEvent.get());
	}
}

/* 0x81100DD0 */
void TelGuiJobItem::Cancel()
{
	if (m_jobType == JOB_RELEASE_PDP_CONTEXT) {
		m_cond.NotifyAll();
	}
	paf::job::JobItem::Cancel();
}

/* 0x81100DEC */
void TelGuiJobItem::OnNotify(const TelEventInfo &event)
{
	switch (event.GetEventId()) {
	case 0x2002B:
	case 0x2002D:
		m_cond.Notify();
		break;
	case 0x2002C:
		m_pdpError = TEL_ERR_PDP_RELEASE_BUSY;
		m_cond.Notify();
		break;
	case 0x20024:
		if (m_jobType == JOB_RELEASE_PDP_CONTEXT && event.GetEventArg() == 3) {
			m_cond.Notify();
		}
		break;
	default:
		break;
	}
}

static bool CompareNetScanInfo(const TelNetScanInfo &a, const TelNetScanInfo &b)
{
	TelNetScanRawRecord rawA;
	TelNetScanRawRecord rawB;
	a.PackToRaw(&rawA);
	b.PackToRaw(&rawB);
	int scoreA = ((rawA.roamingState == 1) << 2) |
		     ((rawA.roamingState == 2 && rawA.status == 1) << 1) |
		     (rawA.roamingState == 2 && rawA.status == 2);
	int scoreB = ((rawB.roamingState == 1) << 2) |
		     ((rawB.roamingState == 2 && rawB.status == 1) << 1) |
		     (rawB.roamingState == 2 && rawB.status == 2);
	return scoreA > scoreB;
}

/* 0x8110076E */
int TelGuiJobItem::ExecGetNetScanInfoList()
{
	TelObjectList<TelNetScanInfo> list;
	int ret = m_client->GetNetScanInfoList(&list);
	if (ret == 0) {
		paf::sort(list.begin(), list.end(), CompareNetScanInfo);

		if (!list.empty()) {
			TelephonyResult res;
			for (TelObjectList<TelNetScanInfo>::iterator it = list.begin(); it != list.end(); ++it) {
				paf::wstring name;
				res = it->GetOperatorName(&name);
				if (res.GetErrorCode() != 0) {
					ret = res.GetErrorCode();
					break;
				}
				TelNetScanRawRecord raw;
				it->PackToRaw(&raw);
				int rat = raw.accessTech;
				if (rat == 1) {
					name.append(L" (2G)");
					it->SetOperatorName(name);
				} else if (rat == 2) {
					name.append(L" (3G)");
					it->SetOperatorName(name);
				}
			}
		}
	}

	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			static_cast<TelEventInfo *>(new (telGetAllocator()) TelNetScanInfoEvent(0x10044, ret, -1)));
		m_resultEvent = ev;
	} else {
		TelNetScanInfoEvent *rawEv = new (telGetAllocator()) TelNetScanInfoEvent(0x10044, 0, -1);
		paf::common::SharedPtr<TelEventInfo> ev(static_cast<TelEventInfo *>(rawEv));
		rawEv->SetNetScanInfoList(list);
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FFF60 */
int TelGuiJobItem::ExecGetApnInfoList()
{
	TelObjectList<TelOperatorApnInfo> apnList;
	TelephonyOperator curApn;

	m_client->GetApnInfoList(&apnList);
	int ret = m_client->GetCurrentApnInfo(&curApn);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			static_cast<TelEventInfo *>(new (telGetAllocator()) TelApnInfoEvent(0x1002F, ret, -1)));
		m_resultEvent = ev;
		return 0;
	}

	bool initialized = false;
	ret = m_client->IsApnInfoInitialized(&initialized);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			static_cast<TelEventInfo *>(new (telGetAllocator()) TelApnInfoEvent(0x1002F, ret, -1)));
		m_resultEvent = ev;
		return 0;
	}

	int operatorCode = 0;
	ret = m_client->GetOperatorCode(&operatorCode);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			static_cast<TelEventInfo *>(new (telGetAllocator()) TelApnInfoEvent(0x1002F, ret, -1)));
		m_resultEvent = ev;
		return 0;
	}

	if (operatorCode != 0) {
		TelObjectList<TelOperatorApnInfo> srcList(apnList);
		apnList.clear();
		TelApnInfoListUtil::FilterByBillingPlan(operatorCode, &srcList, &apnList);
	} else {
		for (TelObjectList<TelOperatorApnInfo>::iterator it = apnList.begin(); it != apnList.end(); ) {
			if (it->GetBillingPlan() == 3) {
				it = apnList.erase(it);
			} else {
				++it;
			}
		}
	}

	TelApnInfoEvent *rawEv = new (telGetAllocator()) TelApnInfoEvent(0x1002F, 0, static_cast<int>(initialized));
	paf::common::SharedPtr<TelEventInfo> ev(static_cast<TelEventInfo *>(rawEv));
	rawEv->GetApnList() = apnList;
	rawEv->GetCurrentApn() = curApn;
	m_resultEvent = ev;
	return 0;
}

/* 0x810FFCF2 */
int TelGuiJobItem::ExecGetSimLockStatus()
{
	int status = 0;
	int ret = m_client->GetSimLockStatus(&status);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10031, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10031, status, -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FFBA2 */
int TelGuiJobItem::ExecUnlockSim()
{
	int ret = TEL_ERR_INVALID_CTRL_KEY;
	if (m_unlockKey.IsValid()) {
		ret = m_client->UnlockSim(m_unlockKey);
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10032, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FFA52 */
int TelGuiJobItem::ExecUnblockSim()
{
	int ret = TEL_ERR_INVALID_CTRL_KEY;
	if (m_unblockKey.IsValid()) {
		ret = m_client->UnblockSim(m_unblockKey);
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10033, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FF91A */
int TelGuiJobItem::ExecInitApnInfo()
{
	int ret = m_client->InitApnInfo();
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10034, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FF660 */
int TelGuiJobItem::ExecSetPinProtection()
{
	bool enable = (m_intParam != 0);
	bool cur = false;
	int ret = m_client->IsPinProtected(&cur);
	if (ret == 0) {
		if (cur == enable) {
			paf::common::SharedPtr<TelEventInfo> ev(
				new (telGetAllocator()) TelEventInfo(0x20007, 0, -1));
			m_resultEvent = ev;
			return 0;
		}
		ret = m_client->SetPinProtection(enable, m_pin1.GetCode());
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10035, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FF4E6 */
int TelGuiJobItem::ExecChangePinCode()
{
	int ret;
	if (m_pin2 != m_pin3) {
		ret = TEL_ERR_PIN_MISMATCH;
	} else if (!m_pin2.IsValid()) {
		ret = TEL_ERR_INVALID_PIN;
	} else {
		ret = m_client->ChangePinCode(m_pin1.GetCode(), m_pin2.GetCode());
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10036, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FF390 */
int TelGuiJobItem::ExecVerifyPin()
{
	int ret = TEL_ERR_INVALID_PIN;
	if (m_pin1.IsValid()) {
		ret = m_client->VerifyPin(m_pin1.GetCode());
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10037, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FF1FE */
int TelGuiJobItem::ExecUnblockPin()
{
	int ret;
	if (!m_puk.IsValid()) {
		ret = TEL_ERR_INVALID_PUK;
	} else if (m_pin1 != m_pin2) {
		ret = TEL_ERR_PIN_MISMATCH;
	} else if (!m_pin1.IsValid()) {
		ret = TEL_ERR_INVALID_PIN;
	} else {
		ret = m_client->UnblockPin(m_puk.GetCode(), m_pin1.GetCode());
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10038, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FF14E */
int TelGuiJobItem::ExecEnableWwan()
{
	int ret = m_client->EnableWwan(m_intParam != 0);
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10039, ret, -1));
	(void)ev;
	return 0;
}

/* 0x810FF0AA */
int TelGuiJobItem::ExecStartNetScan()
{
	int ret = m_client->StartNetScan();
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x1003A, ret, -1));
	(void)ev;
	return 0;
}

/* 0x810FEE60 */
int TelGuiJobItem::ExecCancelNetScan()
{
	int ret = m_client->CancelNetScan();
	if (ret == TEL_ERR_NET_SCAN_CANCEL) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x20015, 0, 0));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1003B, ret, -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FED26 */
int TelGuiJobItem::ExecSelectOperator()
{
	int ret = m_client->SelectOperator(m_netScanInfo);
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x1003C, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FEBEC */
int TelGuiJobItem::ExecSetApnInfo()
{
	int ret = m_client->SetApnInfo(m_apnInfo);
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x1003D, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FEAB4 */
int TelGuiJobItem::ExecRestoreApnInfo()
{
	int ret = m_client->InitApnInfo();
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x1003E, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FE84A */
int TelGuiJobItem::ExecGetPinStatus()
{
	int status = 0;
	int ret = m_client->GetPinStatus(&status);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1003F, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1003F, status, -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FE5E0 */
int TelGuiJobItem::ExecGetPinRemain()
{
	int remain = 0;
	int ret = m_client->GetPinRemain(&remain);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10040, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10040, remain, -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FE370 */
int TelGuiJobItem::ExecIsManualNetworkSelection()
{
	bool isManual = false;
	int ret = m_client->IsManualNetworkSelection(&isManual);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10041, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10041, static_cast<int>(isManual), -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FE102 */
int TelGuiJobItem::ExecIsEnableWwan()
{
	bool enabled = false;
	int ret = m_client->IsEnableWwan(&enabled);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10042, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10042, static_cast<int>(enabled), -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FDE94 */
int TelGuiJobItem::ExecGetFlightMode()
{
	bool flightMode = false;
	int ret = m_client->GetFlightMode(&flightMode);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10043, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10043, static_cast<int>(flightMode), -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FDD4A */
int TelGuiJobItem::ExecSetNetworkSelectionMode()
{
	int ret;
	if (m_intParam == 1) {
		ret = m_client->SelectOperator(m_netScanInfo);
	} else {
		ret = m_client->SetAutoNetRegister();
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10045, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FDC14 */
int TelGuiJobItem::ExecSetAutoNetRegister()
{
	int ret = m_client->SetAutoNetRegister();
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10046, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FD994 */
int TelGuiJobItem::ExecGetGeneralLogicStatus()
{
	int status = 0;
	int condErr = 0;
	int ret = m_client->GetGeneralLogicStatus(&status);
	if (ret == 0) {
		if (status == 4) {
			ret = m_client->GetConditionError(&condErr);
		}
		if (ret == 0) {
			paf::common::SharedPtr<TelEventInfo> ev(
				new (telGetAllocator()) TelEventInfo(0x10047, status, condErr));
			m_resultEvent = ev;
			return 0;
		}
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10047, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FD72A */
int TelGuiJobItem::ExecCheckSimCondition()
{
	int cond = 0;
	int ret = m_client->CheckSimCondition(&cond);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10048, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x10048, cond, -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FD5C2 */
int TelGuiJobItem::ExecSetDataRoaming()
{
	bool enable = (m_intParam != 0);
	int ret = m_client->SetDataRoaming(enable);
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10049, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FD430 */
int TelGuiJobItem::ExecGetNetRegistrationInfo()
{
	TelNetworkInfo info;
	int ret = m_client->GetNetRegistrationInfo(&info);
	TelNetworkInfoEvent *rawEv = new (telGetAllocator()) TelNetworkInfoEvent(0x1004A, ret, -1);
	paf::common::SharedPtr<TelEventInfo> ev(static_cast<TelEventInfo *>(rawEv));
	rawEv->SetNetworkInfo(info);
	m_resultEvent = ev;
	return 0;
}

/* 0x810FD102 */
int TelGuiJobItem::ExecCompareNetworkInfo()
{
	TelephonyResult res;
	TelephonyPlmn plmn1;
	TelephonyPlmn plmn2;
	int rat1 = 0;
	int rat2 = 0;

	res = m_networkInfo.GetPlmn(&plmn1);
	if (res.GetErrorCode() == 0) {
		res = m_networkInfo.GetMappedNetworkType(&rat1);
		if (res.GetErrorCode() == 0) {
			res = m_netScanInfo.GetPlmn(&plmn2);
			if (res.GetErrorCode() == 0) {
				rat2 = m_netScanInfo.GetRadioCapability();
			}
		}
	}

	if (res.GetErrorCode() == 0) {
		bool same = (plmn1.GetMcc() == plmn2.GetMcc() &&
			     plmn1.GetMnc() == plmn2.GetMnc()) && (rat1 == rat2);
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1004B, same ? 1 : 0, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1004B, res.GetErrorCode(), -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FCE96 */
int TelGuiJobItem::ExecGetSimUnlockRemain()
{
	int remain = 0;
	int ret = m_client->GetSimUnlockRemain(&remain);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1004C, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1004C, remain, -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FCC2A */
int TelGuiJobItem::ExecGetSimUnblockRemain()
{
	int remain = 0;
	int ret = m_client->GetSimUnblockRemain(&remain);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1004D, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1004D, remain, -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FC984 */
int TelGuiJobItem::ExecIsShowApnWhenSimLocked()
{
	int productCode = 3;
	int simLockStatus = 0;
	int ret = m_client->GetProductCode(&productCode);
	bool show = true;
	if (ret == 0) {
		if (productCode >= 0 && productCode <= 0x5A) {
			ret = m_client->GetSimLockStatus(&simLockStatus);
			if (ret == 0) {
				TelSetOperatorProfile profile;
				show = profile.IsShowApnWhenSimLocked(productCode, simLockStatus != 0);
			}
		}
	}

	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new TelEventInfo(0x10051, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new TelEventInfo(0x10051, static_cast<int>(show), -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FC724 */
int TelGuiJobItem::ExecGetControlKeyState()
{
	int state = 1;
	int ret = m_client->GetControlKeyState(&state);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new TelEventInfo(0x10052, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new TelEventInfo(0x10052, state, -1));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FC474 */
int TelGuiJobItem::ExecGetCurrentNetworkInfo()
{
	TelNetworkInfo info;
	int ret = m_client->GetCurrentNetworkInfo(&info);
	if (ret == 0) {
		TelNetworkInfoEvent *rawEv = new TelNetworkInfoEvent(0x10053, 0, -1);
		paf::common::SharedPtr<TelEventInfo> ev(static_cast<TelEventInfo *>(rawEv));
		rawEv->SetNetworkInfo(info);
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			static_cast<TelEventInfo *>(new TelNetworkInfoEvent(0x10053, ret, -1)));
		m_resultEvent = ev;
	}
	return 0;
}

/* 0x810FC04E */
int TelGuiJobItem::ExecReleasePdpContext()
{
	TelephonyResult res;

	if (IsOperatorAtt(m_client)) {
		m_mutex.Lock();
		int ret = m_client->ReleasePdpContext();
		switch (ret) {
		case 0:
		case TEL_ERR_PDP_RELEASE_DONE:
			m_client->AddObserver(this);
			if (m_cond.Wait(120000) != 0)
				res.SetCode(-2136014812); /* 0x80AF0024 */
			else
				res.SetCode(m_pdpError);
			m_client->RemoveObserver(this);
			break;
		case TEL_ERR_PDP_RELEASE_FAIL:
			break;
		default:
			res.SetCode(ret);
			break;
		}
		if (res.GetErrorCode() != 0) {
			paf::common::SharedPtr<TelEventInfo> ev(
				new TelEventInfo(0x10054, res.GetErrorCode(), -1));
			m_resultEvent = ev;
			m_mutex.Unlock();
			return 0;
		}
		m_mutex.Unlock();
	}

	TelSetNetCtrlAdapter netCtrl;
	res = netCtrl.Initialize();
	if (res.GetErrorCode() == 0) {
		int inetState = 0;
		netCtrl.GetInetState(&inetState);
		if (inetState != 0) {
			m_mutex.Lock();
			netCtrl.AddObserver(this);
			netCtrl.NotifyInetEvent(3);
			res = netCtrl.StartDisconnect();
			if (res.GetErrorCode() != 0) {
				netCtrl.RemoveObserver(this);
				m_mutex.Unlock();
			} else {
				if (m_cond.Wait(120000) != 0) {
					netCtrl.RemoveObserver(this);
					res.SetCode(-2136014812); /* 0x80AF0024 */
					m_mutex.Unlock();
				} else {
					netCtrl.RemoveObserver(this);
					m_mutex.Unlock();
				}
			}
		}
	}
	netCtrl.Terminate();

	paf::common::SharedPtr<TelEventInfo> ev(
		new TelEventInfo(0x10054, res.GetErrorCode(), -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FBF14 */
int TelGuiJobItem::ExecDeleteSmsMessage()
{
	int ret = m_client->DeleteSmsMessage(m_smsMessageId);
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10057, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FBDDE */
int TelGuiJobItem::ExecDeleteAllSmsMessage()
{
	int ret = m_client->DeleteAllSmsMessage();
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x10058, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FBC6A */
int TelGuiJobItem::ExecMarkSmsAsRead()
{
	int ret = 0;
	if (m_smsMessage.GetFirstPeer().GetStatus() == 7) {
		ret = m_client->ChangeSmsMessageStatus(m_smsMessage.GetMessageId().GetValue(), 8);
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x1005D, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FBAB8 */
int TelGuiJobItem::ExecIsPermitSimCardLock()
{
	int productCode = 3;
	int ret = m_client->GetProductCode(&productCode);
	if (ret == 0) {
		TelPhoneNumber phoneNumber;
		ret = m_client->GetPhoneNumber(&phoneNumber);
		if (ret == 0 || ret == TEL_ERR_PHONE_NUMBER_EMPTY) {
			TelSetOperatorProfile profile;
			ret = profile.IsPermitSimCardLock(productCode, phoneNumber);
		}
	}
	paf::common::SharedPtr<TelEventInfo> ev(
		new (telGetAllocator()) TelEventInfo(0x1005E, ret, -1));
	m_resultEvent = ev;
	return 0;
}

/* 0x810FB846 */
int TelGuiJobItem::ExecIsFirmwareUpdateAvailable()
{
	bool available = true;
	int ret = m_client->IsFirmwareUpdateAvailable(&available);
	if (ret != 0) {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1005F, ret, -1));
		m_resultEvent = ev;
	} else {
		paf::common::SharedPtr<TelEventInfo> ev(
			new (telGetAllocator()) TelEventInfo(0x1005F, static_cast<int>(available), -1));
		m_resultEvent = ev;
	}
	return 0;
}

} /* namespace settings */
} /* namespace telephony */
