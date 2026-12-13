/*
 * tel_reg_gui_action_default.cpp: TelRegGuiActionDefault (3.650.011-CEX: 0x81024CB8..0x8102541F).
 */
#include <stddef.h>
#include <scetypes.h>
#include "tel_reg_gui_action_default.h"
#include "tel_reg_gui_page_base.h"
#include "tel_shell_service_client_wrapper_factory.h"

using telephony::gui::common::TelShellServiceClientWrapperFactory;
using telephony::gui::common::TEL_ERR_WAIT_CANCELED;

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the general logic's status when it has a condition error */
const int kGeneralLogicStatusConditionError = 4;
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

} /* namespace */

/* 0x81024CB8 */
TelRegGuiActionDefault::TelRegGuiActionDefault(paf::Plugin *plugin, TelRegGuiManager *guiManager)
	: TelRegGuiActionBase(plugin, guiManager)
{
}

/* 0x81024CDC */
TelRegGuiActionDefault::~TelRegGuiActionDefault()
{
}

/* 0x81024D30 */
void TelRegGuiActionDefault::PrepareProc()
{
	TelEventInfo event(TEL_REG_GUI_EVENT_PREPARE_PROC_FINISHED, 0, -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x81024D7C */
TelephonyResult TelRegGuiActionDefault::CheckApnEnvironment()
{
	TelephonyResult ret;

	/* a failed check shows its error and ends here */
	do {
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int status = 0;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(&status);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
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
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int flightMode = 0;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetFlightMode(&flightMode);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
		}
		if (flightMode != 0) {
			ret.SetCode(TEL_REG_GUI_ERR_FLIGHT_MODE);
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		bool wwanEnabled = false;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->IsEnableWwan(&wwanEnabled);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
		}
		if (!wwanEnabled) {
			ret.SetCode(TEL_REG_GUI_ERR_WWAN_DISABLED);
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int simCondition = 0;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->CheckSimCondition(&simCondition);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
		}
		if (simCondition != 0) {
			ret.SetCode(TEL_REG_GUI_ERR_SIM_UNAVAILABLE);
			ShowErrorDialog(ret.GetErrorCode(), false);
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
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
		}
		if (controlKeyState == kControlKeyLocked) {
			ret.SetCode(TEL_REG_GUI_ERR_SIM_UNUSABLE);
			ShowErrorDialog(ret.GetErrorCode(), false);
			break;
		}

		TelObjectList<TelOperatorApnInfo> apnInfoList;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetApnInfoList(&apnInfoList);
		/* no list saved yet is not an error */
		if (ret.GetCode() == TEL_ERR_IO_FAILED) {
			ret.SetCode(TEL_OK);
		} else if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret, false);
			break;
		}
		if (apnInfoList.size() == 0) {
			ret.SetCode(TEL_REG_GUI_ERR_NO_PROFILE);
			ShowErrorDialog(ret, false);
			break;
		}
	} while (0);
	return ret;
}

/* 0x810252D6 */
void TelRegGuiActionDefault::CheckEnvProc()
{
	TelephonyResult ret;

	m_processing = true;
	ret = CheckApnEnvironment();
	m_processing = false;

	TelEventInfo event(TEL_REG_GUI_EVENT_CHECK_ENV_PROC_FINISHED, ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x8102535C */
void TelRegGuiActionDefault::SetApnProc(const TelOperatorApnInfo &apn)
{
	TelephonyResult ret;

	TelRegGuiPageBase::ShowBusyIndicator();
	ret = SetApnInfo(apn);
	{
		TelEventInfo event(TEL_REG_GUI_EVENT_SET_APN_PROC_FINISHED, ret.GetErrorCode(), -1);

		NotifyObservers(event);
		m_aborted = false;
	}
	TelRegGuiPageBase::HideBusyIndicator();
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
