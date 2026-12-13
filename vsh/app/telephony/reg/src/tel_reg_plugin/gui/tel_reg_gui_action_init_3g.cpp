/*
 * tel_reg_gui_action_init_3g.cpp: TelRegGuiActionInit3g
 * (3.650.011-CEX: 0x810202D4..0x810210F9).
 */
#include <stddef.h>
#include <scetypes.h>
#include <plugin.h>
#include <regmgr/regmgr.h>
#include "tel_reg_gui_action_init_3g.h"
#include "tel_common_logic_action.h"
#include "tel_shell_service_client_wrapper_factory.h"

using telephony::gui::common::TelCommonLogicProfilesEvent;
using telephony::gui::common::TelShellServiceClientWrapperFactory;
using telephony::gui::common::TEL_ERR_WAIT_CANCELED;
using telephony::gui::common::TEL_ERR_WAIT_TIMEOUT;

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the message pages when the connection is made and when it failed, and the error they
   show */
const uint32_t kConnectedMessage = 0x35F4C5F6;
const uint32_t kConnectionFailedMessage = 0x59D5975F;
const int kConnectionMessageError = (int)0x805BECA6;
/* the message page while the step is canceled */
const uint32_t kCancelingMessage = 0x82AB838F;
/* how the message pages come in and go out */
const int kMessagePageIn = 2;
const int kMessagePageOut = 1;
const int kCancelingPageIn = 1;
const int kCancelingPageOut = 2;

/* a phone number with the country code in front */
const char kCountryCodeUs = '1';

} /* namespace */

/* 0x810202D4 */
TelRegGuiActionInit3g::TelRegGuiActionInit3g(paf::Plugin *plugin, TelRegGuiManager *guiManager)
	: TelRegGuiActionInitBase(plugin, guiManager)
{
}

/* 0x810202F8 */
TelRegGuiActionInit3g::~TelRegGuiActionInit3g()
{
}

/* 0x8102034C */
void TelRegGuiActionInit3g::PrepareProc()
{
	TelephonyResult ret;
	int notification = TEL_REG_INIT_NOTIFY_FAILED;

	m_processing = true;
	ret = WaitForGeneralLogic();
	if (ret.GetCode() == TEL_ERR_WAIT_TIMEOUT) {
		NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
		return;
	}
	ret = CheckSimCondition();
	if (ret.GetCode() == TEL_REG_GUI_ERR_SIM_UNAVAILABLE) {
		m_plugin->Notify(TEL_REG_INIT_NOTIFY_READY);
		NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
		return;
	}
	if (ret.GetCode() == TEL_REG_GUI_ERR_BACK) {
		m_plugin->Notify(TEL_REG_INIT_NOTIFY_READY);
		NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_BACK);
		return;
	}
	if (ret.GetCode() == TEL_REG_GUI_ERR_POWER_OFF)
		return;
	if (ret.GetCode() != TEL_OK) {
		NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
		return;
	}
	ret = CheckEnvironment();
	if (ret.GetCode() != TEL_OK) {
		NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
		return;
	}
	m_processing = false;
	if (ret.GetCode() == TEL_OK)
		notification = TEL_REG_INIT_NOTIFY_READY;
	m_plugin->Notify(notification);

	TelEventInfo event(TEL_REG_GUI_EVENT_PREPARE_PROC_FINISHED, ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x810204F8 */
void TelRegGuiActionInit3g::PreConnectionProc()
{
	TelephonyResult ret;

	m_processing = true;

	TelObjectList<TelOperatorProfile> profiles;

	ret = GetOperatorProfiles(&profiles);
	if (ret.GetCode() != TEL_OK)
		TEL_TRACE("PreConnectionProc 0x%x\n", ret.GetCode());
	m_processing = false;

	TelCommonLogicProfilesEvent event(TEL_REG_GUI_EVENT_PRE_CONNECTION_PROC_FINISHED,
		ret.GetErrorCode(), -1);

	event.SetEventData(profiles);
	NotifyObservers(event);
	m_aborted = false;
}

/* 0x81020696 */
void TelRegGuiActionInit3g::PostConnectionProc()
{
	TelephonyResult ret;

	m_processing = true;
	do {
		TelEventList events;
		TelRegMessageGuiForInitParam param = { kConnectedMessage, kConnectionMessageError, false,
			kMessagePageIn, kMessagePageOut };

		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_MESSAGE_CLOSED, -1, -1)));
		ret = OpenGuiAndWait(TEL_REG_GUI_ID_MESSAGE, &param, &events);
		if (ret.GetCode() != TEL_OK) {
			TEL_TRACE("PostConnectionProc 0x%x\n", ret.GetCode());
			break;
		}
	} while (0);
	m_processing = false;

	TelEventInfo event(TEL_REG_GUI_EVENT_POST_CONNECTION_PROC_FINISHED, ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x81020818 */
void TelRegGuiActionInit3g::PostConnectionFailedProc()
{
	TelephonyResult ret;

	m_processing = true;
	do {
		TelEventList events;
		TelRegMessageGuiForInitParam param = { kConnectionFailedMessage, kConnectionMessageError,
			false, kMessagePageIn, kMessagePageOut };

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

/* 0x8102099A */
void TelRegGuiActionInit3g::TerminateProc()
{
	TelephonyResult ret;

	m_processing = true;
	ret = RestoreApnInfo();
	if (ret.GetCode() != TEL_OK)
		TEL_TRACE("TerminateProc 0x%x\n", ret.GetCode());
	m_processing = false;
	NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
	m_aborted = false;
}

/* 0x81020A06 */
void TelRegGuiActionInit3g::CancelProc()
{
	TelephonyResult ret;
	TelRegMessageGuiForInitParam param = { kCancelingMessage, 0, true, kCancelingPageIn,
		kCancelingPageOut };

	m_processing = true;
	m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
	ret = RestoreApnInfo();
	m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
	m_processing = false;

	TelEventInfo event(TEL_REG_GUI_EVENT_CANCEL_PROC_FINISHED, ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x81020ACA */
void TelRegGuiActionInit3g::BackProc()
{
	NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_BACK);
}

/* 0x81020AD8 */
void TelRegGuiActionInit3g::NetworkConnectionProc()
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

/* 0x81020B8C */
TelephonyResult TelRegGuiActionInit3g::GetOperatorSiteUrl(paf::string *url)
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

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
