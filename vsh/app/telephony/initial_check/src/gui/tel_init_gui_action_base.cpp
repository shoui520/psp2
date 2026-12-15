/*
 * tel_init_gui_action_base.cpp: TelInitGuiActionBase
 * (3.650.011-CEX: 0x81001534..0x81002903).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#define TEL_OBSERVABLE_IMPL_NOINLINE_DTOR
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <thread/thread.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "tel_common.h"
#include "tel_common_logic_action.h"
#include "tel_net_ctrl_adapter.h"
#include "tel_pin_puk_auth.h"
#include "tel_shell_service_client_wrapper.h"
#include "tel_shell_service_client_wrapper_factory.h"
#include "telephony_internal.h"
#include "src/tel_init_gui.h"

using namespace telephony;
using namespace telephony::gui::common;
using namespace telephony::initial_check;

namespace {

struct SimErrorRemap {
	int srcCode;
	int dstCode;
};

static const SimErrorRemap s_simErrorRemap[] = {
	{ (int)0x801028B2, TEL_INIT_ERR_SIM_UNAVAILABLE },
	{ (int)0x801028B5, TEL_INIT_ERR_SIM_UNUSABLE },
	{ (int)0x801028B3, TEL_INIT_ERR_SIM_UNUSABLE }
};

static bool s_unloadPosted = false;

static int remapSimError(int code)
{
	for (size_t i = 0; i < sizeof(s_simErrorRemap) / sizeof(s_simErrorRemap[0]); ++i) {
		if (s_simErrorRemap[i].srcCode == code)
			return s_simErrorRemap[i].dstCode;
	}
	return code;
}

} /* namespace */

TelInitGuiActionBase::TelInitGuiActionBase(paf::Plugin *plugin)
	: TelObservableImpl<TelInitGuiAction>("SceTelInitGuiActionBase"),
	  m_mutex("SceTelInitGuiActionBaseMutex", 0),
	  m_eventCond(m_mutex, "SceTelInitGuiActionBaseCond"),
	  m_aborted(false),
	  m_processing(false),
	  m_plugin(plugin),
	  m_skipOperatorDependent(false)
{
}

TelInitGuiActionBase::~TelInitGuiActionBase()
{
}

TelephonyResult TelInitGuiActionBase::Initialize()
{
	TelephonyResult ret;

	ret = TelInitGuiPageBase::Prepare(m_plugin);
	if (ret.GetCode() == 0) {
		ret = m_commonLogicMediator.Initialize(TelInitJobQueue::GetJobQueue());
		if (ret.GetCode() == 0) {
			ret = m_commonLogicMediator.AddObserver(this);
			if (ret.GetCode() == 0) {
				TelShellServiceClientWrapperFactory::GetInstance()->AddObserver(
					this);
				s_unloadPosted = false;
			}
		}
	}
	return ret;
}

TelephonyResult TelInitGuiActionBase::Terminate()
{
	TelephonyResult ret;

	TelShellServiceClientWrapperFactory::GetInstance()->RemoveObserver(this);
	m_commonLogicMediator.RemoveObserver(this);
	m_commonLogicMediator.Finalize();
	TelInitGuiPageBase::Terminate();
	return ret;
}

void TelInitGuiActionBase::Abort()
{
	m_mutex.Lock();
	m_aborted = true;
	TelPinPukAuth::Abort();
	m_commonLogicMediator.Abort();
	m_eventCond.CancelAll();
	m_eventCond.CancelAll();
	m_mutex.Unlock();
}

TelephonyResult TelInitGuiActionBase::InterruptUnload()
{
	TelephonyResult ret;

	m_mutex.Lock();
	m_aborted = true;
	TelPinPukAuth::Abort();
	m_commonLogicMediator.Abort();
	m_eventCond.CancelAll();
	m_eventCond.CancelAll();
	m_mutex.Unlock();

	if (!s_unloadPosted) {
		TelEventInfo ev(TEL_INIT_EVENT_UNLOAD_PLUGIN,
				reinterpret_cast<int>(m_plugin), 0);
		PostMainThread(ev);
		s_unloadPosted = true;
	}
	return ret;
}

