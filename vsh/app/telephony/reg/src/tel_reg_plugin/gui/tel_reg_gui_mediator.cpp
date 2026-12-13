/*
 * tel_reg_gui_mediator.cpp: TelRegGuiMediator, which observes the GUI action and the shell
 * service, and on its message thread ("SceTelRegGuiMediator") turns their events into
 * transitions of the GUI state machine (3.650.011-CEX: 0x810009BC..0x8100127B).
 */
#include <stddef.h>
#include "tel_reg_gui_mediator.h"
#include "tel_reg_gui_page_base.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_shell_service_client_wrapper_factory.h"

namespace telephony {
namespace reg {
namespace gui {

using telephony::gui::common::TelNetCtrlAdapter;
using telephony::gui::common::TelShellServiceClientWrapperFactory;

/* 0x810009BC */
TelRegGuiMediator::TelRegGuiMediator(paf::Plugin *plugin, TelRegGuiAction *action)
	: TelMessageThread("SceTelRegGuiMediator", 0x10000100, 0x4000), m_action(action),
	  m_fsm(*action), m_plugin(plugin), m_stopped(false)
{
}

/* 0x81000A5E */
TelRegGuiMediator::~TelRegGuiMediator()
{
}

/* 0x81000ADA */
TelephonyResult TelRegGuiMediator::Initialize()
{
	TelephonyResult ret;

	ret = TelRegGuiPageBase::Prepare(m_plugin);
	if (ret.GetCode() == 0) {
		ret = TelRegGuiPageBase::Initialize();
		if (ret.GetCode() == 0)
			m_fsm.setDebugFlag(true);
	}
	return ret;
}

/* 0x81000B44 */
TelephonyResult TelRegGuiMediator::Start()
{
	TelephonyResult ret;

	TelShellServiceClientWrapperFactory::GetInstance()->AddObserver(this);
	m_action->AddObserver(this);
	TelMessageThread::StartThread(NULL);
	return ret;
}

/* 0x81000B94 */
TelephonyResult TelRegGuiMediator::StopThread()
{
	TelephonyResult ret;

	TelRegGuiPageBase::SetStopped(true);
	ret = m_action->Abort();
	m_action->RemoveObserver(this);
	TelShellServiceClientWrapperFactory::GetInstance()->RemoveObserver(this);
	return ret;
}

/* 0x81000BF6 */
TelephonyResult TelRegGuiMediator::Terminate()
{
	TelephonyResult ret;

	TelMessageThread::StopThread();
	ret = TelRegGuiPageBase::Terminate();
	return ret;
}

/* 0x81000C40 */
void TelRegGuiMediator::OnNotify(const TelEventInfo &event)
{
	if (event.GetEventId() == TEL_REG_GUI_EVENT_INTERRUPT_UNLOAD) {
		m_action->Interrupt();
		PostMessage(event);
	} else if (!m_action->IsProcessing() && !m_stopped) {
		PostMessage(event);
	}
}

/* 0x81000CCA */
void TelRegGuiMediator::OnNetworkConnectionProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() == TEL_REG_GUI_ERR_CANCELED)
		m_fsm.Canceled();
	else if (event.GetEventArg() != 0)
		m_fsm.NetworkConnectionProcNG();
	else
		m_fsm.NetworkConnectionProcOK();
}

/* 0x81000D3C */
void TelRegGuiMediator::OnCancelProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0)
		m_fsm.CancelProcNG();
	else
		m_fsm.CancelProcOK();
}

/* 0x81000D7E */
void TelRegGuiMediator::OnPostConnectionFailedProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0)
		m_fsm.PostConnectionFailedProcNG();
	else
		m_fsm.PostConnectionFailedProcOK();
}

/* 0x81000DC0 */
void TelRegGuiMediator::OnPostConnectionProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0)
		m_fsm.PostConnectionProcNG();
	else
		m_fsm.PostConnectionProcOK();
}

/* 0x81000E02 */
void TelRegGuiMediator::OnBackProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0)
		m_fsm.BackProcNG();
	else
		m_fsm.BackProcOK();
}

