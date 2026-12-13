/*
 * tel_reg_gui_action.cpp: TelRegGuiActionBase (3.650.011-CEX: 0x8101C330..0x8101F2AB).
 */
/* the observer list's constructor and destructor stay out of line */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#define TEL_OBSERVABLE_IMPL_NOINLINE_DTOR

#include <stddef.h>
#include <scetypes.h>
#include <plugin.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <regmgr/regmgr.h>
#include "tel_reg_gui_action.h"
#include "tel_reg_dialog_callback_object.h"
#include "tel_reg_pin_input_gui.h"
#include "common/tel_reg_job_queue.h"
#include "tel_common_logic_action.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_pin_puk_auth.h"
#include "tel_power_tick_timer.h"
#include "tel_shell_service_client_wrapper_factory.h"

using telephony::gui::common::TelInputDeviceLock;
using telephony::gui::common::TelNetCtrlAdapter;
using telephony::gui::common::TelNetConnectParam;
using telephony::gui::common::TelPinPukAuth;
using telephony::gui::common::TelPowerTickTimer;
using telephony::gui::common::TelShellServiceClientWrapperFactory;
using telephony::gui::common::TEL_SHELL_SERVICE_EVENT_CONDITION_ERROR;
using telephony::gui::common::TEL_ERR_WAIT_CANCELED;
using telephony::gui::common::telIsReleasePdpContextOperator;
using telephony::gui::common::telUseDebugComSettings;

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the debug force flag that lets the connection through */
const int kDebugForceFlagOff = 2;

/* the message that asks to end the inet connection the user has */
const uint32_t kEndConnectionMessage = 0x577EE702;
/* the message of the errors without one of their own */
const uint32_t kErrorMessage = 0xC51AA4A4;

/* the general logic's status while it starts up, and when it has a condition error */
const int kGeneralLogicStatusStarting = 0;
const int kGeneralLogicStatusConditionError = 4;
/* the shell service's events that end the general logic's start up (its events
   0x42F..0x431), the condition error's comes after them */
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

/* the plugin's messages of the GUI errors */
struct TelRegErrorMessage {
	int errorCode;
	uint32_t messageId;
};

const TelRegErrorMessage s_errorMessages[] = {
	{ (int)0x80102A02, 0xA48B2F66 },
	{ (int)0x80102A03, 0xB903A54A },
	{ (int)0x80102A04, 0xA9FEC161 },
	{ (int)0x80102A05, 0x67BF8B17 },
	{ (int)0x80102A06, 0x445A88BC },
	{ (int)0x80102A07, 0x8CC4D534 },
	{ (int)0x80102A08, 0xCA075200 },
	{ (int)0x80102A09, 0xFBFBA8E3 },
	{ (int)0x80102A0B, 0xF46A65A9 },
	{ (int)0x80102A0E, 0xF46A65A9 },
	{ (int)0x80102A0F, 0xDC60454C },
	{ (int)0x80102A17, 0x93F3312B }
};

} /* namespace */

/* 0x8101C330 */
TelRegGuiActionBase::TelRegGuiActionBase(paf::Plugin *plugin, TelRegGuiManager *guiManager)
	: TelObservableImpl<TelRegGuiAction>("SceTelRegGuiActionBase"),
	  m_mutex("SceTelRegGuiActionBaseMutex", 0), m_eventCond(m_mutex, "SceTelRegGuiActionBaseCond"),
	  m_aborted(false), m_processing(false), m_exitNotified(false), m_guiManager(guiManager),
	  m_plugin(plugin)
{
}

/* 0x8101C3BA */
TelRegGuiActionBase::~TelRegGuiActionBase()
{
}

/* 0x8101C496 */
TelephonyResult TelRegGuiActionBase::Initialize()
{
	TelephonyResult ret;

	TelShellServiceClientWrapperFactory::GetInstance()->AddObserver(this);
	ret = m_mediator.Initialize(TelRegJobQueue::GetJobQueue());
	ret = m_mediator.AddObserver(this);
	return ret;
}

/* 0x8101C506 */
TelephonyResult TelRegGuiActionBase::Terminate()
{
	TelephonyResult ret;

	TelShellServiceClientWrapperFactory::GetInstance()->RemoveObserver(this);
	m_mediator.RemoveObserver(this);
	ret = m_mediator.Finalize();
	return ret;
}

/* 0x8101C56C */
TelephonyResult TelRegGuiActionBase::Interrupt()
{
	TelephonyResult ret;

	m_aborted = true;
	m_eventCond.CancelAll();
	TelPinPukAuth::Abort();
	m_mediator.Abort();
	if (!m_exitNotified)
		m_aborted = false;
	return ret;
}

