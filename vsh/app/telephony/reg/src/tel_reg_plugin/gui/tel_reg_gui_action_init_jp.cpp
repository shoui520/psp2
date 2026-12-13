/*
 * tel_reg_gui_action_init_jp.cpp: TelRegGuiActionInitJp
 * (3.650.011-CEX: 0x810237E0..0x810245E3).
 */
#include <stddef.h>
#include <scetypes.h>
#include <plugin.h>
#include "tel_reg_gui_action_init_jp.h"
#include "tel_common_logic_action.h"
#include "tel_shell_service_client_wrapper_factory.h"

using telephony::gui::common::TelCommonLogicProfilesEvent;
using telephony::gui::common::TEL_COMMON_LOGIC_EVENT_RUN_BILLING_PLAN_CHECK_FINISHED;
using telephony::gui::common::TEL_COMMON_LOGIC_EVENT_RUN_NETWORK_REGISTRATION_CHECK_FINISHED;
using telephony::gui::common::TEL_COMMON_LOGIC_RESULT_NET_REGISTRATION_TIMEOUT;
using telephony::gui::common::TEL_COMMON_LOGIC_RESULT_NO_BILLING_PLAN;
using telephony::gui::common::TEL_COMMON_LOGIC_RESULT_NO_SERVICE_PLAN;
using telephony::gui::common::TEL_COMMON_LOGIC_RESULT_OUT_OF_SERVICE;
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

/* the message page while the billing plan is checked */
const uint32_t kBillingPlanCheckMessage = 0xB4C8C319;

/* how long the checks may take (ms) */
const int kNetworkRegistrationCheckTimeout = 60000;
const int kBillingPlanCheckTimeout = 180000;

/* the shell service's billing plan before one is set */
const int kBillingPlanNone = 0;

} /* namespace */

/* 0x810237E0 */
TelRegGuiActionInitJp::TelRegGuiActionInitJp(paf::Plugin *plugin, TelRegGuiManager *guiManager)
	: TelRegGuiActionInitBase(plugin, guiManager)
{
}

/* 0x81023804 */
TelRegGuiActionInitJp::~TelRegGuiActionInitJp()
{
}

/* inlined into RunBillingPlanCheck */
inline void TelRegGuiActionInitJp::WaitForBillingPlanCheck(TelephonyResult &ret)
{
	ret = m_mediator.RunNetworkRegistrationCheck();
	{
		TelEventList events;

		events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
			TelEventInfo(TEL_COMMON_LOGIC_EVENT_RUN_NETWORK_REGISTRATION_CHECK_FINISHED, -1, -1)));
		m_mutex.Lock();
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			m_mutex.Unlock();
			return;
		}
		ret = m_eventCond.WaitForEvents(kNetworkRegistrationCheckTimeout, &events);
		m_mutex.Unlock();
		if (ret.GetCode() != TEL_OK)
			return;
		if (events.at(0)->GetEventArg() != 0) {
			if (events.at(0)->GetEventArg() == TEL_COMMON_LOGIC_RESULT_NET_REGISTRATION_TIMEOUT) {
				ret.SetCode(TEL_REG_GUI_ERR_NET_REGISTRATION_TIMEOUT);
				return;
			}
			ret.SetCode(events.at(0)->GetEventResult());
			return;
		}
	}
	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return;
	}
	ret = m_mediator.RunBillingPlanCheck();

	TelEventList events;

	events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
		TelEventInfo(TEL_COMMON_LOGIC_EVENT_RUN_BILLING_PLAN_CHECK_FINISHED, -1, -1)));
	m_mutex.Lock();
	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		m_mutex.Unlock();
		return;
	}
	ret = m_eventCond.WaitForEvents(kBillingPlanCheckTimeout, &events);
	m_mutex.Unlock();
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret);
		return;
	}
	if (events.at(0)->GetEventArg() != 0) {
		if (events.at(0)->GetEventArg() == TEL_COMMON_LOGIC_RESULT_OUT_OF_SERVICE) {
			ret.SetCode(TEL_REG_GUI_ERR_OUT_OF_SERVICE);
			return;
		}
		if (events.at(0)->GetEventArg() == TEL_COMMON_LOGIC_RESULT_NO_SERVICE_PLAN) {
			ret.SetCode(TEL_REG_GUI_ERR_NO_PROFILE);
			return;
		}
		if (events.at(0)->GetEventArg() == TEL_COMMON_LOGIC_RESULT_NO_BILLING_PLAN) {
			ret.SetCode(TEL_REG_GUI_ERR_NO_PROFILE);
			return;
		}
		ret.SetCode(events.at(0)->GetEventResult());
		return;
	}
}

/* 0x81023858 */
TelephonyResult TelRegGuiActionInitJp::RunBillingPlanCheck()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	TelRegMessageGuiForInitParam param = { kBillingPlanCheckMessage, 0, true, kMessagePageIn,
		kMessagePageOut };

	m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}
	WaitForBillingPlanCheck(ret);
	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}
	m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
	return ret;
}

/* inlined into PrepareProc */
inline TelephonyResult TelRegGuiActionInitJp::CheckBillingPlan()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		int billingPlan;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(&billingPlan);
		if (ret.GetCode() != TEL_OK)
			ShowErrorDialog(ret.GetErrorCode());
		else if (billingPlan == kBillingPlanNone)
			ret.SetCode(TEL_REG_GUI_ERR_BILLING_PLAN_NOT_SET);
	}
	return ret;
}

/* 0x81023CC0 */
void TelRegGuiActionInitJp::PrepareProc()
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
	if (CheckBillingPlan().GetCode() != TEL_OK) {
		ret = RunBillingPlanCheck();
		if (ret.GetCode() != TEL_OK) {
			NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
			return;
		}
	}
	m_processing = false;
	if (ret.GetCode() == TEL_OK)
		notification = TEL_REG_INIT_NOTIFY_READY;
	m_plugin->Notify(notification);

	TelEventInfo event(TEL_REG_GUI_EVENT_PREPARE_PROC_FINISHED, ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x81023F22 */
void TelRegGuiActionInitJp::PreConnectionProc()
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

/* 0x810240C0 */
void TelRegGuiActionInitJp::PostConnectionProc()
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

/* 0x81024242 */
void TelRegGuiActionInitJp::PostConnectionFailedProc()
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

/* 0x810243C4 */
void TelRegGuiActionInitJp::TerminateProc()
{
	TelephonyResult ret;

	ret = RestoreApnInfo();
	if (ret.GetCode() != TEL_OK)
		TEL_TRACE("TerminateProc 0x%x\n", ret.GetCode());
	NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
	m_aborted = false;
}

/* 0x81024426 */
void TelRegGuiActionInitJp::CancelProc()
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

/* 0x810244EA */
void TelRegGuiActionInitJp::BackProc()
{
	NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_BACK);
}

/* 0x810244F8 */
void TelRegGuiActionInitJp::NetworkConnectionProc()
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

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
