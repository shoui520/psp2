/*
 * tel_common_logic_job_item.cpp: TelCommonLogicJobItem, one telephony check
 * (SceTelReg 3.650.011-CEX: 0x8103BD48..0x8103F67B).
 */
#include <stddef.h>
#include <scetypes.h>
#include <inputdevice/inputdevice.h>
#include <regmgr/regmgr.h>
#include "tel_common_logic_action.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_shell_service_client_wrapper_factory.h"

namespace telephony {
namespace gui {
namespace common {

namespace {

/* the general status that has a condition error to ask for */
const int kGeneralStatusConditionError = 4;
/* how often, and how many milliseconds apart, the antenna level is asked while it is 0 */
const int kAntennaLevelRetries = 10;
const int kAntennaLevelRetryInterval = 500;
/* GetProfiles: the shell had no profile to give */
const int kNoProfileError = (int)0x80AF0004;
/* the release of the PDP context failed */
const int kReleasePdpContextError = (int)0x8010283B;
/* is_com_exist: the debug COM port is there */
const int kDebugComExist = 2;
/* every input device paf has */
const uint32_t kAllInputDevices = 0x7F;

} /* namespace */

/* 0x81034ED0: whether the SIM belongs to operator profile 1 of tel_operator_profile.ini,
   whose network wants the PDP context released before the inet goes down */
__attribute__((noinline))
bool telIsReleasePdpContextOperator(void)
{
	bool matched = false;

	if (TelShellServiceClientWrapperFactory::GetInstance()->CheckImsiForOperatorCode(1, &matched).GetCode() != TEL_OK)
		return false;
	return matched;
}

/* 0x81034F24 */
bool telUseDebugComSettings(void)
{
	int useDebugSettings = 0;

	if (sceRegMgrGetKeyInt("/CONFIG/TEL", "use_debug_settings", &useDebugSettings) != 0)
		return false;

	int comExist = 0;

	if (sceRegMgrGetKeyInt("/CONFIG/TEL", "is_com_exist", &comExist) != 0)
		return false;
	return useDebugSettings == 1 && comExist == kDebugComExist;
}

/* 0x81034F9C */
TelInputDeviceLock::TelInputDeviceLock()
{
	paf::inputdevice::Lock(kAllInputDevices);
}

/* 0x81034FAC */
TelInputDeviceLock::~TelInputDeviceLock()
{
	paf::inputdevice::Unlock(kAllInputDevices);
}

/* 0x8103BD48 */
TelCommonLogicJobItem::TelCommonLogicJobItem(int jobType, TelCommonLogicJobParam param)
	: paf::job::JobItem("SceTelCommonLogicJobItem", NULL),
	  TelObservableImpl<TelObservableInterface>("SceTelCommonLogicJobItemObservable"),
	  m_jobType(jobType), m_param(param), m_mutex("SceTelCommonLogicJobItem", 0),
	  m_cond(m_mutex, "SceTelCommonLogicJobItem", 0), m_error(0)
{
}

/* 0x8103BE6C */
TelCommonLogicJobItem::~TelCommonLogicJobItem()
{
}

/* 0x8103BF4C: whether the SIM is one the shell has operator profiles for */
int TelCommonLogicJobItem::CheckSupportedSim()
{
	TelephonyResult ret;
	TelOperatorProfiles profiles;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetOperatorProfileList(0, &profiles);
	if (ret.GetCode() != TEL_OK)
		TEL_TRACE("CheckSupportedSim 0x%x\n", ret.GetCode());
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_SUPPORTED_SIM, ret.GetErrorCode(), -1));
	} else if (profiles.size() != 0) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_SUPPORTED_SIM, 1, -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_SUPPORTED_SIM, 0, -1));
	}
	return 0;
}

/* 0x8103C394 */
int TelCommonLogicJobItem::RecheckGeneralStatus()
{
	TelephonyResult ret;
	TelephonyResult condition;
	int status = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(&status);
	if (ret.GetCode() == TEL_OK) {
		ret.SetCode(status);
		if (status == kGeneralStatusConditionError) {
			TelephonyResult error;
			TelephonyResult errorRet =
				TelShellServiceClientWrapperFactory::GetInstance()->GetConditionError(&error);
			if (errorRet.GetCode() == TEL_OK)
				condition.SetCode(error.GetErrorCode());
		}
	}
	m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
		TEL_COMMON_LOGIC_EVENT_GENERAL_STATUS_RECHECK, condition.GetErrorCode(), -1));
	return 0;
}

/* 0x8103C586 */
int TelCommonLogicJobItem::SetBillingPlan()
{
	TelephonyResult ret;
	int billingPlan = m_param.value;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->SetBillingPlan(billingPlan);
	m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
		TEL_COMMON_LOGIC_EVENT_SET_BILLING_PLAN_FINISHED, ret.GetErrorCode(), -1));
	return 0;
}