/* 0x81000E44 */
void TelRegGuiMediator::OnSetApnProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0)
		m_fsm.SetApnProcProcNG();
	else
		m_fsm.SetApnProcProcOK();
}

/* 0x81000E86 */
void TelRegGuiMediator::OnCheckEnvProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0)
		m_fsm.CheckEnvProcNG();
	else
		m_fsm.CheckEnvProcOK();
}

/* 0x81000EC8 */
void TelRegGuiMediator::OnPreConnectionProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0)
		m_fsm.PreConnectionProcNG();
	else
		m_fsm.PreConnectionProcOK();
}

/* 0x81000F0A */
void TelRegGuiMediator::OnPrepareProcFinished(const TelEventInfo &event)
{
	if (event.GetEventArg() != 0)
		m_fsm.PrepareProcNG();
	else
		m_fsm.PrepareProcOK();
}

/* 0x81000F4E */
void TelRegGuiMediator::OnHandleEvent(const TelEventInfo &event)
{
	switch (event.GetEventId()) {
	case TEL_EVENT_THREAD_START:
		m_fsm.Run();
		break;
	case TEL_EVENT_THREAD_STOP: {
		TelephonyResult ret;

		ret = m_action->Interrupt();
		ret = TelNetCtrlAdapter::GetInstance()->Abort();
		ret = TelShellServiceClientWrapperFactory::GetInstance()->Abort();
		break;
	}
	case TEL_REG_GUI_EVENT_CANCELED:
		m_fsm.Canceled();
		break;
	case TEL_REG_GUI_EVENT_ACCEPTED:
		m_fsm.Accepted();
		break;
	case TEL_REG_GUI_EVENT_TO_EXIT:
		m_fsm.ToExit();
		break;
	case TEL_REG_GUI_EVENT_EMPTY_APN_INFO_LIST_ITEMS:
		m_fsm.EmptyApnInfoListItems();
		break;
	case TEL_REG_GUI_EVENT_APN_LIST_DID_CHANGE:
		m_fsm.ApnListDidChange(static_cast<const TelOperatorApnInfoEvent &>(event).GetData());
		break;
	case TEL_REG_GUI_EVENT_BACK:
		m_fsm.Back();
		break;
	case TEL_REG_GUI_EVENT_APN_SELECTED:
		m_fsm.ApnSelected(static_cast<const TelOperatorApnInfoEvent &>(event).GetData());
		break;
	case TEL_REG_GUI_EVENT_PREPARE_PROC_FINISHED:
		OnPrepareProcFinished(event);
		break;
	case TEL_REG_GUI_EVENT_PRE_CONNECTION_PROC_FINISHED:
		OnPreConnectionProcFinished(event);
		break;
	case TEL_REG_GUI_EVENT_CHECK_ENV_PROC_FINISHED:
		OnCheckEnvProcFinished(event);
		break;
	case TEL_REG_GUI_EVENT_SET_APN_PROC_FINISHED:
		OnSetApnProcFinished(event);
		break;
	case TEL_REG_GUI_EVENT_BACK_PROC_FINISHED:
		OnBackProcFinished(event);
		break;
	case TEL_REG_GUI_EVENT_POST_CONNECTION_PROC_FINISHED:
		OnPostConnectionProcFinished(event);
		break;
	case TEL_REG_GUI_EVENT_POST_CONNECTION_FAILED_PROC_FINISHED:
		OnPostConnectionFailedProcFinished(event);
		break;
	case TEL_REG_GUI_EVENT_CANCEL_PROC_FINISHED:
		OnCancelProcFinished(event);
		break;
	case TEL_REG_GUI_EVENT_NETWORK_CONNECTION_PROC_FINISHED:
		OnNetworkConnectionProcFinished(event);
		break;
	case TEL_REG_GUI_EVENT_INTERRUPT_UNLOAD:
		m_fsm.InterruptUnload();
		break;
	default:
		break;
	}
}

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */
