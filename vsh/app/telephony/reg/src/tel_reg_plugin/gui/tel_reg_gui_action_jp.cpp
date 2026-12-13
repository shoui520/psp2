/*
 * tel_reg_gui_action_jp.cpp: TelRegGuiActionJp (3.650.011-CEX: 0x8101F2AC..0x810202D3).
 */
#include <stddef.h>
#include <scetypes.h>
#include "tel_reg_gui_action_jp.h"
#include "tel_reg_gui_page_base.h"
#include "tel_common_logic_action.h"
#include "tel_shell_service_client_wrapper_factory.h"

using telephony::gui::common::TelCommonLogicProfilesEvent;
using telephony::gui::common::TelShellServiceClientWrapperFactory;
using telephony::gui::common::TEL_COMMON_LOGIC_EVENT_RUN_BILLING_PLAN_CHECK_FINISHED;
using telephony::gui::common::TEL_COMMON_LOGIC_EVENT_RUN_NETWORK_REGISTRATION_CHECK_FINISHED;
using telephony::gui::common::TEL_COMMON_LOGIC_RESULT_NET_REGISTRATION_TIMEOUT;
using telephony::gui::common::TEL_COMMON_LOGIC_RESULT_NO_BILLING_PLAN;
using telephony::gui::common::TEL_COMMON_LOGIC_RESULT_NO_SERVICE_PLAN;
using telephony::gui::common::TEL_COMMON_LOGIC_RESULT_OUT_OF_SERVICE;
using telephony::gui::common::TEL_ERR_WAIT_CANCELED;

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the message page while a step runs, and while the billing plan is checked */
const uint32_t kBusyMessage = 0x632B6733;
const uint32_t kBillingPlanCheckMessage = 0xB4C8C319;
/* the message page when the connection failed (before and after the plan was
   registered), and the error it shows */
const uint32_t kConnectionFailedMessage = 0x59D5975F;
const uint32_t kConnectionFailedRegisteredMessage = 0x93F3312B;
const int kConnectionFailedButtonLabel = (int)0x805BECA6;

/* how long the checks may take (ms) */
const int kNetworkRegistrationCheckTimeout = 60000;
const int kBillingPlanCheckTimeout = 180000;

/* the shell service's billing plans: none yet, the registered one, and one to set up */
const int kBillingPlanNone = 0;
const int kBillingPlanRegistered = 1;
const int kBillingPlanUnset = 3;

/* the debug force flag while the billing plan check runs, and after it */
const int kDebugForceFlagOn = 2;
const int kDebugForceFlagOff = 0;

} /* namespace */

/* 0x8101F2AC */
TelRegGuiActionJp::TelRegGuiActionJp(paf::Plugin *plugin, TelRegGuiManager *guiManager)
	: TelRegGuiActionBase(plugin, guiManager)
{
	m_billingPlanRegistered = false;
}

/* 0x8101F2D8 */
TelRegGuiActionJp::~TelRegGuiActionJp()
{
}

