/*
 * tel_init_gui_action.cpp: TelInitGuiActionFactory, TelInitGuiActionJp,
 * TelInitGuiActionUs, TelInitGuiActionDefault
 * (3.650.011-CEX: 0x81001360..0x81001533, 0x81002904..0x81003c77).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <thread/thread.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "tel_common.h"
#include "tel_shell_service_client_wrapper.h"
#include "tel_shell_service_client_wrapper_factory.h"
#include "src/tel_init_gui.h"

using namespace telephony;
using namespace telephony::gui::common;
using namespace telephony::initial_check;

namespace {

template <class T>
TelInitGuiAction *createInitGuiAction(paf::Plugin *plugin)
{
	return new (telGetAllocator()) T(plugin);
}

struct ProductActionMap {
	int productCode;
	TelInitGuiAction *(*create)(paf::Plugin *plugin);
};

static const ProductActionMap s_productActionMap[] = {
	{ 1, createInitGuiAction<TelInitGuiActionJp> },
	{ 2, createInitGuiAction<TelInitGuiActionUs> },
	{ 3, createInitGuiAction<TelInitGuiActionDefault> },
	{ 4, createInitGuiAction<TelInitGuiActionDefault> },
	{ 5, createInitGuiAction<TelInitGuiActionDefault> },
	{ 6, createInitGuiAction<TelInitGuiActionDefault> }
};

} /* namespace */

/* ------------------------------------------------------------------
 * TelInitGuiActionFactory
 * ------------------------------------------------------------------ */

TelInitGuiActionFactory::TelInitGuiActionFactory(int productCode)
	: m_productCode(productCode)
{
}

TelInitGuiActionFactory::~TelInitGuiActionFactory()
{
}

TelInitGuiAction *TelInitGuiActionFactory::Create(paf::Plugin *plugin)
{
	for (size_t i = 0; i < sizeof(s_productActionMap) / sizeof(s_productActionMap[0]); ++i) {
		if (s_productActionMap[i].productCode == m_productCode)
			return s_productActionMap[i].create(plugin);
	}
	return createInitGuiAction<TelInitGuiActionDefault>(plugin);
}

/* ------------------------------------------------------------------
 * TelInitGuiActionJp
 * ------------------------------------------------------------------ */

TelInitGuiActionJp::TelInitGuiActionJp(paf::Plugin *plugin)
	: TelInitGuiActionBase(plugin)
{
}

TelInitGuiActionJp::~TelInitGuiActionJp()
{
}

void TelInitGuiActionJp::PinPukAuthProc()
{
	m_processing = true;
	TelephonyResult ret = CheckSimAndPin();

	m_processing = false;
	TelEventInfo ev(TEL_INIT_EVENT_PIN_PUK_AUTH_FINISHED, ret.GetCode(), 0);
	NotifyObservers(ev);
}

void TelInitGuiActionJp::OperatorDependentProc()
{
	m_processing = true;
	m_processing = false;
	TelEventInfo ev(TEL_INIT_EVENT_OPERATOR_DEPENDENT_FINISHED, 0, 0);
	NotifyObservers(ev);
}

/* ------------------------------------------------------------------
 * TelInitGuiActionUs
 * ------------------------------------------------------------------ */

TelInitGuiActionUs::TelInitGuiActionUs(paf::Plugin *plugin)
	: TelInitGuiActionBase(plugin)
{
}

TelInitGuiActionUs::~TelInitGuiActionUs()
{
}

void TelInitGuiActionUs::PinPukAuthProc()
{
	m_processing = true;
	TelephonyResult ret = CheckSimAndPin();

	if (ret.GetCode() == 0) {
		ret = CheckOperatorProfile();
		if (ret.GetCode() == 0)
			ret = CheckFlightAndWwan();
	}

	m_processing = false;
	TelEventInfo ev(TEL_INIT_EVENT_PIN_PUK_AUTH_FINISHED, ret.GetCode(), 0);
	NotifyObservers(ev);
}

TelephonyResult TelInitGuiActionUs::CheckNeedActivation()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	bool initialized = false;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->IsApnInfoInitialized(
		&initialized);
	if (ret.GetCode() != 0)
		return ret;

	if (!initialized) {
		int simState = 0;

		ret = TelShellServiceClientWrapperFactory::GetInstance()->GetBillingPlan(
			&simState);
		if (ret.GetCode() != 0)
			return ret;
		if (simState == 0 || simState == 3)
			ret.SetCode(TEL_INIT_ERR_BILLING_PLAN_NOT_SET);
	}
	return ret;
}

