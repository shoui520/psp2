/*
 * tel_reg_gui_action_init_base.cpp: TelRegGuiActionInitBase
 * (3.650.011-CEX: 0x810210FA..0x810237DF).
 */
/* the observer list's constructor and destructor stay out of line */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#define TEL_OBSERVABLE_IMPL_NOINLINE_DTOR

#include <stddef.h>
#include <scetypes.h>
#include <plugin.h>
#include <thread/thread.h>
#include <inputdevice/inputdevice.h>
#include <kernel/regmgr.h>
#include <shell_svc/shell_util.h>
#include "tel_reg_gui_action_init_base.h"
#include "tel_reg_pin_input_gui.h"
#include "common/tel_reg_job_queue.h"
#include "tel_common_logic_action.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_pin_puk_auth.h"
#include "tel_power_tick_timer.h"
#include "tel_shell_service_client_wrapper_factory.h"

using telephony::gui::common::TelNetCtrlAdapter;
using telephony::gui::common::TelNetConnectParam;
using telephony::gui::common::TelPinPukAuth;
using telephony::gui::common::TelPowerTickTimer;
using telephony::gui::common::TelShellServiceClientWrapperFactory;
using telephony::gui::common::TEL_ERR_WAIT_CANCELED;
using telephony::gui::common::telIsReleasePdpContextOperator;
using telephony::gui::common::telUseDebugComSettings;