void TelInitGuiActionBase::TerminateProc()
{
	if (!s_unloadPosted && !m_aborted) {
		TelEventInfo ev(TEL_INIT_EVENT_UNLOAD_PLUGIN,
				reinterpret_cast<int>(m_plugin), 0);
		PostMainThread(ev);
		s_unloadPosted = true;
	}
}

TelephonyResult TelInitGuiActionBase::RunPinPukAuth()
{
	paf::common::SharedPtr<TelPinPukAuthVis> vis(
		new (telGetAllocator()) TelInitPinInputGui(m_plugin));

	return TelPinPukAuth::Authenticate(vis);
}

TelephonyResult TelInitGuiActionBase::SetApnInfoTemp(const TelOperatorApnInfo &apnInfo)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	ret = TelShellServiceClientWrapperFactory::GetInstance()->SetApnInfoTemp(apnInfo);
	if (ret.GetCode() != 0) {
		PostUnloadPlugin(ret);
		return ret;
	}

	ret = ReconnectNetCtrl();
	if (ret.GetCode() != 0)
		PostUnloadPlugin(ret);
	return ret;
}

TelephonyResult TelInitGuiActionBase::ReconnectNetCtrl()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	if (telIsReleasePdpContextOperator()) {
		ret = TelShellServiceClientWrapperFactory::GetInstance()->ReleasePdpContext();
		if (ret.GetCode() != 0) {
			PostUnloadPlugin(ret);
			return ret;
		}
	}

	ret = TelNetCtrlAdapter::GetInstance()->Disconnect();
	if (ret.GetCode() != 0)
		PostUnloadPlugin(ret);
	return ret;
}

TelephonyResult TelInitGuiActionBase::CheckSimAndPin()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	ret = WaitForGeneralSetup();
	if (ret.GetCode() != 0) {
		PostUnloadPlugin(ret);
		return ret;
	}
	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	int simCondition = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->CheckSimCondition(&simCondition);
	if (ret.GetCode() != 0) {
		PostUnloadPlugin(ret);
		return ret;
	}
	if (simCondition != 0) {
		ret.SetCode(TEL_INIT_ERR_SIM_UNAVAILABLE);
		PostUnloadPlugin(ret);
		return ret;
	}
	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	ret = RunPinPukAuth();
	if (ret.GetCode() != 0)
		return ret;
	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	int controlKeyState = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetControlKeyState(
		&controlKeyState);
	if (ret.GetCode() != 0) {
		PostUnloadPlugin(ret);
		return ret;
	}
	if (controlKeyState == 1) {
		ret.SetCode(TEL_INIT_ERR_SIM_UNUSABLE);
		PostUnloadPlugin(ret);
	}
	return ret;
}

TelephonyResult TelInitGuiActionBase::CheckFlightAndWwan()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	int flightMode = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetFlightMode(&flightMode);
	if (ret.GetCode() != 0) {
		PostUnloadPlugin(ret);
		return ret;
	}
	if (flightMode != 0) {
		ret.SetCode(TEL_INIT_ERR_FLIGHT_MODE);
		PostUnloadPlugin(ret);
		return ret;
	}
	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	bool wwanEnabled = false;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->IsEnableWwan(&wwanEnabled);
	if (ret.GetCode() != 0) {
		PostUnloadPlugin(ret);
		return ret;
	}
	if (!wwanEnabled) {
		ret.SetCode(TEL_INIT_ERR_WWAN_DISABLED);
		PostUnloadPlugin(ret);
	}
	return ret;
}

TelephonyResult TelInitGuiActionBase::CheckOperatorProfile()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	TelObjectList<TelOperatorProfile> profileList;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetOperatorProfileList(
		0, &profileList);
	if (ret.GetCode() != 0) {
		PostUnloadPlugin(ret);
		return ret;
	}
	if (profileList.GetItems().size() == 0) {
		ret.SetCode(TEL_INIT_ERR_NO_PROFILE);
		PostUnloadPlugin(ret);
	}
	return ret;
}

TelephonyResult TelInitGuiActionBase::PostUnloadPlugin(TelephonyResult result)
{
	if (m_aborted) {
		result.SetCode(TEL_INIT_ERR_ABORTED);
		return result;
	}
	if (result.GetCode() == TEL_INIT_ERR_CANCELED)
		return TelephonyResult();

	if (!s_unloadPosted && !m_aborted) {
		TelEventInfo ev(TEL_INIT_EVENT_UNLOAD_PLUGIN,
				reinterpret_cast<int>(m_plugin), 0);
		PostMainThread(ev);
		s_unloadPosted = true;
	}
	return TelephonyResult();
}