TelephonyResult TelInitGuiActionUs::RunNetworkRegistrationCheck()
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	ret = m_commonLogicMediator.RunNetworkRegistrationCheck();
	{
		paf::vector<paf::common::SharedPtr<TelEventInfo>,
			    TelAllocator<paf::common::SharedPtr<TelEventInfo> > > waitEvents;

		waitEvents.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator())
				TelEventInfo(TEL_INIT_EVENT_NET_REGISTRATION_CHECK, -1, -1)));

		m_mutex.Lock();
		if (m_aborted) {
			ret.SetCode(TEL_INIT_ERR_ABORTED);
			m_mutex.Unlock();
			return ret;
		}
		ret = m_eventCond.WaitForEvents(0xEA60, &waitEvents);
		m_mutex.Unlock();
		if (ret.GetCode() == TEL_ERR_WAIT_TIMEOUT) {
			ret.SetCode(TEL_INIT_ERR_NET_REGISTRATION_TIMEOUT);
			return ret;
		}
		if (ret.GetCode() != 0)
			return ret;
		if (!waitEvents.empty() && waitEvents[0]->GetEventArg() != 0) {
			int err = waitEvents[0]->GetEventResult();
			if (err == 0)
				err = TEL_INIT_ERR_OUT_OF_SERVICE;
			ret.SetCode(err);
			return ret;
		}
	}

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	ret = m_commonLogicMediator.RunBillingPlanCheck();
	{
		paf::vector<paf::common::SharedPtr<TelEventInfo>,
			    TelAllocator<paf::common::SharedPtr<TelEventInfo> > > waitEvents;

		waitEvents.push_back(paf::common::SharedPtr<TelEventInfo>(
			new (telGetAllocator())
				TelEventInfo(TEL_INIT_EVENT_BILLING_PLAN_CHECK, -1, -1)));

		m_mutex.Lock();
		if (m_aborted) {
			ret.SetCode(TEL_INIT_ERR_ABORTED);
			m_mutex.Unlock();
			return ret;
		}
		ret = m_eventCond.WaitForEvents(0x2BF20, &waitEvents);
		m_mutex.Unlock();
		if (ret.GetCode() != 0)
			return ret;
		if (!waitEvents.empty() && waitEvents[0]->GetEventArg() != 0)
			ret.SetCode(waitEvents[0]->GetEventResult());
	}
	return ret;
}

void TelInitGuiActionUs::OperatorDependentProc()
{
	m_processing = true;
	TelephonyResult ret;

	if (!m_skipOperatorDependent) {
		ret = CheckNeedActivation();
		if (ret.GetCode() == TEL_INIT_ERR_BILLING_PLAN_NOT_SET) {
			CommonGuiLayoutDialogParam param;

			param.resourcePlugin = m_plugin;
			param.layout = SceCommonGuiDialog_2A68B4A4;
			param.priority = m_plugin->m_draw_priority;
			param.text = m_plugin->GetString(paf::IDParam(0xB4C8C319));

			paf::thread::RMutex::main_thread_mutex.Lock();
			int dialogId = SceCommonGuiDialog_CCFCD9A6(&param);

			if (dialogId >= 0) {
				TelInitPsButtonUtil::Lock();
				TelInitIndicatorUtil::Lock();
				paf::thread::RMutex::main_thread_mutex.Unlock();

				ret = RunNetworkRegistrationCheck();

				if (!m_aborted) {
					paf::thread::RMutex::main_thread_mutex.Lock();
					SceCommonGuiDialog_BC311DC0(dialogId);
					TelInitIndicatorUtil::Unlock();
					TelInitPsButtonUtil::Unlock();
					paf::thread::RMutex::main_thread_mutex.Unlock();
				}
			} else {
				paf::thread::RMutex::main_thread_mutex.Unlock();
				ret.SetCode(dialogId);
			}
		}
	}

	m_processing = false;
	TelEventInfo ev(TEL_INIT_EVENT_OPERATOR_DEPENDENT_FINISHED, ret.GetCode(), 0);
	NotifyObservers(ev);
}

/* ------------------------------------------------------------------
 * TelInitGuiActionDefault
 * ------------------------------------------------------------------ */

