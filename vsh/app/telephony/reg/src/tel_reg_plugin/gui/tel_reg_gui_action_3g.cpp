/*
 * tel_reg_gui_action_3g.cpp: TelRegGuiAction3g (3.650.011-CEX: 0x8101ADCC..0x8101C32F).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/regmgr.h>
#include "tel_reg_gui_action_3g.h"
#include "tel_common_logic_action.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_shell_service_client_wrapper_factory.h"

using telephony::gui::common::TelCommonLogicProfilesEvent;
using telephony::gui::common::TelNetCtrlAdapter;
using telephony::gui::common::TelShellServiceClientWrapperFactory;
using telephony::gui::common::TEL_ERR_WAIT_CANCELED;
using telephony::gui::common::TEL_SHELL_SERVICE_EVENT_CONDITION_ERROR;

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the message page while a step runs */
const uint32_t kBusyMessage = 0x632B6733;
/* the message page when the connection failed, and the label of its button */
const uint32_t kConnectionFailedMessage = 0x59D5975F;
const int kConnectionFailedButtonLabel = (int)0x805BECA6;

/* the general logic's status while it starts up, and when it has a condition error */
const int kGeneralLogicStatusStarting = 0;
const int kGeneralLogicStatusConditionError = 4;
/* the shell service's events that end the general logic's start up */
const int kGeneralLogicStartedEvent = 0x20016;
/* how long the check waits for the general logic to start up (ms) */
const int kGeneralLogicStartTimeout = 20000;
/* the control key's state that keeps the SIM from being used */
const int kControlKeyLocked = 1;

/* the shell service's condition errors and the GUI errors they are shown as */
struct TelRegConditionError {
	int conditionError;
	int guiError;
};

const TelRegConditionError s_conditionErrors[] = {
	{ (int)0x801028B2, TEL_REG_GUI_ERR_SIM_UNAVAILABLE },
	{ (int)0x801028B5, TEL_REG_GUI_ERR_SIM_UNUSABLE },
	{ (int)0x801028B3, TEL_REG_GUI_ERR_SIM_UNUSABLE }
};

/* a phone number with the country code in front */
const char kCountryCodeUs = '1';

} /* namespace */

/* 0x8101ADCC */
TelRegGuiAction3g::TelRegGuiAction3g(paf::Plugin *plugin, TelRegGuiManager *guiManager)
	: TelRegGuiActionBase(plugin, guiManager)
{
}

/* 0x8101ADF0 */
TelRegGuiAction3g::~TelRegGuiAction3g()
{
}