/* 0x8101F32C */
TelephonyResult TelRegGuiActionJp::RunBillingPlanCheck()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}
	ret = m_mediator.RunNetworkRegistrationCheck();
	{
		TelEventList events;

		events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
			TelEventInfo(TEL_COMMON_LOGIC_EVENT_RUN_NETWORK_REGISTRATION_CHECK_FINISHED, -1, -1)));
		m_mutex.Lock();
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			m_mutex.Unlock();
			return ret;
		}
		ret = m_eventCond.WaitForEvents(kNetworkRegistrationCheckTimeout, &events);
		m_mutex.Unlock();
		if (ret.GetCode() != TEL_OK)
			return ret;
		if (events.at(0)->GetEventArg() != 0) {
			if (events.at(0)->GetEventArg() == TEL_COMMON_LOGIC_RESULT_NET_REGISTRATION_TIMEOUT) {
				ret.SetCode(TEL_REG_GUI_ERR_NET_REGISTRATION_TIMEOUT);
				return ret;
			}
			ret.SetCode(events.at(0)->GetEventResult());
			return ret;
		}
	}
	if (m_aborted)
		return ret;
	ret = m_mediator.RunBillingPlanCheck();

	TelEventList events;

	events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
		TelEventInfo(TEL_COMMON_LOGIC_EVENT_RUN_BILLING_PLAN_CHECK_FINISHED, -1, -1)));
	m_mutex.Lock();
	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		m_mutex.Unlock();
		return ret;
	}
	ret = m_eventCond.WaitForEvents(kBillingPlanCheckTimeout, &events);
	m_mutex.Unlock();
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret, false);
		return ret;
	}
	if (events.at(0)->GetEventArg() != 0) {
		if (events.at(0)->GetEventArg() == TEL_COMMON_LOGIC_RESULT_OUT_OF_SERVICE) {
			ret.SetCode(TEL_REG_GUI_ERR_OUT_OF_SERVICE);
			return ret;
		}
		if (events.at(0)->GetEventArg() == TEL_COMMON_LOGIC_RESULT_NO_SERVICE_PLAN) {
			ret.SetCode(TEL_REG_GUI_ERR_NO_PROFILE);
			return ret;
		}
		if (events.at(0)->GetEventArg() == TEL_COMMON_LOGIC_RESULT_NO_BILLING_PLAN) {
			ret.SetCode(TEL_REG_GUI_ERR_NO_PROFILE);
			return ret;
		}
		ret.SetCode(events.at(0)->GetEventResult());
		return ret;
	}
	return ret;
}

/* 0x8101F714 */
TelephonyResult TelRegGuiActionJp::RunForcedBillingPlanCheck()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}
	ret = TelShellServiceClientWrapperFactory::GetInstance()->SetDebugForceFlag(kDebugForceFlagOn);
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret, false);
		return ret;
	}
	ret = RunBillingPlanCheck();
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret, false);
		return ret;
	}
	ret = TelShellServiceClientWrapperFactory::GetInstance()->SetDebugForceFlag(kDebugForceFlagOff);
	if (ret.GetCode() != TEL_OK)
		ShowErrorDialog(ret, false);
	return ret;
}

/* 0x8101F80E */
TelephonyResult TelRegGuiActionJp::CheckBillingPlan()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	int billingPlan;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(&billingPlan);
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret.GetErrorCode(), false);
		return ret;
	}
	m_billingPlanRegistered = billingPlan == kBillingPlanRegistered;
	if (billingPlan == kBillingPlanNone || billingPlan == kBillingPlanUnset) {
		bool initialized = false;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->IsApnInfoInitialized(&initialized);
		if (ret.GetCode() == TEL_OK && initialized) {
			TelOperatorApnInfo apnInfo;

			ret = TelShellServiceClientWrapperFactory::GetInstance()->GetCurrentApnInfo(&apnInfo);
			if (ret.GetCode() == TEL_OK && apnInfo.GetBillingPlan() == kBillingPlanRegistered)
				m_billingPlanRegistered = true;
		}
		ret.SetCode(TEL_REG_GUI_ERR_BILLING_PLAN_NOT_SET);
	}
	return ret;
}