/* 0x8103C708 */
int TelCommonLogicJobItem::GetRegistrationInfo()
{
	TelephonyResult ret;
	TelNetworkInfo info;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetNetRegistrationInfo(&info);
	paf::common::SharedPtr<TelCommonLogicNetworkInfoEvent> answer(
		new (telGetAllocator()) TelCommonLogicNetworkInfoEvent(
			TEL_COMMON_LOGIC_EVENT_REGISTRATION_INFO, ret.GetErrorCode(), -1));
	answer->SetEventData(info);
	m_answer = answer;
	return 0;
}

/* 0x8103C8B8 */
int TelCommonLogicJobItem::GetControlKeyState()
{
	TelephonyResult ret;
	int state = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetControlKeyState(&state);
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_CONTROL_KEY_STATE, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_CONTROL_KEY_STATE, state, -1));
	}
	return 0;
}

/* 0x8103CB52 */
int TelCommonLogicJobItem::GetPinStatus()
{
	TelephonyResult ret;
	int status = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetPinStatus(&status);
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_PIN_STATUS, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_PIN_STATUS, status, -1));
	}
	return 0;
}

/* 0x8103CDEC */
int TelCommonLogicJobItem::CheckSimCondition()
{
	TelephonyResult ret;
	int condition = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->CheckSimCondition(&condition);
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_SIM_CONDITION, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_SIM_CONDITION, condition, -1));
	}
	return 0;
}

/* 0x8103D086 */
int TelCommonLogicJobItem::GetWwan()
{
	TelephonyResult ret;
	bool enabled;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->IsEnableWwan(&enabled);
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_WWAN, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_WWAN, enabled, -1));
	}
	return 0;
}

/* 0x8103D324 */
int TelCommonLogicJobItem::GetFlightMode()
{
	TelephonyResult ret;
	int flightMode = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetFlightMode(&flightMode);
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_FLIGHT_MODE, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_FLIGHT_MODE, flightMode, -1));
	}
	return 0;
}

/* 0x8103D5BE: the antenna level, asked again while it is 0 */
int TelCommonLogicJobItem::GetAntennaLevel()
{
	TelephonyResult ret;
	int level = 0;

	for (int retry = 0; retry < kAntennaLevelRetries; ++retry) {
		if (IsCanceled())
			break;
		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetCurrentSignalLevel(&level);
		if (ret.GetCode() != TEL_OK)
			break;
		if (level > 0)
			break;
		paf::thread::Sleep(kAntennaLevelRetryInterval);
	}
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_ANTENNA_LEVEL, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_ANTENNA_LEVEL, level, -1));
	}
	return 0;
}

/* 0x8103D8A0 */
int TelCommonLogicJobItem::CheckBillingPlan()
{
	TelephonyResult ret;
	int billingPlan = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(&billingPlan);
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelCommonLogicProfilesEvent(
				TEL_COMMON_LOGIC_EVENT_CHECK_BILLING_PLAN_FINISHED, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelCommonLogicProfilesEvent(
				TEL_COMMON_LOGIC_EVENT_CHECK_BILLING_PLAN_FINISHED, billingPlan, -1));
	}
	return 0;
}

/* 0x8103DB8C */
int TelCommonLogicJobItem::InetConnect()
{
	TelephonyResult ret;
	TelNetConnectParam param;

	param.m_type = m_param.value;
	ret = TelNetCtrlAdapter::GetInstance()->Connect(&param);
	if (ret.GetCode() != TEL_OK)
		TEL_TRACE("InetConnect 0x%x\n", ret.GetCode());
	m_answer = paf::common::SharedPtr<TelEventInfo>(
		new (telGetAllocator()) TelCommonLogicProfilesEvent(
			TEL_COMMON_LOGIC_EVENT_INET_CONNECTED, ret.GetErrorCode(), -1));
	return 0;
}

/* 0x8103DD3E: the PDP context is released first when the SIM's operator asks for it */
int TelCommonLogicJobItem::InetDisconnect()
{
	TelephonyResult ret;

	if (telIsReleasePdpContextOperator()) {
		ret = TelShellServiceClientWrapperFactory::GetInstance()->ReleasePdpContext();
		if (ret.GetErrorCode() != TEL_OK) {
			m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
				TEL_COMMON_LOGIC_EVENT_INET_DISCONNECTED, ret.GetErrorCode(), -1));
			return 0;
		}
	}
	ret = TelNetCtrlAdapter::GetInstance()->Disconnect();
	m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
		TEL_COMMON_LOGIC_EVENT_INET_DISCONNECTED, ret.GetErrorCode(), -1));
	return 0;
}

