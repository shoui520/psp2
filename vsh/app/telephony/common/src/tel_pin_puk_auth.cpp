/*
 * tel_pin_puk_auth.cpp: TelPinPukAuth and TelPinPukAuthVis
 * (SceTelReg 3.650.011-CEX: 0x81035ABA..0x810388FF).
 */
#define COMMON_GUI_INPUT_DIALOG_PARAM_CTOR
#include <stddef.h>
#include <scetypes.h>
#include <plugin.h>
#include <thread/thread.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <msg_dialog_util.h>
#include "tel_pin_puk_auth.h"
#include "tel_shell_service_client_wrapper_factory.h"

namespace telephony {
namespace gui {
namespace common {

namespace {

/* the SIM's PIN states */
const int kPinStateReady = 0;
const int kPinStatePukRequired = 1;
const int kPinStatePinRequired = 2;
const int kPinStatePukBlocked = 3;
const int kPinStateNotRequired = 4;

/* the general logic's status while it starts up and sets the SIM up */
const int kGeneralLogicStatusStarting = 0;
const int kGeneralLogicStatusSimSetup = 1;
/* the shell service's events that end the general logic's SIM setup, and how long it may take
   (ms) */
const int kGeneralSetupFinishedEvent = 0x20017;
const int kGeneralSetupFailedEvent = 0x20018;
const int kGeneralSetupTimeout = 30000;

/* the buttons that cancel an entry dialog */
const int kDialogButtonCancel = 3;
const int kDialogButtonBack = 5;

/* how many digits the entry dialogs take, and their IME (numbers) */
const SceUInt32 kCodeMaxLength = 8;
const SceInt32 kCodeImeType = 1;

} /* namespace */

TelPinPukAuth *TelPinPukAuth::s_instance = NULL;

/* 0x81035ABA */
TelephonyResult TelPinPukAuth::WaitForGeneralSetup()
{
	TelephonyResult ret;
	int status = kGeneralLogicStatusStarting;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(&status);
	if (ret.GetCode() == TEL_OK &&
	    (status == kGeneralLogicStatusStarting || status == kGeneralLogicStatusSimSetup)) {
		TelEventList events;

		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(kGeneralSetupFinishedEvent, -1, -1)));
		events.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(kGeneralSetupFailedEvent, -1, -1)));
		events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
			TelEventInfo(TEL_SHELL_SERVICE_EVENT_CONDITION_ERROR, -1, -1)));
		m_mutex.Lock();
		ret = m_eventCond.WaitForEvents(kGeneralSetupTimeout, &events);
		m_mutex.Unlock();
		if (ret.GetCode() != TEL_OK)
			return ret;
	}
	return ret;
}