/* 0x8101C5C4 */
TelephonyResult TelRegGuiActionBase::Abort()
{
	TelephonyResult ret;

	m_aborted = true;
	m_exitNotified = true;
	m_eventCond.Disable();
	m_eventCond.CancelAll();
	TelPinPukAuth::Abort();
	m_mediator.Abort();
	return ret;
}

/* 0x8101C61C */
void TelRegGuiActionBase::AbortAndNotify()
{
	TelephonyResult ret;

	m_aborted = true;
	TelPinPukAuth::Abort();
	m_mediator.Abort();
	m_eventCond.CancelAll();
	if (!m_exitNotified) {
		PostMainThread(TelEventInfo(TEL_REG_GUI_EVENT_EXIT, (int)m_plugin, 0));
		m_exitNotified = true;
	}
}

/* 0x8101C6B2 */
void TelRegGuiActionBase::OpenStartUpGui()
{
	TelRegStartUpGuiParam param;

	m_guiManager->OpenGui(TEL_REG_GUI_ID_START_UP, this, &param);
}

/* 0x8101C6E8 */
void TelRegGuiActionBase::CloseStartUpGui()
{
	m_guiManager->CloseGui(TEL_REG_GUI_ID_START_UP);
}

/* 0x8101C6FC */
void TelRegGuiActionBase::UpdateStartUpGui()
{
	TelRegStartUpGuiParam param;

	m_guiManager->UpdateGui(TEL_REG_GUI_ID_START_UP, &param);
}

/* 0x8101C730 */
void TelRegGuiActionBase::OpenWebGui()
{
	TelRegWebGuiParam param;

	param.m_useDebugSettings = telUseDebugComSettings();
	m_guiManager->OpenGui(TEL_REG_GUI_ID_WEB, this, &param);
}

/* 0x8101C792 */
void TelRegGuiActionBase::CloseWebGui()
{
	m_guiManager->CloseGui(TEL_REG_GUI_ID_WEB);
}

/* 0x8101C7A6 */
TelephonyResult TelRegGuiActionBase::SetApnInfo(const TelOperatorApnInfo &apnInfo)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		/* the input stays locked while the APN changes */
		do {
			TelInputDeviceLock lock;

			ret = TelShellServiceClientWrapperFactory::GetInstance()->SetApnInfoTemp(apnInfo);
			if (ret.GetCode() != TEL_OK)
				break;
			ret = DisconnectNetwork();
			if (ret.GetCode() != TEL_OK)
				break;
		} while (0);
		if (ret.GetCode() != TEL_OK)
			ShowErrorDialog(ret.GetErrorCode(), false);
	}
	return ret;
}

/* 0x8101C87A */
TelephonyResult TelRegGuiActionBase::CheckEnvironment()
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
			ret.SetCode(TEL_REG_GUI_ERR_FLIGHT_MODE);
			ShowErrorDialog(ret.GetErrorCode(), true);
			break;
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

/* 0x8101D15E */
TelephonyResult TelRegGuiActionBase::PrepareConnection()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	int inetState = 0;

	ret = TelNetCtrlAdapter::GetInstance()->GetInetState(&inetState);
	if (ret.GetCode() != TEL_OK)
		ShowErrorDialog(ret.GetErrorCode(), false);
	if (inetState != 0) {
		int forceFlag;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetDebugForceFlag(&forceFlag);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), false);
			return ret;
		}
		if (forceFlag == 0) {
			ret = ShowTextDialog(
				paf::wstring(m_plugin->GetString(paf::IDParam(kEndConnectionMessage))),
				SceCommonGuiDialog_6CD802FC);
			if (ret.GetCode() == TEL_ERR_WAIT_CANCELED)
				return ret;
			if (ret.GetCode() < 0) {
				ShowErrorDialog(ret.GetErrorCode(), false);
				return ret;
			}
			ret = DisconnectNetwork();
			if (ret.GetCode() != TEL_OK) {
				ShowErrorDialog(ret.GetErrorCode(), false);
				return ret;
			}
		} else {
			ret = DisconnectNetwork();
			if (ret.GetCode() != TEL_OK) {
				ShowErrorDialog(ret.GetErrorCode(), false);
				return ret;
			}
		}
	}
	ret = TelShellServiceClientWrapperFactory::GetInstance()->SetDebugForceFlag(kDebugForceFlagOff);
	if (ret.GetCode() != TEL_OK)
		ShowErrorDialog(ret.GetErrorCode(), false);
	return ret;
}