/* 0x8101AE44 */
void TelRegGuiAction3g::PrepareProc()
{
	TelEventInfo event(TEL_REG_GUI_EVENT_PREPARE_PROC_FINISHED, 0, -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x8101AE90 */
void TelRegGuiAction3g::PreConnectionProc()
{
	m_processing = true;

	TelephonyResult ret;
	TelRegMessageGuiParam param;

	param.m_busy = true;
	param.m_messageId = kBusyMessage;
	param.m_buttonLabelId = 0;
	m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);

	TelObjectList<TelOperatorProfile> profiles;

	ret = CheckEnvironment();
	if (ret.GetCode() == TEL_OK) {
		ret = PrepareConnection();
		if (ret.GetCode() == TEL_OK) {
			ret = GetOperatorProfiles(&profiles);
			if (ret.GetCode() != TEL_OK)
				TEL_TRACE("PreConnectionProc 0x%x\n", ret.GetCode());
		}
	}
	m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
	m_processing = false;

	TelCommonLogicProfilesEvent event(TEL_REG_GUI_EVENT_PRE_CONNECTION_PROC_FINISHED,
		ret.GetErrorCode(), -1);

	event.SetEventData(profiles);
	NotifyObservers(event);
	m_aborted = false;
}

/* 0x8101B0A8 */
void TelRegGuiAction3g::PostConnectionProc()
{
	TelEventInfo event(TEL_REG_GUI_EVENT_POST_CONNECTION_PROC_FINISHED, 0, -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x8101B0F4 */
void TelRegGuiAction3g::PostConnectionFailedProc()
{
	TelephonyResult ret;

	m_processing = true;
	do {
		TelRegMessageGuiParam param;
		TelEventList events;

		param.m_busy = false;
		param.m_messageId = kConnectionFailedMessage;
		param.m_buttonLabelId = kConnectionFailedButtonLabel;
		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_MESSAGE_CLOSED, -1, -1)));
		ret = OpenGuiAndWait(TEL_REG_GUI_ID_MESSAGE, &param, &events);
		if (ret.GetCode() != TEL_OK) {
			TEL_TRACE("PostConnectionFailedProc 0x%x\n", ret.GetCode());
			break;
		}
	} while (0);
	m_processing = false;

	TelEventInfo event(TEL_REG_GUI_EVENT_POST_CONNECTION_FAILED_PROC_FINISHED,
		ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x8101B270 */
void TelRegGuiAction3g::TerminateProc()
{
	m_processing = true;

	TelephonyResult ret;
	TelRegMessageGuiParam param;

	param.m_busy = true;
	param.m_messageId = kBusyMessage;
	param.m_buttonLabelId = 0;
	m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
	ret = RestoreApnInfo();
	m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
	m_processing = false;
	NotifyExit();
	m_aborted = false;
}

/* 0x8101B30E */
void TelRegGuiAction3g::CancelProc()
{
	TelephonyResult ret;
	TelRegMessageGuiParam param;

	param.m_busy = true;
	param.m_buttonLabelId = 0;
	m_processing = true;
	param.m_messageId = kBusyMessage;
	m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
	ret = RestoreApnInfo();
	if (ret.GetCode() == TEL_OK)
		m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
	m_processing = false;

	TelEventInfo event(TEL_REG_GUI_EVENT_CANCEL_PROC_FINISHED, ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x8101B3D8 */
void TelRegGuiAction3g::NetworkConnectionProc()
{
	TelephonyResult ret;

	m_processing = true;
	ret = ConnectByOperatorProfiles();
	if (ret.GetCode() == TEL_ERR_WAIT_CANCELED)
		ret.SetCode(TEL_REG_GUI_ERR_CANCELED);
	else if (ret.GetCode() != TEL_OK)
		TEL_TRACE("NetworkConnectionProc 0x%x\n", ret.GetCode());
	m_processing = false;

	TelEventInfo event(TEL_REG_GUI_EVENT_NETWORK_CONNECTION_PROC_FINISHED, ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x8101B48C */
TelephonyResult TelRegGuiAction3g::GetOperatorSiteUrl(paf::string *url)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	paf::string siteUrl;
	char operatorSite[512];

	siteUrl = *url;
	sce_paf_memset(operatorSite, 0, sizeof(operatorSite));
	if (sceRegMgrGetKeyStr("/CONFIG/TEL", "operator_site", operatorSite, sizeof(operatorSite)) == 0) {
		siteUrl = telFormatString("%s", operatorSite);
		if (siteUrl.length() != 0) {
			*url = siteUrl;
			return ret;
		}
	}

	paf::string imei;
	paf::string iccid;
	TelPhoneNumber phoneNumber;
	TelephonyResult result = TelShellServiceClientWrapperFactory::GetInstance()->GetImei(&imei);

	if (result.GetCode() != TEL_OK)
		return ret;
	result = TelShellServiceClientWrapperFactory::GetInstance()->GetIccid(&iccid);
	if (result.GetCode() != TEL_OK)
		return ret;
	result = TelShellServiceClientWrapperFactory::GetInstance()->GetPhoneNumber(&phoneNumber);
	if (result.GetCode() != TEL_OK && result.GetCode() != TEL_ERR_NOT_AVAILABLE)
		return ret;
	if (!phoneNumber.IsEmpty()) {
		paf::string number(phoneNumber.GetDigits());

		if (number.at(0) == kCountryCodeUs)
			number = number.erase(0, 1);
		siteUrl = *url + telFormatString("?IMEI=%s&ICCID=%s&MSISDN=%s&OEM=%s&version=%s",
			imei.c_str(), iccid.c_str(), number.c_str(), "SCE", "2.0");
	} else {
		siteUrl = *url + telFormatString("?IMEI=%s&ICCID=%s&OEM=%s&version=%s", imei.c_str(),
			iccid.c_str(), "SCE", "2.0");
	}
	*url = siteUrl;
	return ret;
}

/* 0x8101B9BE */
TelephonyResult TelRegGuiAction3g::CheckEnvironment()
{
	TelephonyResult ret;

	/* a failed check shows its error and ends here */
	do {
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int status = kGeneralLogicStatusStarting;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(&status);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (status == kGeneralLogicStatusStarting) {
			TelEventList events;

			events.push_back(paf::common::SharedPtr<TelEventInfo>(
				new (telGetAllocator()) TelEventInfo(kGeneralLogicStartedEvent, -1, -1)));
			events.push_back(paf::common::SharedPtr<TelEventInfo>(
				new (telGetAllocator()) TelEventInfo(kGeneralLogicStartedEvent + 1, -1, -1)));
			events.push_back(paf::common::SharedPtr<TelEventInfo>(
				new (telGetAllocator()) TelEventInfo(kGeneralLogicStartedEvent + 2, -1, -1)));
			events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
				TelEventInfo(TEL_SHELL_SERVICE_EVENT_CONDITION_ERROR, -1, -1)));
			m_mutex.Lock();
			if (m_aborted) {
				ret.SetCode(TEL_ERR_WAIT_CANCELED);
				m_mutex.Unlock();
				return ret;
			}
			ret = m_eventCond.WaitForEvents(kGeneralLogicStartTimeout, &events);
			m_mutex.Unlock();
			if (ret.GetCode() != TEL_OK) {
				ShowErrorDialog(ret.GetErrorCode(), true);
				break;
			}
			if (events[0]->GetEventId() == TEL_SHELL_SERVICE_EVENT_CONDITION_ERROR)
				status = kGeneralLogicStatusConditionError;
		}
		if (status == kGeneralLogicStatusConditionError) {
			TelephonyResult conditionError;
			TelephonyResult result = TelShellServiceClientWrapperFactory::GetInstance()
				->GetConditionError(&conditionError);

			if (result.GetCode() != TEL_OK)
				return result;
			ret = conditionError;
			for (unsigned int i = 0; i < sizeof(s_conditionErrors) / sizeof(s_conditionErrors[0]);
			     i++) {
				if (conditionError.GetErrorCode() == s_conditionErrors[i].conditionError)
					ret.SetCode(s_conditionErrors[i].guiError);
			}
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int flightMode = 0;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetFlightMode(&flightMode);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (flightMode != 0) {
			bool wlanEnabled = false;

			ret = TelNetCtrlAdapter::GetInstance()->IsWlanEnabled(&wlanEnabled);
			if (ret.GetCode() != TEL_OK) {
				ShowErrorDialog(ret.GetErrorCode(), true);
				break;
			}
			if (!wlanEnabled) {
				ret.SetCode(TEL_REG_GUI_ERR_FLIGHT_MODE);
				ShowErrorDialog(ret.GetErrorCode(), true);
				break;
			}
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		bool wwanEnabled = false;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->IsEnableWwan(&wwanEnabled);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (!wwanEnabled) {
			ret.SetCode(TEL_REG_GUI_ERR_WWAN_DISABLED);
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int simCondition = 0;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->CheckSimCondition(&simCondition);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (simCondition != 0) {
			ret.SetCode(TEL_REG_GUI_ERR_SIM_UNAVAILABLE);
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}
		ret = AuthenticatePin();
		if (ret.GetCode() != TEL_OK)
			break;
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int controlKeyState;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetControlKeyState(
			&controlKeyState);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (controlKeyState == kControlKeyLocked) {
			ret.SetCode(TEL_REG_GUI_ERR_SIM_UNUSABLE);
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		TelObjectList<TelOperatorProfile> profiles;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetOperatorProfileList(0,
			&profiles);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
		if (profiles.size() == 0) {
			ret.SetCode(TEL_REG_GUI_ERR_NO_PROFILE);
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
		}
	} while (0);
	return ret;
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