/* 0x8103DFFA */
int TelCommonLogicJobItem::RestoreApnInfo()
{
	TelephonyResult ret = TelShellServiceClientWrapperFactory::GetInstance()->RestoreApnInfo();

	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FAILED, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FINISHED, ret.GetErrorCode(), -1));
	}
	return 0;
}

/* 0x8103E280 */
int TelCommonLogicJobItem::SetApnInfoSave()
{
	TelephonyResult ret = TelShellServiceClientWrapperFactory::GetInstance()->SetApnInfoSave(m_param.apnInfo);

	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FAILED, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FINISHED, ret.GetErrorCode(), -1));
	}
	return 0;
}

/* 0x8103E50A */
int TelCommonLogicJobItem::SetApnInfoWithBillingPlan()
{
	TelephonyResult ret = TelShellServiceClientWrapperFactory::GetInstance()->SetApnInfoWithBillingPlan(m_param.apnInfo);

	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FAILED, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_SHELL_SERVICE_EVENT_SET_APN_INFO_FINISHED, ret.GetErrorCode(), -1));
	}
	return 0;
}

/* 0x8103E794: the APN entries of the billing plan, and the current one */
int TelCommonLogicJobItem::GetApnInfoList()
{
	TelApnInfoListItems items;
	TelOperatorApnInfo current;
	TelephonyResult ret;
	{
		TelephonyResult listRet = TelShellServiceClientWrapperFactory::GetInstance()->GetApnInfoList(&items);

		if (listRet.GetCode() != TEL_OK)
			listRet.SetCode(TEL_OK);
		TelephonyResult currentRet = TelShellServiceClientWrapperFactory::GetInstance()->GetCurrentApnInfo(&current);
		if (listRet.GetCode() == TEL_OK && listRet.GetCode() == TEL_OK) {
			if (m_param.value != -1 || m_param.billingPlan != -1) {
				int billingPlan = 0;
				bool known = true;

				if (m_param.value == -1) {
					if (m_param.billingPlan != -1)
						billingPlan = m_param.billingPlan;
				} else {
					ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(&billingPlan);
					if (ret.GetCode() != TEL_OK)
						known = false;
				}
				if (known) {
					TelApnInfoListItems all(items);
					items.clear();
					TelApnInfoListUtil::FilterByBillingPlan(billingPlan, &all, &items);
				}
			}
		} else {
			ret = listRet.GetCode() != TEL_OK ? listRet : currentRet;
		}
	}

	paf::common::SharedPtr<TelCommonLogicApnInfoListEvent> answer(
		new (telGetAllocator()) TelCommonLogicApnInfoListEvent(
			TEL_COMMON_LOGIC_EVENT_GET_APN_INFO_LIST_FINISHED, ret.GetErrorCode(), -1));
	answer->SetItems(items);
	answer->SetCurrent(current);
	m_answer = answer;
	return 0;
}

/* 0x8103EB68 */
int TelCommonLogicJobItem::GetGeneralStatus()
{
	TelephonyResult ret;
	TelephonyResult condition;
	int status = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(&status);
	if (ret.GetCode() == TEL_OK) {
		ret.SetCode(status);
		if (status == kGeneralStatusConditionError) {
			TelephonyResult error;
			TelephonyResult errorRet =
				TelShellServiceClientWrapperFactory::GetInstance()->GetConditionError(&error);
			if (errorRet.GetCode() == TEL_OK)
				condition.SetCode(error.GetErrorCode());
		}
	}
	m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
		TEL_COMMON_LOGIC_EVENT_GENERAL_STATUS, ret.GetErrorCode(), condition.GetErrorCode()));
	return 0;
}

/* 0x8103ED60 */
int TelCommonLogicJobItem::GetInetState()
{
	TelephonyResult ret;
	int inetState = 0;
	int adhocState = 0;

	ret = TelNetCtrlAdapter::GetInstance()->GetInetState(&inetState);
	if (ret.GetCode() == TEL_OK) {
		ret = TelNetCtrlAdapter::GetInstance()->GetAdhocState(&adhocState);
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("GetAdhocState 0x%x\n", ret.GetCode());
	}
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_INET_STATE, ret.GetErrorCode(), -1));
	} else {
		m_answer = paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator()) TelEventInfo(
			TEL_COMMON_LOGIC_EVENT_INET_STATE, inetState, adhocState));
	}
	return 0;
}