TelInitGuiActionDefault::TelInitGuiActionDefault(paf::Plugin *plugin)
	: TelInitGuiActionBase(plugin)
{
}

TelInitGuiActionDefault::~TelInitGuiActionDefault()
{
}

void TelInitGuiActionDefault::PinPukAuthProc()
{
	m_processing = true;
	TelephonyResult ret = CheckSimAndPin();

	m_processing = false;
	TelEventInfo ev(TEL_INIT_EVENT_PIN_PUK_AUTH_FINISHED, ret.GetCode(), 0);
	NotifyObservers(ev);
}

bool TelInitGuiActionDefault::CheckNeedApnSelect(
	TelObjectList<TelOperatorApnInfo> *outList)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return false;
	}

	bool initialized = false;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->IsApnInfoInitialized(
		&initialized);
	if (ret.GetCode() != 0 || initialized)
		return false;
	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return false;
	}

	TelObjectList<TelOperatorApnInfo> apnList;

	ret = TelShellServiceClientWrapperFactory::GetInstance()->GetApnInfoList(&apnList);
	if (ret.GetCode() != 0)
		return false;

	paf::vector<TelOperatorApnInfo> &items = apnList.GetItems();

	if (items.empty())
		return false;

	for (paf::vector<TelOperatorApnInfo>::iterator it = items.begin(); it != items.end();
	     ++it) {
		if (it->IsAutoSelectable())
			return false;
	}

	for (paf::vector<TelOperatorApnInfo>::iterator it = items.begin(); it != items.end(); ) {
		if (it->GetBillingPlan() == 3)
			it = items.erase(it);
		else
			++it;
	}

	if (items.empty())
		return false;

	*outList = apnList;
	return true;
}

TelephonyResult TelInitGuiActionDefault::RunApnSelect(
	const TelObjectList<TelOperatorApnInfo> &apnList,
	TelObjectList<TelOperatorApnInfo> *outSelected)
{
	TelephonyResult ret;

	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		return ret;
	}

	TelInitApnSelectGui gui;

	gui.AddObserver(this);
	gui.Open(apnList);
	TelInitPsButtonUtil::Lock();
	TelInitIndicatorUtil::Lock();

	paf::vector<paf::common::SharedPtr<TelEventInfo>,
		    TelAllocator<paf::common::SharedPtr<TelEventInfo> > > waitEvents;

	waitEvents.push_back(paf::common::SharedPtr<TelEventInfo>(
		new (telGetAllocator()) TelEventInfo(TEL_INIT_EVENT_APN_SELECTED, -1, -1)));

	m_mutex.Lock();
	if (m_aborted) {
		ret.SetCode(TEL_INIT_ERR_ABORTED);
		m_mutex.Unlock();
	} else {
		ret = m_eventCond.WaitForEvents(0, &waitEvents);
		m_mutex.Unlock();
		if (ret.GetCode() == 0 && !waitEvents.empty()) {
			if (waitEvents[0]->GetEventArg() == 1) {
				const TelOperatorApnInfoEvent *apnEv =
					static_cast<const TelOperatorApnInfoEvent *>(
						waitEvents[0].get());
				outSelected->GetItems().push_back(apnEv->GetData());
			}
		}
	}

	if (!m_aborted) {
		gui.Close();
		TelInitIndicatorUtil::Unlock();
		TelInitPsButtonUtil::Unlock();
	}
	gui.RemoveObserver(this);
	return ret;
}

void TelInitGuiActionDefault::OperatorDependentProc()
{
	m_processing = true;
	TelephonyResult ret;

	if (!m_skipOperatorDependent) {
		do {
			TelObjectList<TelOperatorApnInfo> apnList;

			if (!CheckNeedApnSelect(&apnList))
				break;

			TelObjectList<TelOperatorApnInfo> selectedList;

			ret = RunApnSelect(apnList, &selectedList);
			if (ret.GetCode() != 0)
				break;

			if (selectedList.GetItems().empty())
				break;

			ret = SetApnInfoTemp(selectedList.GetItems()[0]);
			if (ret.GetCode() != 0)
				break;
		} while (0);
	}

	m_processing = false;
	TelEventInfo ev(TEL_INIT_EVENT_OPERATOR_DEPENDENT_FINISHED, ret.GetCode(), -1);
	NotifyObservers(ev);
}