/* 0x8101D41A */
TelephonyResult TelRegGuiActionBase::RestoreApnInfo()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		ret = TelShellServiceClientWrapperFactory::GetInstance()->RestoreApnInfo();
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), false);
		} else {
			ret = DisconnectNetwork();
			if (ret.GetCode() != TEL_OK)
				ShowErrorDialog(ret.GetErrorCode(), false);
		}
	}
	return ret;
}

/* 0x8101D4DC */
TelephonyResult TelRegGuiActionBase::AuthenticatePin()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		paf::common::SharedPtr<telephony::gui::common::TelPinPukAuthVis> visualizer(
			new (telGetAllocator()) TelRegPinInputGui(m_plugin));

		ret = TelPinPukAuth::Authenticate(visualizer);
	}
	return ret;
}

/* 0x8101D5D4 */
TelephonyResult TelRegGuiActionBase::DisconnectNetwork()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}
	if (telIsReleasePdpContextOperator()) {
		ret = TelShellServiceClientWrapperFactory::GetInstance()->ReleasePdpContext();
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode(), false);
			return ret;
		}
	}
	ret = TelNetCtrlAdapter::GetInstance()->Disconnect();
	if (ret.GetCode() != TEL_OK)
		ShowErrorDialog(ret.GetErrorCode(), false);
	return ret;
}

/* 0x8101D6A0 */
TelephonyResult TelRegGuiActionBase::GetOperatorProfiles(TelObjectList<TelOperatorProfile> *profiles)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	TelObjectList<TelOperatorProfile> allProfiles;
	int billingPlan;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetOperatorProfileList(0, &allProfiles);
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret.GetErrorCode(), false);
		return ret;
	}
	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(&billingPlan);
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret.GetErrorCode(), false);
		return ret;
	}
	TelOperatorProfileUtil::FilterByBillingPlan(billingPlan, &allProfiles, profiles);

	paf::vector<TelOperatorProfile> *items = profiles;

	if (items->size() == 0) {
		ret.SetCode(TEL_REG_GUI_ERR_NO_PROFILE);
		ShowErrorDialog(ret.GetErrorCode(), false);
		return ret;
	}
	return ret;
}

/* 0x8101D8A0 */
TelephonyResult TelRegGuiActionBase::ConnectByOperatorProfiles()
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
			if (m_aborted) {
				ret.SetCode(TEL_ERR_WAIT_CANCELED);
				return ret;
			}
			if (connected) {
				paf::string url;

				it->GetRegistrationUrl(&url);
				ret = GetOperatorSiteUrl(&url);
				if (ret.GetCode() != TEL_OK) {
					ShowErrorDialog(ret.GetErrorCode(), false);
					break;
				}
				if (m_aborted) {
					ret.SetCode(TEL_ERR_WAIT_CANCELED);
					return ret;
				}

				TelRegWebGuiParam webParam;

				webParam.m_url = url;
				if (m_guiManager->IsStopped()) {
					ret.SetCode(TEL_ERR_WAIT_CANCELED);
					break;
				}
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

/* 0x8101E4B8 */
TelephonyResult TelRegGuiActionBase::GetOperatorSiteUrl(paf::string *url)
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
		if (siteUrl.length() != 0)
			*url = siteUrl;
	}
	return ret;
}

/* 0x8101E5A6 */
TelephonyResult TelRegGuiActionBase::ShowTextDialog(const paf::wstring &message,
	CommonGuiDialogLayout layout)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	TelRegDialogCallbackObject *callback = new (telGetAllocator()) TelRegDialogCallbackObject();

	if (callback == NULL) {
		ret.SetCode(TEL_ERR_NO_MEMORY);
		return ret;
	}
	callback->AddObserver(this);

	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.handler = callback;
	param.text = message;
	param.layout = layout;

	paf::thread::RMutex::main_thread_mutex.Lock();
	int dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (dialogId < 0) {
		ret.SetCode(dialogId);
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return ret;
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();

	do {
		TelEventList events;

		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_CANCELED, -1, -1)));
		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_ACCEPTED, -1, -1)));
		m_mutex.Lock();
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			m_mutex.Unlock();
			return ret;
		}
		ret = m_eventCond.WaitForEvents(0, &events);
		m_mutex.Unlock();
		if (ret.GetCode() < 0)
			break;
		if (events.at(0)->GetEventId() == TEL_REG_GUI_EVENT_CANCELED)
			ret.SetCode(TEL_REG_GUI_ERR_CANCELED);
		else
			ret.SetCode(TEL_OK);
		dialogId = events.at(0)->GetEventArg();
	} while (0);
	paf::thread::RMutex::main_thread_mutex.Lock();
	SceCommonGuiDialog_BC311DC0(dialogId);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return ret;
}

/* 0x8101E9E6 */
TelephonyResult TelRegGuiActionBase::ShowMessageDialog(CommonGuiMessageDialogParam *param)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}
	param->resourcePlugin = m_plugin;
	param->buttonCount = 1;
	param->defaultButton = 2;
	param->cancelButton = 2;
	return OpenMessageDialog(param);
}

/* 0x8101EA5A */
TelephonyResult TelRegGuiActionBase::ShowErrorDialog(int errorCode, bool keepRunning)
{
	TelephonyResult ret;

	switch (errorCode) {
	case TEL_ERR_WAIT_CANCELED:
	case TEL_REG_GUI_ERR_CANCELED:
		return ret;
	}
	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	paf::wstring message = GetErrorMessage(errorCode);

	if (message.length() == 0) {
		CommonGuiMessageDialogParam param(errorCode);

		param.resourcePlugin = m_plugin;
		param.buttonCount = 0;
		param.defaultButton = 2;
		param.cancelButton = 2;
		param.messageId = kErrorMessage;
		ret = OpenMessageDialog(&param);
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}
		if (!keepRunning && !m_exitNotified) {
			PostMainThread(TelEventInfo(TEL_REG_GUI_EVENT_EXIT, (int)m_plugin, 0));
			m_exitNotified = true;
		}
		return ret;
	}
	return ShowTextDialog(paf::wstring(message), SceCommonGuiDialog_AF75CA6D);
}

/* 0x8101ED4A */
TelephonyResult TelRegGuiActionBase::OpenGuiAndWait(uint32_t guiId, void *param, TelEventList *events)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		m_guiManager->OpenGui(guiId, this, param);
		m_mutex.Lock();
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			m_mutex.Unlock();
		} else {
			ret = m_eventCond.WaitForEvents(0, events);
			m_mutex.Unlock();
			m_guiManager->CloseGui(guiId);
			if (ret.GetCode() != TEL_OK)
				TEL_TRACE("OpenGuiAndWait 0x%x\n", ret.GetCode());
		}
	}
	return ret;
}

/* 0x8101EE02 */
void TelRegGuiActionBase::NotifyExit()
{
	if (!m_exitNotified) {
		PostMainThread(TelEventInfo(TEL_REG_GUI_EVENT_EXIT, (int)m_plugin, 0));
		m_exitNotified = true;
	}
}

/* 0x8101EE68 */
TelephonyResult TelRegGuiActionBase::OpenMessageDialog(CommonGuiMessageDialogParam *param)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	TelRegDialogCallbackObject *callback = new (telGetAllocator()) TelRegDialogCallbackObject();

	if (callback == NULL) {
		ret.SetCode(TEL_ERR_NO_MEMORY);
		return ret;
	}
	callback->AddObserver(this);
	param->handler = callback;

	paf::thread::RMutex::main_thread_mutex.Lock();
	int dialogId = SceCommonGuiDialog_20B141F1(param);
	if (dialogId < 0) {
		ret.SetCode(dialogId);
		paf::thread::RMutex::main_thread_mutex.Unlock();
		return ret;
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();

	do {
		TelEventList events;

		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_ACCEPTED, -1, -1)));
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
		if (ret.GetCode() < 0)
			break;
		dialogId = events.at(0)->GetEventArg();
	} while (0);
	paf::thread::RMutex::main_thread_mutex.Lock();
	SceCommonGuiDialog_BC311DC0(dialogId);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return ret;
}

/* 0x8101F11A */
paf::wstring TelRegGuiActionBase::GetErrorMessage(int errorCode)
{
	for (unsigned int i = 0; i < sizeof(s_errorMessages) / sizeof(s_errorMessages[0]); i++) {
		if (errorCode == s_errorMessages[i].errorCode)
			return paf::wstring(m_plugin->GetString(paf::IDParam(s_errorMessages[i].messageId)));
	}
	return paf::wstring(L"");
}

/* 0x8101F216 */
void TelRegGuiActionBase::OnNotify(const TelEventInfo &event)
{
	m_eventCond.OnEvent(event);
	NotifyObservers(event);
}

/* 0x8101F232 */
void TelRegGuiActionBase::OnMainThreadEvent(const TelEventInfo *event)
{
	if (event->GetEventId() == TEL_REG_GUI_EVENT_EXIT) {
		paf::Plugin *plugin = (paf::Plugin *)event->GetEventArg();

		if (plugin != NULL)
			plugin->Notify(2);
	}
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