/* 0x81035D80 */
TelephonyResult TelPinPukAuth::Run()
{
	TelephonyResult ret;
	int remain = 0;

	for (;;) {
		int state;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetPinStatus(&state);
		if (ret.GetCode() != TEL_OK)
			return ret;

		TelephonyResult remainResult =
			TelShellServiceClientWrapperFactory::GetInstance()->GetPinRemain(&remain);

		if (ret.GetCode() != TEL_OK)
			remain = 0;

		switch (state) {
		case kPinStateReady:
		case kPinStateNotRequired:
			ret = WaitForGeneralSetup();
			break;
		case kPinStatePinRequired: {
			/* the PIN, then the general logic's SIM setup behind the waiting dialog */
			paf::string pinText;

			if (m_aborted) {
				ret.SetCode(TEL_ERR_WAIT_CANCELED);
				break;
			}
			if (m_visualizer->InputPin(remain, &pinText) < 0) {
				ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PIN_CANCELED);
				break;
			}

			TelPinCode pin(pinText);

			{
				TelephonyResult result;

				result = TelShellServiceClientWrapperFactory::GetInstance()->VerifyPin(pin);
				if (result.GetCode() == TEL_ERR_INVALID_PIN)
					TelShellServiceClientWrapperFactory::GetInstance()->GetPinStatus(
						&state);
				ret = result;
			}
			if (ret.GetCode() == TEL_OK) {
				if (m_aborted) {
					ret.SetCode(TEL_ERR_WAIT_CANCELED);
					break;
				}
				if (m_visualizer->ShowWait() < 0) {
					ret.SetCode(TEL_OK);
					break;
				}
				ret = WaitForGeneralSetup();
				if (m_aborted) {
					ret.SetCode(TEL_ERR_WAIT_CANCELED);
					break;
				}
				if (m_visualizer->CloseWait() < 0) {
					ret.SetCode(TEL_OK);
					break;
				}
				if (ret.GetCode() != TEL_OK) {
					if (m_aborted) {
						ret.SetCode(TEL_ERR_WAIT_CANCELED);
						break;
					}
					if (m_visualizer->ShowError(ret.GetErrorCode()) < 0) {
						ret.SetCode(ret.GetErrorCode());
						break;
					}
				}
				break;
			}
			if (ret.GetCode() == TEL_ERR_INVALID_PIN) {
				if (state == kPinStatePinRequired) {
					if (m_aborted) {
						ret.SetCode(TEL_ERR_WAIT_CANCELED);
						break;
					}
					if (m_visualizer->ShowPinIncorrect() < 0) {
						ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PIN_CANCELED);
						break;
					}
					continue;
				} else if (state == kPinStatePukRequired) {
					if (m_aborted) {
						ret.SetCode(TEL_ERR_WAIT_CANCELED);
						break;
					}
					if (m_visualizer->ShowPinLockedNeedPuk() < 0) {
						ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_CANCELED);
						break;
					}
					continue;
				} else {
					if (m_aborted) {
						ret.SetCode(TEL_ERR_WAIT_CANCELED);
						break;
					}
					if (m_visualizer->ShowError(TEL_PIN_PUK_AUTH_ERR_UNKNOWN_STATE) < 0) {
						ret.SetCode(TEL_PIN_PUK_AUTH_ERR_UNKNOWN_STATE);
						break;
					}
					break;
				}
			}
			if (m_aborted) {
				ret.SetCode(TEL_ERR_WAIT_CANCELED);
				break;
			}
			if (m_visualizer->ShowError(ret.GetErrorCode()) < 0) {
				ret.SetCode(ret.GetErrorCode());
				break;
			}
			break;
		}
		case kPinStatePukRequired: {
			/* the PUK and a new PIN, which the SIM unblocks the PIN with */
			paf::string pukText;
			paf::string pinText;
			paf::string pinAgainText;
			bool inputPuk = true;
			bool retry = false;

			/* a wrong PUK asks for it again, a wrong new PIN only for the new PIN */
			for (;;) {
				if (inputPuk) {
					if (m_aborted) {
						ret.SetCode(TEL_ERR_WAIT_CANCELED);
						break;
					}
					if (m_visualizer->InputPuk(remain, &pukText) < 0) {
						ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_CANCELED);
						break;
					}
					inputPuk = false;
				}
				if (m_aborted) {
					ret.SetCode(TEL_ERR_WAIT_CANCELED);
					break;
				}
				if (m_visualizer->InputNewPin(&pinText) < 0) {
					ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_CANCELED);
					break;
				}
				if (m_aborted) {
					ret.SetCode(TEL_ERR_WAIT_CANCELED);
					break;
				}
				if (m_visualizer->InputNewPinAgain(&pinAgainText) < 0) {
					ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_CANCELED);
					break;
				}

				TelPukCode puk(pukText);
				TelPinCode pin(pinText);
				TelPinCode pinAgain(pinAgainText);

				if (!puk.IsValid()) {
					if (m_aborted) {
						ret.SetCode(TEL_ERR_WAIT_CANCELED);
						break;
					}
					if (m_visualizer->ShowPukIncorrect() < 0) {
						ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_CANCELED);
						break;
					}
					inputPuk = true;
					continue;
				}
				if (pin != pinAgain) {
					if (m_aborted) {
						ret.SetCode(TEL_ERR_WAIT_CANCELED);
						break;
					}
					if (m_visualizer->ShowPinMismatch() < 0) {
						ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_CANCELED);
						break;
					}
					continue;
				}
				if (!pin.IsValid()) {
					if (m_aborted) {
						ret.SetCode(TEL_ERR_WAIT_CANCELED);
						break;
					}
					if (m_visualizer->ShowPinIncorrect() < 0) {
						ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_CANCELED);
						break;
					}
					continue;
				}
				{
					TelephonyResult result;

					result = TelShellServiceClientWrapperFactory::GetInstance()->UnblockPin(
						puk, pin);
					if (result.GetCode() == TEL_ERR_INVALID_PUK)
						TelShellServiceClientWrapperFactory::GetInstance()->GetPinStatus(
							&state);
					ret = result;
				}
				if (ret.GetCode() == TEL_OK) {
					retry = true;
					break;
				}
				if (ret.GetCode() == TEL_ERR_INVALID_PUK ||
				    ret.GetCode() == TEL_ERR_INVALID_PIN) {
					if (state == kPinStatePinRequired) {
						retry = true;
						break;
					}
					if (state == kPinStatePukRequired) {
						if (m_aborted) {
							ret.SetCode(TEL_ERR_WAIT_CANCELED);
							break;
						}
						if (m_visualizer->ShowPukIncorrect() < 0) {
							ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_CANCELED);
							break;
						}
						retry = true;
						break;
					}
					if (state == kPinStatePukBlocked) {
						/* the PUK is blocked too */
						if (m_aborted)
							ret.SetCode(TEL_ERR_WAIT_CANCELED);
						else if (m_visualizer->ShowCannotUnlockPin() < 0)
							ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_BLOCKED);
						break;
					}
					if (m_aborted) {
						ret.SetCode(TEL_ERR_WAIT_CANCELED);
						break;
					}
					if (m_visualizer->ShowError(TEL_PIN_PUK_AUTH_ERR_UNKNOWN_STATE) < 0)
						ret.SetCode(TEL_PIN_PUK_AUTH_ERR_UNKNOWN_STATE);
					break;
				}
				if (m_aborted) {
					ret.SetCode(TEL_ERR_WAIT_CANCELED);
					break;
				}
				if (m_visualizer->ShowError(ret.GetErrorCode()) < 0)
					ret.SetCode(ret.GetErrorCode());
				break;
			}
			if (retry)
				continue;
			break;
		}
		case kPinStatePukBlocked:
			/* the PUK is blocked too */
			if (m_aborted)
				ret.SetCode(TEL_ERR_WAIT_CANCELED);
			else if (m_visualizer->ShowCannotUnlockPin() < 0)
				ret.SetCode(TEL_PIN_PUK_AUTH_ERR_PUK_BLOCKED);
			break;
		default:
			if (m_aborted)
				ret.SetCode(TEL_ERR_WAIT_CANCELED);
			else if (m_visualizer->ShowError(TEL_PIN_PUK_AUTH_ERR_UNKNOWN_STATE) < 0)
				ret.SetCode(TEL_PIN_PUK_AUTH_ERR_UNKNOWN_STATE);
			break;
		}
		m_aborted = false;
		return ret;
	}
}

