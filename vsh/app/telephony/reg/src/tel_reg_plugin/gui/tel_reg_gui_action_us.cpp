/*
 * tel_reg_gui_action_us.cpp: TelRegGuiActionUs (3.650.011-CEX: 0x81025420..0x81026D7D).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/regmgr.h>
#include "tel_reg_gui_action_us.h"
#include "tel_common_logic_action.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_power_tick_timer.h"
#include "tel_shell_service_client_wrapper_factory.h"

using telephony::gui::common::TelCommonLogicProfilesEvent;
using telephony::gui::common::TelNetCtrlAdapter;
using telephony::gui::common::TelShellServiceClientWrapperFactory;
using telephony::gui::common::TEL_ERR_WAIT_CANCELED;
using telephony::gui::common::TelNetConnectParam;
using telephony::gui::common::TelPowerTickTimer;

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the message page while a step runs */
const uint32_t kBusyMessage = 0x632B6733;
/* the message page when the connection failed, and the label of its button */
const uint32_t kConnectionFailedMessage = 0x59D5975F;
const int kConnectionFailedButtonLabel = (int)0x805BECA6;

/* a phone number with the country code in front */
const char kCountryCodeUs = '1';

} /* namespace */

/* 0x81025420 */
TelRegGuiActionUs::TelRegGuiActionUs(paf::Plugin *plugin, TelRegGuiManager *guiManager)
	: TelRegGuiActionBase(plugin, guiManager)
{
}

/* 0x81025444 */
TelRegGuiActionUs::~TelRegGuiActionUs()
{
}

/* 0x81025498 */
void TelRegGuiActionUs::PrepareProc()
{
	TelEventInfo event(TEL_REG_GUI_EVENT_PREPARE_PROC_FINISHED, 0, -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x810254E4 */
void TelRegGuiActionUs::PreConnectionProc()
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

/* 0x810256FC */
void TelRegGuiActionUs::PostConnectionProc()
{
	TelEventInfo event(TEL_REG_GUI_EVENT_POST_CONNECTION_PROC_FINISHED, 0, -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x81025748 */
void TelRegGuiActionUs::PostConnectionFailedProc()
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

/* 0x810258C4 */
void TelRegGuiActionUs::TerminateProc()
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

/* 0x81025962 */
void TelRegGuiActionUs::CancelProc()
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

/* 0x81025A2C */
void TelRegGuiActionUs::NetworkConnectionProc()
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

/* 0x81025AE0 */
TelephonyResult TelRegGuiActionUs::GetOperatorSiteUrl(paf::string *url)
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
		siteUrl = *url + telFormatString("?IMEI=%s&ICCID=%s&MSISDN=%s", imei.c_str(),
			iccid.c_str(), number.c_str());
	} else {
		siteUrl = *url + telFormatString("?IMEI=%s&ICCID=%s", imei.c_str(),
			iccid.c_str());
	}
	*url = siteUrl;
	return ret;
}

/* 0x81025FEA */
TelephonyResult TelRegGuiActionUs::ConnectByOperatorProfiles()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	/* the system stays awake while the profiles are tried */
	TelPowerTickTimer powerTick;

	do {
		TelObjectList<TelOperatorProfile> profiles;

		ret = GetOperatorProfiles(&profiles);
		if (ret.GetCode() == TEL_ERR_WAIT_CANCELED)
			return ret;
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
		}
		for (paf::vector<TelOperatorProfile>::iterator it = profiles.begin(); it != profiles.end();
		     ++it) {
			TelOperatorNetworkSetting setting;
			bool connected;

			it->GetNetworkSetting(&setting);
			if (setting.GetNetworkType() == TEL_NETWORK_SETTING_WEB) {
				paf::string apn;
				paf::string userId;
				paf::string password;

				it->GetApnCredentials(&apn, &userId, &password);

				TelOperatorApnInfo apnInfo(TelephonyOperator(apn, userId, password));

				ret = TelShellServiceClientWrapperFactory::GetInstance()->SetApnInfoSave(apnInfo);
				if (ret.GetCode() == TEL_ERR_WAIT_CANCELED)
					return ret;
				if (ret.GetCode() != TEL_OK) {
					ShowErrorDialog(ret.GetErrorCode(), false);
					break;
				}
				ret = DisconnectNetwork();
				if (ret.GetCode() == TEL_ERR_WAIT_CANCELED)
					return ret;
				if (ret.GetCode() != TEL_OK) {
					ShowErrorDialog(ret.GetErrorCode(), false);
					break;
				}
				connected = true;
			} else if (setting.GetNetworkType() == TEL_NETWORK_SETTING_APN) {
				paf::string apn;
				paf::string userId;
				paf::string password;

				it->GetApnCredentials(&apn, &userId, &password);

				TelOperatorApnInfo apnInfo(TelephonyOperator(apn, userId, password));

				ret = TelShellServiceClientWrapperFactory::GetInstance()->SetApnInfoSave(apnInfo);
				if (ret.GetCode() == TEL_ERR_WAIT_CANCELED)
					return ret;
				if (ret.GetCode() != TEL_OK) {
					ShowErrorDialog(ret.GetErrorCode(), false);
					break;
				}
				ret = DisconnectNetwork();
				if (ret.GetCode() == TEL_ERR_WAIT_CANCELED)
					return ret;
				if (ret.GetCode() != TEL_OK) {
					ShowErrorDialog(ret.GetErrorCode(), false);
					break;
				}

				TelNetConnectParam param;

				param.m_type = TelNetConnectParam::TYPE_PHONE;
				ret = TelNetCtrlAdapter::GetInstance()->Connect(&param);
				if (ret.GetCode() == TEL_ERR_WAIT_CANCELED)
					return ret;
				connected = ret.GetCode() == TEL_OK;
			} else {
				ret.SetCode(TEL_REG_GUI_ERR_UNKNOWN_NETWORK_SETTING);
				ShowErrorDialog(ret.GetErrorCode(), false);
				break;
			}

			if (connected) {
				paf::string url;

				it->GetRegistrationUrl(&url);
				ret = GetOperatorSiteUrl(&url);
				if (ret.GetCode() != TEL_OK) {
					ShowErrorDialog(ret.GetErrorCode(), false);
					break;
				}

				TelRegWebGuiParam webParam;

				webParam.m_url = url;
				m_guiManager->UpdateGui(TEL_REG_GUI_ID_WEB, &webParam);

				TelEventList events;

				events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
					TelEventInfo(TEL_REG_GUI_EVENT_WEB_REGISTRATION_FAILED, -1, -1)));
				events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
					TelEventInfo(TEL_REG_GUI_EVENT_WEB_REGISTRATION_FINISHED, -1, -1)));
				events.push_back(paf::common::SharedPtr<TelEventInfo>(
					new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_CANCELED, -1, -1)));
				m_mutex.Lock();
				if (m_aborted) {
					ret.SetCode(TEL_ERR_WAIT_CANCELED);
					m_mutex.Unlock();
					return ret;
				}
				ret = m_eventCond.WaitForEvents(0, &events);
				m_mutex.Unlock();
				if (ret.GetCode() != TEL_OK)
					continue;
				if (events.at(0)->GetEventId() == TEL_REG_GUI_EVENT_WEB_REGISTRATION_FAILED) {
					TelRegWebGuiParam emptyParam;

					m_guiManager->UpdateGui(TEL_REG_GUI_ID_WEB, &emptyParam);
					ret.SetCode(TEL_REG_GUI_ERR_WEB_REGISTRATION_FAILED);
					continue;
				} else {
					if (events.at(0)->GetEventId() == TEL_REG_GUI_EVENT_CANCELED) {
						ret.SetCode(TEL_REG_GUI_ERR_CANCELED);
						return ret;
					}
					break;
				}
			} else {
				TelRegWebGuiParam emptyParam;

				m_guiManager->UpdateGui(TEL_REG_GUI_ID_WEB, &emptyParam);
			}
		}
	} while (0);
	return ret;
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
