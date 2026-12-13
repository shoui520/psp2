/*
 * tel_reg_gui_action_init_default.cpp: TelRegGuiActionInitDefault
 * (3.650.011-CEX: 0x810245E4..0x81024CB7).
 */
#include <stddef.h>
#include <scetypes.h>
#include <plugin.h>
#include "tel_reg_gui_action_init_default.h"
#include "tel_shell_service_client_wrapper_factory.h"

using telephony::gui::common::TelShellServiceClientWrapperFactory;
using telephony::gui::common::TEL_ERR_WAIT_TIMEOUT;

namespace telephony {
namespace reg {
namespace gui {

/* 0x810245E4 */
TelRegGuiActionInitDefault::TelRegGuiActionInitDefault(paf::Plugin *plugin,
	TelRegGuiManager *guiManager)
	: TelRegGuiActionInitBase(plugin, guiManager)
{
}

/* 0x81024608 */
TelRegGuiActionInitDefault::~TelRegGuiActionInitDefault()
{
}

/* 0x8102465C */
void TelRegGuiActionInitDefault::PrepareProc()
{
	TelephonyResult ret;
	int notification = TEL_REG_INIT_NOTIFY_FAILED;

	m_processing = true;
	for (;;) {
		ret = Show3gStartGui();
		if (ret.GetCode() == TEL_REG_GUI_ERR_BACK) {
			NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_BACK);
			return;
		}
		if (ret.GetCode() != TEL_OK) {
			NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
			return;
		}
		m_plugin->Notify(TEL_REG_INIT_NOTIFY_READY);
		ret = WaitForGeneralLogic();
		if (ret.GetCode() == TEL_ERR_WAIT_TIMEOUT) {
			NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
			return;
		}
		ret = CheckSimCondition();
		if (ret.GetCode() != TEL_REG_GUI_ERR_BACK)
			break;
	}
	if (ret.GetCode() == TEL_REG_GUI_ERR_POWER_OFF)
		return;
	if (ret.GetCode() != TEL_OK) {
		NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
		return;
	}
	ret = AuthenticatePin();
	if (ret.GetCode() != TEL_OK) {
		NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
		return;
	}
	ret = CheckApnInfoList();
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

/* 0x81024854 */
void TelRegGuiActionInitDefault::TerminateProc()
{
	NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
	m_aborted = false;
}

/* 0x8102486A */
void TelRegGuiActionInitDefault::SetApnProc(const TelOperatorApnInfo &apn)
{
	TelephonyResult ret;

	m_processing = true;
	ret = SetApnInfo(apn);
	m_processing = false;
	NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
	m_aborted = false;
}

/* 0x810248DA */
void TelRegGuiActionInitDefault::BackProc()
{
	TelEventInfo event(TEL_REG_GUI_EVENT_BACK_PROC_FINISHED, 0, -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x81024926 */
TelephonyResult TelRegGuiActionInitDefault::Show3gStartGui()
{
	TelephonyResult ret;
	TelEventList events;
	TelReg3gStartGuiParam param;

	events.push_back(paf::common::SharedPtr<TelEventInfo>(
		new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_NEXT, -1, -1)));
	events.push_back(paf::common::SharedPtr<TelEventInfo>(
		new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_BACK, -1, -1)));
	ret = OpenGuiAndWait(TEL_REG_GUI_ID_3G_START, &param, &events);
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret);
		return ret;
	}
	if (events.at(0)->GetEventId() == TEL_REG_GUI_EVENT_BACK)
		ret.SetCode(TEL_REG_GUI_ERR_BACK);
	return ret;
}

/* 0x81024B36 */
TelephonyResult TelRegGuiActionInitDefault::CheckApnInfoList()
{
	TelephonyResult ret;
	TelObjectList<TelOperatorApnInfo> apnInfoList;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetApnInfoList(&apnInfoList);
	if (ret.GetCode() != TEL_OK)
		return ret;
	if (apnInfoList.size() == 0)
		ret.SetCode(TEL_REG_GUI_ERR_NO_APN_INFO);
	for (TelObjectList<TelOperatorApnInfo>::iterator it = apnInfoList.begin();
	     it != apnInfoList.end(); it++) {
		if (it->IsAutoSelectable()) {
			ret.SetCode(TEL_REG_GUI_ERR_APN_AUTO_SELECTABLE);
			return ret;
		}
	}
	return ret;
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