/* 0x8101F936 */
void TelRegGuiActionJp::PrepareProc()
{
	TelephonyResult ret;

	m_processing = true;
	m_billingPlanRegistered = false;
	do {
		ret = CheckBillingPlan();
		if (ret.GetCode() == TEL_REG_GUI_ERR_BILLING_PLAN_NOT_SET) {
			ret.SetCode(TEL_OK);

			TelRegMessageGuiParam param;

			param.m_messageId = kBillingPlanCheckMessage;
			param.m_buttonLabelId = 0;
			param.m_busy = true;
			m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
			ret = CheckEnvironment();
			if (ret.GetCode() != TEL_OK)
				break;
			ret = RunForcedBillingPlanCheck();
			if (ret.GetCode() != TEL_OK)
				break;
		}
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("PrepareProc 0x%x\n", ret.GetCode());
	} while (0);
	m_processing = false;
	m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);

	TelEventInfo event(TEL_REG_GUI_EVENT_PREPARE_PROC_FINISHED, ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x8101FA5C */
TelephonyResult TelRegGuiActionJp::RunBillingPlanCheckForConnection()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}
	ret = RunBillingPlanCheck();
	switch (ret.GetErrorCode()) {
	case TEL_REG_GUI_ERR_NET_REGISTRATION_TIMEOUT:
		ret.SetCode(m_billingPlanRegistered ? TEL_REG_GUI_ERR_BILLING_PLAN_CHECK_FAILED_REGISTERED
						    : TEL_REG_GUI_ERR_BILLING_PLAN_CHECK_FAILED);
		break;
	case TEL_REG_GUI_ERR_OUT_OF_SERVICE:
		ret.SetCode(TEL_REG_GUI_ERR_BILLING_PLAN_CHECK_FAILED);
		break;
	}
	if (ret.GetCode() != TEL_OK)
		ShowErrorDialog(ret, false);
	return ret;
}

/* 0x8101FB3C */
void TelRegGuiActionJp::PreConnectionProc()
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
			do {
				if (CheckBillingPlan().GetCode() != TEL_OK) {
					ret = RunBillingPlanCheckForConnection();
					if (ret.GetCode() != TEL_OK)
						break;
				}
				ret = GetOperatorProfiles(&profiles);
				if (ret.GetCode() != TEL_OK)
					TEL_TRACE("PreConnectionProc 0x%x\n", ret.GetCode());
			} while (0);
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

/* 0x8101FD94 */
void TelRegGuiActionJp::PostConnectionProc()
{
	TelEventInfo event(TEL_REG_GUI_EVENT_POST_CONNECTION_PROC_FINISHED, 0, -1);

	NotifyObservers(event);
}

/* 0x8101FDDA */
void TelRegGuiActionJp::PostConnectionFailedProc()
{
	TelephonyResult ret;

	m_processing = true;
	do {
		TelRegMessageGuiParam param;
		TelEventList events;

		param.m_busy = false;
		param.m_messageId = m_billingPlanRegistered ? kConnectionFailedRegisteredMessage
							    : kConnectionFailedMessage;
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

/* 0x8101FF66 */
void TelRegGuiActionJp::TerminateProc()
{
	TelephonyResult ret;
	TelRegMessageGuiParam param;

	param.m_messageId = kBusyMessage;
	param.m_buttonLabelId = 0;
	param.m_busy = true;
	m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
	ret = RestoreApnInfo();
	m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
	NotifyExit();
	m_aborted = false;
}

/* 0x8101FFFC */
void TelRegGuiActionJp::CancelProc()
{
	TelephonyResult ret;
	TelRegMessageGuiParam param;

	param.m_buttonLabelId = 0;
	param.m_messageId = kBusyMessage;
	param.m_busy = true;
	m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
	ret = RestoreApnInfo();
	if (ret.GetCode() == TEL_OK)
		m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);

	TelEventInfo event(TEL_REG_GUI_EVENT_CANCEL_PROC_FINISHED, ret.GetErrorCode(), -1);

	NotifyObservers(event);
	m_aborted = false;
}

/* 0x810200B6 */
void TelRegGuiActionJp::CheckEnvProc()
{
	TelephonyResult ret;
	bool failed = CheckBillingPlan().GetCode() < 0;

	if (failed) {
		NotifyExit();
	} else {
		m_processing = true;
		ret = CheckEnvironment();
		m_processing = false;

		TelEventInfo event(TEL_REG_GUI_EVENT_CHECK_ENV_PROC_FINISHED, ret.GetErrorCode(), -1);

		NotifyObservers(event);
	}
	m_aborted = false;
}

/* 0x8102015C */
void TelRegGuiActionJp::SetApnProc(const TelOperatorApnInfo &apn)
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

/* 0x810201E6 */
void TelRegGuiActionJp::NetworkConnectionProc()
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
