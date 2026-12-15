/*
 * tel_init_gui_mediator.cpp: TelInitGuiMediator ("SceTelInitGuiMediator")
 * (3.650.011-CEX: 0x81000854..0x81000f1f).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include <plugin.h>
#include "tel_common.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_shell_service_client_wrapper.h"
#include "tel_shell_service_client_wrapper_factory.h"
#include "src/tel_init_gui.h"

using namespace telephony;
using namespace telephony::gui::common;
using namespace telephony::initial_check;

TelInitGuiMediator::TelInitGuiMediator(paf::Plugin *plugin, TelInitGuiAction *action)
	: TelMessageThread("SceTelInitGuiMediator", 0x1000010A, 0x3000),
	  m_action(action),
	  m_fsm(*action),
	  m_plugin(plugin)
{
}

TelInitGuiMediator::~TelInitGuiMediator()
{
}

TelephonyResult TelInitGuiMediator::Initialize()
{
	TelephonyResult ret;

	m_fsm.setDebugFlag(true);
	return ret;
}

TelephonyResult TelInitGuiMediator::Start()
{
	TelephonyResult ret;

	TelShellServiceClientWrapperFactory::GetInstance()->AddObserver(this);
	m_action->AddObserver(this);
	ret = StartThread(NULL);
	return ret;
}

TelephonyResult TelInitGuiMediator::StopThread()
{
	TelephonyResult ret;

	m_action->Abort();
	m_action->RemoveObserver(this);
	TelShellServiceClientWrapperFactory::GetInstance()->RemoveObserver(this);
	return ret;
}

TelephonyResult TelInitGuiMediator::Terminate()
{
	TelephonyResult ret;

	ret = TelMessageThread::StopThread();
	return ret;
}

void TelInitGuiMediator::OnNotify(const TelEventInfo &event)
{
	if (event.GetEventId() == TEL_INIT_EVENT_INTERRUPT_UNLOAD) {
		m_action->InterruptUnload();
	} else if (!m_action->IsProcessing()) {
		PostMessage(event);
	}
}

void TelInitGuiMediator::OnHandleEvent(const TelEventInfo &event)
{
	switch (event.GetEventId()) {
	case 0x101:
		OnStart(event);
		break;
	case 0x102:
		OnStop(event);
		break;
	case TEL_INIT_EVENT_PIN_PUK_AUTH_FINISHED:
		OnPinPukAuthProcFinished(event);
		break;
	case TEL_INIT_EVENT_OPERATOR_DEPENDENT_FINISHED:
		OnOperatorDependentProcFinished(event);
		break;
	default:
		break;
	}
}

void TelInitGuiMediator::OnStart(const TelEventInfo &event)
{
	(void)event;
	m_fsm.Run();

	TelephonyResult ret;
	paf::string regPath("/CONFIG/TEL");
	paf::string regKey("is_com_exist");
	int comExist = 0;
	TelRegistoryAccessor reg;

	ret = reg.Initialize();
	ret = reg.Open(regPath);
	ret = reg.GetInt(regKey, &comExist);
	ret = reg.Close();
	ret = reg.Terminate();

	if (comExist == 2) {
		int enabled = 0;
		paf::string iniPath("vs0:vsh/shell/telephony/tel_config.ini");
		paf::string iniKey("INITIAL_CHECK_ENABLED");
		TelIniFileAccessor ini;

		ret = ini.Initialize();
		if (ret.GetCode() == 0) {
			ret = ini.Open(iniPath, 0);
			if (ret.GetCode() == 0) {
				ret = ini.GetInt(iniKey, &enabled);
				ret = ini.Close();
				ret = ini.Terminate();
			}
		}
		if (enabled == 0)
			m_action->SetSkipOperatorDependent();
	}
}

void TelInitGuiMediator::OnStop(const TelEventInfo &event)
{
	(void)event;
	m_action->Abort();
	TelNetCtrlAdapter::GetInstance()->Abort();
	TelShellServiceClientWrapperFactory::GetInstance()->Abort();
	TelTimerManager::GetInstance()->CancelAllTimers();
}

void TelInitGuiMediator::OnPinPukAuthProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() == 0)
		m_fsm.PinPukAuthProcOK();
	else
		m_fsm.PinPukAuthProcNG();
}

void TelInitGuiMediator::OnOperatorDependentProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() == 0)
		m_fsm.OperatorDependentProcOK();
	else
		m_fsm.OperatorDependentProcNG();
}