namespace telephony {
namespace reg {
namespace gui {

namespace {

/* the message page while the general logic starts up */
const uint32_t kBusyMessage = 0x632B6733;
/* how the message page comes in and goes out */
const int kMessagePageIn = 2;
const int kMessagePageOut = 1;

/* the general logic's status while it starts up, and when it has a condition error */
const int kGeneralLogicStatusStarting = 0;
const int kGeneralLogicStatusConditionError = 4;
/* the shell service's events that end the general logic's start up; the condition
   error's is the last */
const int kGeneralLogicStartedEvent = 0x20016;
const int kGeneralLogicConditionErrorEvent = 0x20019;
/* how long the start up may take, and how long the busy message shows at least (ms) */
const int kGeneralLogicStartTimeout = 10000;
const int kBusyMessageMinimumTime = 1000;
/* the control key's state that keeps the SIM from being used */
const int kControlKeyLocked = 1;
/* the operator profile list of the initial setup */
const int kInitialSetupProfileList = 16;

/* the debug force flag that lets the connection through */
const int kDebugForceFlagOn = 2;

} /* namespace */

bool TelRegGuiActionInitBase::s_exitNotified = false;

/* 0x810210FA */
TelRegGuiActionInitBase::TelRegGuiActionInitBase(paf::Plugin *plugin,
	TelRegGuiManager *guiManager)
	: TelObservableImpl<TelRegGuiAction>("SceTelRegGuiActionBase"),
	  m_mutex("SceTelRegGuiActionInitBaseMutex", 0),
	  m_eventCond(m_mutex, "SceTelRegGuiActionInitBaseCond"), m_aborted(false),
	  m_processing(false), m_guiManager(guiManager), m_plugin(plugin)
{
}

/* 0x8102120C */
TelRegGuiActionInitBase::~TelRegGuiActionInitBase()
{
}

/* 0x81021254 */
TelephonyResult TelRegGuiActionInitBase::Initialize()
{
	TelephonyResult ret;

	TelShellServiceClientWrapperFactory::GetInstance()->AddObserver(this);
	ret = m_mediator.Initialize(TelRegJobQueue::GetJobQueue());
	ret = m_mediator.AddObserver(this);
	return ret;
}

/* 0x810212C4 */
TelephonyResult TelRegGuiActionInitBase::Terminate()
{
	TelephonyResult ret;

	TelShellServiceClientWrapperFactory::GetInstance()->RemoveObserver(this);
	m_mediator.RemoveObserver(this);
	ret = m_mediator.Finalize();
	return ret;
}

/* 0x8102132A */
TelephonyResult TelRegGuiActionInitBase::Interrupt()
{
	TelephonyResult ret;

	m_aborted = true;
	TelPinPukAuth::Abort();
	m_mediator.Abort();
	m_eventCond.CancelAll();
	m_guiManager->Stop();
	return ret;
}

/* 0x8102137C */
void TelRegGuiActionInitBase::NotifyExit(paf::Plugin *plugin, int exitCode)
{
	if (!s_exitNotified) {
		m_guiManager->Stop();
		PostMainThread(TelEventInfo(TEL_REG_GUI_EVENT_EXIT, (int)plugin, exitCode));
		s_exitNotified = true;
	}
}

/* 0x810213F0 */
void TelRegGuiActionInitBase::AbortAndNotify()
{
	NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
}

/* 0x81021466 */
void TelRegGuiActionInitBase::OpenStartUpGui()
{
	TelRegStartUpGuiParam param;

	m_guiManager->OpenGui(TEL_REG_GUI_ID_START_UP, this, &param);
}

/* 0x8102149C */
void TelRegGuiActionInitBase::CloseStartUpGui()
{
	m_guiManager->CloseGui(TEL_REG_GUI_ID_START_UP);
}

/* 0x810214B0 */
void TelRegGuiActionInitBase::UpdateStartUpGui()
{
	TelRegStartUpGuiParam param;

	m_guiManager->UpdateGui(TEL_REG_GUI_ID_START_UP, &param);
}

/* 0x810214E4 */
void TelRegGuiActionInitBase::OpenWebGui()
{
	TelRegWebGuiParam param;

	param.m_useDebugSettings = telUseDebugComSettings();
	m_guiManager->OpenGui(TEL_REG_GUI_ID_WEB, this, &param);
}

/* 0x81021546 */
void TelRegGuiActionInitBase::CloseWebGui()
{
	m_guiManager->CloseGui(TEL_REG_GUI_ID_WEB);
}

/* 0x8102155A */
TelephonyResult TelRegGuiActionInitBase::WaitForGeneralLogic()
{
	TelephonyResult ret;

	/* a failed step ends here */
	do {
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int status = kGeneralLogicStatusStarting;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(&status);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode());
			break;
		}
		if (status == kGeneralLogicStatusStarting) {
			TelRegMessageGuiForInitParam param = { kBusyMessage, 0, true, kMessagePageIn,
				kMessagePageOut };

			m_guiManager->OpenGui(TEL_REG_GUI_ID_MESSAGE, this, &param);
			ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(
				&status);
			if (ret.GetCode() != TEL_OK) {
				ShowErrorDialog(ret.GetErrorCode());
				break;
			}
			if (status == kGeneralLogicStatusStarting) {
				TelEventList events;

				events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
					TelEventInfo(kGeneralLogicStartedEvent, -1, -1)));
				events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
					TelEventInfo(kGeneralLogicStartedEvent + 1, -1, -1)));
				events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
					TelEventInfo(kGeneralLogicStartedEvent + 2, -1, -1)));
				events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
					TelEventInfo(kGeneralLogicConditionErrorEvent, -1, -1)));
				m_mutex.Lock();
				if (m_aborted) {
					ret.SetCode(TEL_ERR_WAIT_CANCELED);
					m_mutex.Unlock();
					return ret;
				}
				ret = m_eventCond.WaitForEvents(kGeneralLogicStartTimeout, &events);
				m_mutex.Unlock();
				if (ret.GetCode() != TEL_OK) {
					m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
					break;
				}
				if (events[0]->GetEventId() == kGeneralLogicConditionErrorEvent)
					status = kGeneralLogicStatusConditionError;
			}
			if (m_aborted) {
				ret.SetCode(TEL_ERR_WAIT_CANCELED);
				return ret;
			}

			/* the busy message stays up a while */
			TelEventList none;

			none.push_back(paf::common::SharedPtr<TelEventInfo>(
				new (telGetAllocator()) TelEventInfo(TEL_EVENT_NONE, -1, -1)));
			m_mutex.Lock();
			m_eventCond.WaitForEvents(kBusyMessageMinimumTime, &none);
			m_mutex.Unlock();
			m_guiManager->CloseGui(TEL_REG_GUI_ID_MESSAGE);
		}
		if (status == kGeneralLogicStatusConditionError) {
			TelephonyResult conditionError;
			TelephonyResult result = TelShellServiceClientWrapperFactory::GetInstance()
				->GetConditionError(&conditionError);

			if (result.GetCode() != TEL_OK)
				return result;
			ret = conditionError;
		}
	} while (0);
	return ret;
}

/* 0x81021B4A */
TelephonyResult TelRegGuiActionInitBase::CheckEnvironment()
{
	TelephonyResult ret;

	/* a failed check ends here */
	do {
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int status = kGeneralLogicStatusStarting;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(&status);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode());
			break;
		}
		if (status == kGeneralLogicStatusConditionError) {
			TelephonyResult conditionError;
			TelephonyResult result = TelShellServiceClientWrapperFactory::GetInstance()
				->GetConditionError(&conditionError);

			if (result.GetCode() != TEL_OK)
				return result;
			ret = conditionError;
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		int flightMode = 0;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetFlightMode(&flightMode);
		if (ret.GetCode() != TEL_OK)
			break;
		if (flightMode != 0) {
			ret.SetCode(TEL_REG_GUI_ERR_FLIGHT_MODE);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		bool wwanEnabled = false;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->IsEnableWwan(&wwanEnabled);
		if (ret.GetCode() != TEL_OK)
			break;
		if (!wwanEnabled) {
			ret.SetCode(TEL_REG_GUI_ERR_WWAN_DISABLED);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}
		ret = CheckSimCondition();
		if (ret.GetCode() != TEL_OK)
			break;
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
		if (ret.GetCode() != TEL_OK)
			break;
		if (controlKeyState == kControlKeyLocked) {
			ret.SetCode(TEL_REG_GUI_ERR_SIM_UNUSABLE);
			break;
		}
		if (m_aborted) {
			ret.SetCode(TEL_ERR_WAIT_CANCELED);
			return ret;
		}

		TelObjectList<TelOperatorProfile> profiles;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetOperatorProfileList(0,
			&profiles);
		if (ret.GetCode() != TEL_OK)
			break;
		if (profiles.size() == 0) {
			ret.SetCode(TEL_REG_GUI_ERR_NO_PROFILE);
			break;
		}
	} while (0);
	return ret;
}

/* 0x81021F0E */
TelephonyResult TelRegGuiActionInitBase::PrepareConnection()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		int forceFlag;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetDebugForceFlag(&forceFlag);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode());
		} else {
			ret = TelShellServiceClientWrapperFactory::GetInstance()->SetDebugForceFlag(
				kDebugForceFlagOn);
			if (ret.GetCode() != TEL_OK) {
				ShowErrorDialog(ret);
			} else {
				ret = DisconnectNetwork();
				if (ret.GetCode() != TEL_OK)
					ShowErrorDialog(ret);
			}
		}
	}
	return ret;
}