/* 0x8103F028: the operator profiles, those of the billing plan when asked to */
int TelCommonLogicJobItem::GetProfiles()
{
	TelephonyResult ret;
	TelOperatorProfiles profiles;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetOperatorProfileList(1, &profiles);
	if (ret.GetCode() == TEL_OK) {
		if (profiles.size() == 0) {
			ret.SetCode(kNoProfileError);
		} else if (m_param.value != -1 && m_param.value != 0) {
			int billingPlan = 0;

			ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(&billingPlan);
			if (ret.GetCode() == TEL_OK) {
				TelOperatorProfiles all(profiles);
				profiles.clear();
				TelOperatorProfileUtil::FilterByBillingPlan(billingPlan, &all, &profiles);
			}
		}
	}
	if (ret.GetCode() != TEL_OK) {
		m_answer = paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelCommonLogicProfilesEvent(
				TEL_COMMON_LOGIC_EVENT_GET_PROFILES_FINISHED, ret.GetErrorCode(), -1));
	} else {
		paf::common::SharedPtr<TelCommonLogicProfilesEvent> answer(
			new (telGetAllocator()) TelCommonLogicProfilesEvent(
				TEL_COMMON_LOGIC_EVENT_GET_PROFILES_FINISHED, ret.GetErrorCode(), -1));
		answer->SetEventData(profiles);
		m_answer = answer;
	}
	return 0;
}

/* 0x8103F46C */
int TelCommonLogicJobItem::Run()
{
	if (IsCanceled())
		return 0;

	switch (m_jobType) {
	case JOB_GET_PROFILES:
		return GetProfiles();
	case JOB_GET_INET_STATE:
		return GetInetState();
	case JOB_GET_GENERAL_STATUS:
		return GetGeneralStatus();
	case JOB_GET_APN_INFO_LIST:
		return GetApnInfoList();
	case JOB_SET_APN_INFO_WITH_BILLING_PLAN:
		return SetApnInfoWithBillingPlan();
	case JOB_SET_APN_INFO_SAVE:
		return SetApnInfoSave();
	case JOB_RESTORE_APN_INFO:
		return RestoreApnInfo();
	case JOB_INET_DISCONNECT:
		return InetDisconnect();
	case JOB_INET_CONNECT:
		return InetConnect();
	case JOB_CHECK_BILLING_PLAN:
		return CheckBillingPlan();
	case JOB_GET_ANTENNA_LEVEL:
		return GetAntennaLevel();
	case JOB_GET_FLIGHT_MODE:
		return GetFlightMode();
	case JOB_GET_WWAN:
		return GetWwan();
	case JOB_CHECK_SIM_CONDITION:
		return CheckSimCondition();
	case JOB_GET_PIN_STATUS:
		return GetPinStatus();
	case JOB_GET_CONTROL_KEY_STATE:
		return GetControlKeyState();
	case JOB_GET_REGISTRATION_INFO:
		return GetRegistrationInfo();
	case JOB_SET_BILLING_PLAN:
		return SetBillingPlan();
	case JOB_RECHECK_GENERAL_STATUS:
		return RecheckGeneralStatus();
	case JOB_CHECK_SUPPORTED_SIM:
		return CheckSupportedSim();
	default:
		return 0;
	}
}

/* 0x8103F552 */
void TelCommonLogicJobItem::Finish(int result)
{
	if (m_answer.get() != NULL && !IsCanceled())
		NotifyObservers(*m_answer);
}

/* 0x8103F572 */
void TelCommonLogicJobItem::Cancel()
{
	if (m_jobType == JOB_INET_DISCONNECT || m_jobType == JOB_INET_CONNECT)
		m_cond.NotifyAll();
	paf::job::JobItem::Cancel();
}

/* 0x8103F592: the inet adapter's SceNetCtl callback, that ends a connect or disconnect */
__attribute__((noinline))
void TelCommonLogicJobItem::OnNetCtlCallback(const TelEventInfo &event)
{
	switch (m_jobType) {
	case JOB_INET_DISCONNECT:
		if (event.GetEventArg() == 3)
			m_cond.Notify();
		break;
	case JOB_INET_CONNECT:
		if (event.GetEventArg() == 2)
			m_cond.Notify();
		break;
	}
}

/* 0x8103F5CC */
void TelCommonLogicJobItem::OnNotify(const TelEventInfo &event)
{
	switch (event.GetEventId()) {
	case TelNetCtrlAdapterInterface::EVENT_NET_CTL_CALLBACK:
		OnNetCtlCallback(event);
		break;
	case TEL_SHELL_SERVICE_EVENT_RELEASE_PDP_CONTEXT_FINISHED:
	case TEL_SHELL_SERVICE_EVENT_RELEASE_PDP_CONTEXT_ENDED:
		m_cond.Notify();
		break;
	case TEL_SHELL_SERVICE_EVENT_RELEASE_PDP_CONTEXT_FAILED:
		m_error = kReleasePdpContextError;
		m_cond.Notify();
		break;
	}
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