/* 0x81036C22 */
TelPinPukAuth::TelPinPukAuth(paf::common::SharedPtr<TelPinPukAuthVis> visualizer)
	: m_visualizer(visualizer), m_aborted(false), m_mutex("SceTelPinPukAuthMutex", 0),
	  m_eventCond(m_mutex, "SceTelPinPukAuthCond")
{
	TelShellServiceClientWrapperFactory::GetInstance()->AddObserver(this);
}

/* 0x81036C90 */
TelephonyResult TelPinPukAuth::Authenticate(
	const paf::common::SharedPtr<TelPinPukAuthVis> &visualizer)
{
	TelephonyResult ret;

	if (s_instance != NULL) {
		ret.SetCode(TEL_ERR_ALREADY_INIT);
	} else {
		s_instance = new (telGetAllocator()) TelPinPukAuth(visualizer);
		if (s_instance != NULL) {
			ret = s_instance->Run();
			delete s_instance;
			s_instance = NULL;
		} else {
			ret.SetCode(TEL_ERR_NO_MEMORY);
		}
	}
	return ret;
}

/* 0x81036DCA */
void TelPinPukAuth::Abort()
{
	if (s_instance != NULL) {
		s_instance->m_visualizer->Abort();
		s_instance->m_aborted = true;
		s_instance->m_eventCond.CancelAll();
	}
}

/* 0x81036DF6 */
TelPinPukAuth::~TelPinPukAuth()
{
	TelShellServiceClientWrapperFactory::GetInstance()->RemoveObserver(this);
}

/* 0x81036E94 */
TelPinPukAuthVis::TelPinPukAuthVis(paf::Plugin *plugin)
	: m_plugin(plugin), m_mutex("SceTelPinPukAuthVisMutex", 0),
	  m_eventCond(m_mutex, "SceTelPinPukAuthVisCond"), m_dialogId(-1)
{
	if (plugin != NULL)
		m_pluginName = plugin->GetName();
}

/* 0x81036F04 */
TelPinPukAuthVis::~TelPinPukAuthVis()
{
	m_eventCond.CancelAll();
}

/* 0x81036FE0 */
int TelPinPukAuthVis::WaitForDialog()
{
	TelephonyResult ret;
	TelEventList events;

	events.push_back(paf::common::SharedPtr<TelEventInfo>(new (telGetAllocator())
		TelEventInfo(TEL_PIN_PUK_AUTH_EVENT_DIALOG_CLOSED, -1, -1)));
	m_mutex.Lock();
	ret = m_eventCond.WaitForEvents(0, &events);
	m_mutex.Unlock();
	if (ret.GetCode() != TEL_OK)
		return ret.GetErrorCode();
	return events[0]->GetEventResult();
}

inline int TelPinPukAuthVis::WaitAndClose(int dialogId, void (*close)(int dialogId))
{
	if (dialogId >= 0) {
		paf::thread::RMutex::main_thread_mutex.Unlock();

		int button = WaitForDialog();

		paf::thread::RMutex::main_thread_mutex.Lock();
		if (m_pluginName.length() == 0 || paf::Plugin::Find(m_pluginName.c_str()) != NULL)
			close(dialogId);
		if (button == kDialogButtonCancel || button == kDialogButtonBack) {
			paf::thread::RMutex::main_thread_mutex.Unlock();
			dialogId = -1;
		} else {
			paf::thread::RMutex::main_thread_mutex.Unlock();
			dialogId = 0;
		}
	} else {
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}
	return dialogId;
}

/* 0x8103712A */
int TelPinPukAuthVis::InputPin(int remain, paf::string *pin)
{
	CommonGuiInputDialogParam param;

	param.text = m_plugin->GetString(paf::IDParam("msg_enter_pin"));
	param.subText = MsgDialogFormat(m_plugin->GetString(paf::IDParam("msg_times_left_variable")),
					telFormatWString(L"%d", remain).c_str());
	param.maxLength = kCodeMaxLength;
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.resourcePlugin = m_plugin;
	param.imeType = kCodeImeType;
	param.outText = pin;
	param.priority = GetDialogPriority();
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_7C019CF0(&param), SceCommonGuiDialog_11D35CB5);
}

/* 0x810373F6 */
int TelPinPukAuthVis::InputPuk(int remain, paf::string *puk)
{
	CommonGuiInputDialogParam param;

	param.text = m_plugin->GetString(paf::IDParam("msg_enter_puk"));
	param.subText = MsgDialogFormat(m_plugin->GetString(paf::IDParam("msg_times_left_variable")),
					telFormatWString(L"%d", remain).c_str());
	param.maxLength = kCodeMaxLength;
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.resourcePlugin = m_plugin;
	param.imeType = kCodeImeType;
	param.outText = puk;
	param.priority = GetDialogPriority();
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_7C019CF0(&param), SceCommonGuiDialog_11D35CB5);
}

/* 0x810376C2 */
int TelPinPukAuthVis::InputNewPin(paf::string *pin)
{
	CommonGuiInputDialogParam param;

	param.text = m_plugin->GetString(paf::IDParam("msg_set_new_pin"));
	param.maxLength = kCodeMaxLength;
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.resourcePlugin = m_plugin;
	param.imeType = kCodeImeType;
	param.outText = pin;
	param.priority = GetDialogPriority();
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_7C019CF0(&param), SceCommonGuiDialog_11D35CB5);
}