TelephonyResult TelInitGuiActionBase::OpenDialog(const paf::wstring &message,
						 const CommonGuiDialogPage *page,
						 const paf::ui::Dialog::PartsList *parts,
						 const CommonGuiDialogButton *buttons)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	TelInitDialogCallbackObject *cb = new (telGetAllocator()) TelInitDialogCallbackObject();

	if (cb == NULL) {
		ret.SetCode(TEL_INIT_ERR_NO_MEMORY);
		return ret;
	}
	cb->AddObserver(this);

	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = m_plugin;
	param.handler = cb;
	param.text = message;
	param.layout.page = page;
	param.layout.parts = parts;
	param.layout.buttons = buttons;

	paf::thread::RMutex::main_thread_mutex.Lock();
	int dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

	if (dialogId < 0) {
		paf::thread::RMutex::main_thread_mutex.Unlock();
		cb->RemoveObserver(this);
		delete cb;
		ret.SetCode(dialogId);
		return ret;
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();

	paf::vector<paf::common::SharedPtr<TelEventInfo>,
		    TelAllocator<paf::common::SharedPtr<TelEventInfo> > > waitEvents;

	waitEvents.push_back(paf::common::SharedPtr<TelEventInfo>(
		new (telGetAllocator()) TelEventInfo(TEL_INIT_EVENT_DIALOG_CANCELED, -1, -1)));
	waitEvents.push_back(paf::common::SharedPtr<TelEventInfo>(
		new (telGetAllocator()) TelEventInfo(TEL_INIT_EVENT_DIALOG_ACCEPTED, -1, -1)));

	m_mutex.Lock();
	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		m_mutex.Unlock();
	} else {
		ret = m_eventCond.WaitForEvents(0, &waitEvents);
		m_mutex.Unlock();
		if (ret.GetCode() == 0 && !waitEvents.empty()) {
			if (waitEvents[0]->GetEventId() == TEL_INIT_EVENT_DIALOG_CANCELED)
				ret.SetCode(TEL_INIT_ERR_CANCELED);
		}
	}

	if (!m_aborted) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		SceCommonGuiDialog_BC311DC0(dialogId);
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}

	cb->RemoveObserver(this);
	delete cb;
	return ret;
}

TelephonyResult TelInitGuiActionBase::WaitForGeneralSetup()
{
	TelephonyResult ret;
	int state = 0;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(&state);
	if (ret.GetCode() != 0)
		return ret;

	if (state == 0) {
		paf::vector<paf::common::SharedPtr<TelEventInfo>,
			    TelAllocator<paf::common::SharedPtr<TelEventInfo> > > waitEvents;

		waitEvents.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(0x20001, -1, -1)));
		waitEvents.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator()) TelEventInfo(0x20002, -1, -1)));

		m_mutex.Lock();
		if (m_aborted) {
			ret.SetCode(TEL_INIT_ERR_ABORTED);
			m_mutex.Unlock();
			return ret;
		}
		ret = m_eventCond.WaitForEvents(0, &waitEvents);
		m_mutex.Unlock();
		if (ret.GetCode() != 0)
			return ret;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetGeneralLogicStatus(
			&state);
		if (ret.GetCode() != 0)
			return ret;
	}

	int remapped = remapSimError(ret.GetCode());

	if (remapped != ret.GetCode())
		ret.SetCode(remapped);
	return ret;
}

void TelInitGuiActionBase::OnNotify(const TelEventInfo &event)
{
	m_eventCond.OnEvent(event);
}

void TelInitGuiActionBase::OnMainThreadEvent(const TelEventInfo *event)
{
	if (event != NULL && event->GetEventId() == TEL_INIT_EVENT_UNLOAD_PLUGIN) {
		paf::Plugin *plugin = reinterpret_cast<paf::Plugin *>(event->GetEventArg());

		if (plugin != NULL)
			paf::Plugin::UnloadAsync(plugin, NULL, 1);
	}
}