/* 0x81022002 */
TelephonyResult TelRegGuiActionInitBase::CheckSimCondition()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	int simCondition = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->CheckSimCondition(&simCondition);
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret);
		return ret;
	}
	switch (simCondition) {
	case TEL_OK:
		break;
	case TEL_ERR_NOT_AVAILABLE:
		ret.SetCode(TEL_REG_GUI_ERR_SIM_UNUSABLE);
		break;
	case TEL_ERR_NO_SIM:
	case TEL_ERR_SIM_INIT_FAILED:
	case TEL_ERR_SIM_REMOVED: {
		TelEventList events;

		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_NEXT, -1, -1)));
		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_BACK, -1, -1)));
		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(TEL_REG_GUI_EVENT_POWER_OFF, -1, -1)));

		TelRegNoSimErrorGuiParam param;

		m_guiManager->OpenGui(TEL_REG_GUI_ID_NO_SIM_ERROR, this, &param);
		m_mutex.Lock();
		ret = m_eventCond.WaitForEvents(0, &events);
		m_mutex.Unlock();
		if (ret.GetCode() != TEL_OK) {
			m_guiManager->CloseGui(TEL_REG_GUI_ID_NO_SIM_ERROR);
			ShowErrorDialog(ret);
			break;
		}
		switch (events.at(0)->GetEventId()) {
		case TEL_REG_GUI_EVENT_NEXT:
			ret.SetCode(TEL_REG_GUI_ERR_SIM_UNAVAILABLE);
			break;
		case TEL_REG_GUI_EVENT_BACK:
			ret.SetCode(TEL_REG_GUI_ERR_BACK);
			break;
		case TEL_REG_GUI_EVENT_POWER_OFF:
			/* the page stays while the system powers off */
			paf::inputdevice::Lock((1 << paf::inputdevice::DEVICE_NUM) - 1);
			SceShellUtil_8F2F143D(0);
			ret.SetCode(TEL_REG_GUI_ERR_POWER_OFF);
			return ret;
		}
		m_guiManager->CloseGui(TEL_REG_GUI_ID_NO_SIM_ERROR);
		break;
	}
	default:
		ret.SetCode(TEL_REG_GUI_ERR_UNKNOWN_NETWORK_SETTING);
		break;
	}
	return ret;
}

/* 0x81022406 */
TelephonyResult TelRegGuiActionInitBase::SetApnInfo(const TelOperatorApnInfo &apnInfo)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		ret = TelShellServiceClientWrapperFactory::GetInstance()->SetApnInfoTemp(apnInfo);
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode());
		} else {
			ret = RestartWwan();
			if (ret.GetCode() != TEL_OK)
				ShowErrorDialog(ret.GetErrorCode());
		}
	}
	return ret;
}

/* 0x810224D0 */
TelephonyResult TelRegGuiActionInitBase::RestartWwan()
{
	TelephonyResult ret;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->EnableWwan(false);
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret);
	} else {
		ret = TelShellServiceClientWrapperFactory::GetInstance()->EnableWwan(true);
		if (ret.GetCode() != TEL_OK)
			ShowErrorDialog(ret);
	}
	return ret;
}

/* 0x81022570 */
TelephonyResult TelRegGuiActionInitBase::AuthenticatePin()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		paf::common::SharedPtr<telephony::gui::common::TelPinPukAuthVis> visualizer(
			new (telGetAllocator()) TelRegPinInputGuiForInit(m_plugin, m_guiManager));

		ret = TelPinPukAuth::Authenticate(visualizer);
	}
	return ret;
}

/* 0x8102266C */
TelephonyResult TelRegGuiActionInitBase::DisconnectNetwork()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		if (telIsReleasePdpContextOperator()) {
			ret = TelShellServiceClientWrapperFactory::GetInstance()->ReleasePdpContext();
			if (ret.GetCode() != TEL_OK) {
				ShowErrorDialog(ret.GetErrorCode());
				return ret;
			}
		}
		ret = TelNetCtrlAdapter::GetInstance()->Disconnect();
		if (ret.GetCode() != TEL_OK)
			ShowErrorDialog(ret.GetErrorCode());
	}
	return ret;
}

/* 0x81022734 */
TelephonyResult TelRegGuiActionInitBase::GetOperatorProfiles(
	TelObjectList<TelOperatorProfile> *profiles)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}

	TelObjectList<TelOperatorProfile> allProfiles;
	int billingPlan;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetOperatorProfileList(
		kInitialSetupProfileList, &allProfiles);
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret.GetErrorCode());
		return ret;
	}
	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(&billingPlan);
	if (ret.GetCode() != TEL_OK) {
		ShowErrorDialog(ret.GetErrorCode());
		return ret;
	}
	TelOperatorProfileUtil::FilterByBillingPlan(billingPlan, &allProfiles, profiles);

	paf::vector<TelOperatorProfile> *items = profiles;

	if (items->size() == 0) {
		ret.SetCode(TEL_REG_GUI_ERR_NO_PROFILE);
		ShowErrorDialog(ret.GetErrorCode());
		return ret;
	}
	return ret;
}

/* 0x8102292E */
TelephonyResult TelRegGuiActionInitBase::ConnectByOperatorProfiles()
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
			ShowErrorDialog(ret.GetErrorCode());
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
					ShowErrorDialog(ret.GetErrorCode());
					break;
				}
				ret = DisconnectNetwork();
				if (ret.GetCode() == TEL_ERR_WAIT_CANCELED)
					return ret;
				if (ret.GetCode() != TEL_OK) {
					ShowErrorDialog(ret.GetErrorCode());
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
				ShowErrorDialog(ret.GetErrorCode());
				break;
			}
			if (connected) {
				paf::string url;

				it->GetRegistrationUrl(&url);
				ret = GetOperatorSiteUrl(&url);
				if (ret.GetCode() != TEL_OK) {
					ShowErrorDialog(ret.GetErrorCode());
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

/* 0x81023410 */
TelephonyResult TelRegGuiActionInitBase::GetOperatorSiteUrl(paf::string *url)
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

/* 0x810234FE */
TelephonyResult TelRegGuiActionInitBase::RestoreApnInfo()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		ret = TelShellServiceClientWrapperFactory::GetInstance()->RestoreApnInfo();
		if (ret.GetCode() != TEL_OK) {
			ShowErrorDialog(ret.GetErrorCode());
		} else {
			ret = RestartWwan();
			if (ret.GetCode() != TEL_OK)
				ShowErrorDialog(ret.GetErrorCode());
		}
	}
	return ret;
}

/* 0x810235BC */
TelephonyResult TelRegGuiActionInitBase::ShowMessageDialog(CommonGuiMessageDialogParam *param)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
		return ret;
	}
	return ShowErrorDialog(param->type);
}

/* 0x81023622 */
TelephonyResult TelRegGuiActionInitBase::ShowErrorDialog(int errorCode)
{
	TelephonyResult ret;

	if (errorCode != TEL_REG_GUI_ERR_CANCELED)
		NotifyExit(m_plugin, TEL_REG_INIT_NOTIFY_FAILED);
	return ret;
}

/* 0x810236AA */
TelephonyResult TelRegGuiActionInitBase::OpenGuiAndWait(uint32_t guiId, void *param,
	TelEventList *events)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_ERR_WAIT_CANCELED);
	} else {
		m_guiManager->OpenGui(guiId, this, param);
		m_mutex.Lock();
		ret = m_eventCond.WaitForEvents(0, events);
		m_mutex.Unlock();
		m_guiManager->CloseGui(guiId);
		if (ret.GetCode() != TEL_OK)
			TEL_TRACE("OpenGuiAndWait 0x%x\n", ret.GetCode());
	}
	return ret;
}

/* 0x81023746 */
void TelRegGuiActionInitBase::OnNotify(const TelEventInfo &event)
{
	m_eventCond.OnEvent(event);
	NotifyObservers(event);
}

/* 0x81023760 */
void TelRegGuiActionInitBase::OnMainThreadEvent(const TelEventInfo *event)
{
	if (event->GetEventId() == TEL_REG_GUI_EVENT_EXIT) {
		paf::Plugin *plugin = (paf::Plugin *)event->GetEventArg();

		if (plugin != NULL)
			plugin->Notify(event->GetEventResult());
	}
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