/* 0x8103789A */
int TelPinPukAuthVis::InputNewPinAgain(paf::string *pin)
{
	CommonGuiInputDialogParam param;

	param.text = m_plugin->GetString(paf::IDParam("msg_reenter_new_pin"));
	param.maxLength = kCodeMaxLength;
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.resourcePlugin = m_plugin;
	param.imeType = kCodeImeType;
	param.outText = pin;
	param.priority = GetDialogPriority();
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_7C019CF0(&param), SceCommonGuiDialog_11D35CB5);
}

/* 0x81037A74 */
int TelPinPukAuthVis::ShowPinIncorrect()
{
	CommonGuiLayoutDialogParam param;

	param.text = m_plugin->GetString(paf::IDParam("msg_error_pin_incorrect"));
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.resourcePlugin = m_plugin;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.priority = GetDialogPriority();
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_CCFCD9A6(&param), SceCommonGuiDialog_BC311DC0);
}

/* 0x81037C96 */
int TelPinPukAuthVis::ShowPinLockedNeedPuk()
{
	CommonGuiMessageDialogParam param(TEL_ERR_PUK_REQUIRED);

	param.buttonCount = 1;
	param.message = m_plugin->GetString(paf::IDParam("msg_error_pin_locked_need_puk"));
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.priority = GetDialogPriority();
	param.resourcePlugin = m_plugin;
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_20B141F1(&param), SceCommonGuiDialog_BC311DC0);
}

/* 0x81037ED8 */
int TelPinPukAuthVis::ShowPukIncorrect()
{
	CommonGuiLayoutDialogParam param;

	param.text = m_plugin->GetString(paf::IDParam("msg_error_puk_incorrect"));
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.resourcePlugin = m_plugin;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.priority = GetDialogPriority();
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_CCFCD9A6(&param), SceCommonGuiDialog_BC311DC0);
}

/* 0x810380F8 */
int TelPinPukAuthVis::ShowPinMismatch()
{
	CommonGuiLayoutDialogParam param;

	param.text = m_plugin->GetString(paf::IDParam("msg_error_pin_mismatch"));
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.resourcePlugin = m_plugin;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.priority = GetDialogPriority();
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_CCFCD9A6(&param), SceCommonGuiDialog_BC311DC0);
}

/* 0x81038318 */
int TelPinPukAuthVis::ShowCannotUnlockPin()
{
	CommonGuiMessageDialogParam param(TEL_ERR_PIN_LOCKED);

	param.buttonCount = 1;
	param.message =
		m_plugin->GetString(paf::IDParam("msg_error_cannot_unlock_pin_contact_operator"));
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.priority = GetDialogPriority();
	param.resourcePlugin = m_plugin;
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_20B141F1(&param), SceCommonGuiDialog_BC311DC0);
}

/* 0x81038554 */
int TelPinPukAuthVis::ShowWait()
{
	paf::thread::RMutexLock lock(&paf::thread::RMutex::main_thread_mutex);
	CommonGuiLayoutDialogParam param;

	param.text = m_plugin->GetString(paf::IDParam("msg_wait"));
	param.resourcePlugin = m_plugin;
	param.layout = SceCommonGuiDialog_2A68B4A4;
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	/* set after the dialog has opened, so the dialog keeps the default priority */
	param.priority = GetDialogPriority();
	return m_dialogId;
}

/* 0x810386FA */
int TelPinPukAuthVis::CloseWait()
{
	paf::thread::RMutex::main_thread_mutex.Lock();
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	paf::thread::RMutex::main_thread_mutex.Unlock();
	return 0;
}

/* 0x8103871E */
int TelPinPukAuthVis::ShowError(int error)
{
	CommonGuiMessageDialogParam param(error);

	param.buttonCount = 0;
	param.handler = new (telGetAllocator()) TelPinPukAuthDialogHandler(this);
	param.priority = GetDialogPriority();
	param.resourcePlugin = m_plugin;
	paf::thread::RMutex::main_thread_mutex.Lock();
	return WaitAndClose(SceCommonGuiDialog_20B141F1(&param), SceCommonGuiDialog_BC311DC0);
}

/* 0x810388CA */
void TelPinPukAuthVis::Abort()
{
	m_eventCond.CancelAll();
}

/* 0x810388D4 */
int TelPinPukAuthVis::GetDialogPriority()
{
	CommonGuiDialogParam param;

	return param.priority;
}

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */
