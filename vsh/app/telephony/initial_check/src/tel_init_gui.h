/*
 * tel_init_gui.h: shared declarations for tel_initial_check_plugin.suprx.
 */
#ifndef TEL_INIT_GUI_H
#define TEL_INIT_GUI_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_list_view.h>
#include <widget/w_scene.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "tel_common.h"
#include "tel_common_logic_mediator.h"
#include "tel_event_cond.h"
#include "tel_main_thread_dispatcher.h"
#include "tel_observable_impl.h"
#include "tel_pin_puk_auth.h"
#include "statemap.h"

namespace telephony {
namespace initial_check {

/* Events exchanged between tel_initial_check_plugin components */
enum TelInitGuiEvent {
	TEL_INIT_EVENT_DIALOG_CANCELED = 0x11022,
	TEL_INIT_EVENT_DIALOG_ACCEPTED = 0x11023,
	TEL_INIT_EVENT_APN_SELECTED = 0x11038,
	TEL_INIT_EVENT_UNLOAD_PLUGIN = 0x1103B,
	TEL_INIT_EVENT_PIN_PUK_AUTH_FINISHED = 0x11044,
	TEL_INIT_EVENT_OPERATOR_DEPENDENT_FINISHED = 0x11045,
	TEL_INIT_EVENT_INTERRUPT_UNLOAD = 0x20019,
	TEL_INIT_EVENT_BILLING_PLAN_CHECK = 0x20101,
	TEL_INIT_EVENT_NET_REGISTRATION_CHECK = 0x20103
};

/* Error codes used by tel_initial_check_plugin */
enum TelInitGuiError {
	TEL_INIT_ERR_ALREADY_UNLOCKED = (int)0x8010280B,
	TEL_INIT_ERR_ABORTED = (int)0x8010280F,
	TEL_INIT_ERR_SIM_UNAVAILABLE = (int)0x80102A02,
	TEL_INIT_ERR_SIM_UNUSABLE = (int)0x80102A03,
	TEL_INIT_ERR_FLIGHT_MODE = (int)0x80102A04,
	TEL_INIT_ERR_WWAN_DISABLED = (int)0x80102A05,
	TEL_INIT_ERR_NO_PROFILE = (int)0x80102A09,
	TEL_INIT_ERR_NET_REGISTRATION_TIMEOUT = (int)0x80102A0B,
	TEL_INIT_ERR_CANCELED = (int)0x80102A0C,
	TEL_INIT_ERR_BILLING_PLAN_NOT_SET = (int)0x80102A0D,
	TEL_INIT_ERR_OUT_OF_SERVICE = (int)0x80102A0E,
	TEL_INIT_ERR_NO_APN_INFO = (int)0x80102A11,
	TEL_INIT_ERR_APN_AUTO_SELECTABLE = (int)0x80102A12,
	TEL_INIT_ERR_NO_MEMORY = (int)0x80AF0022
};

/* ------------------------------------------------------------------
 * Common utilities
 * ------------------------------------------------------------------ */

class TelInitJobQueue {
public:
	static TelephonyResult Initialize();
	static TelephonyResult Terminate();
	static paf::job::JobQueue *GetJobQueue();
};

class TelInitIndicatorUtil {
public:
	TelInitIndicatorUtil();
	virtual ~TelInitIndicatorUtil();

	static TelephonyResult CreateInstance();
	static TelephonyResult DestroyInstance();
	static TelephonyResult Lock();
	static TelephonyResult Unlock();

private:
	__attribute__((noinline)) TelephonyResult UnlockInternal();

	static TelInitIndicatorUtil *s_instance;
	paf::thread::Mutex m_mutex;
	int m_lockCount;
};

class TelInitPsButtonUtil {
public:
	TelInitPsButtonUtil();
	virtual ~TelInitPsButtonUtil();

	static TelephonyResult CreateInstance();
	static TelephonyResult DestroyInstance();
	static TelephonyResult Lock();
	static TelephonyResult Unlock();

private:
	static int OnPsButtonCallback(int eventType, int arg);

	static TelInitPsButtonUtil *s_instance;
	paf::thread::Mutex m_mutex;
	int m_lockCount;
};

/* ------------------------------------------------------------------
 * GUI Action interface & factory
 * ------------------------------------------------------------------ */

class TelInitGuiAction : public TelObservableInterface, public TelObserver {
public:
	virtual ~TelInitGuiAction() {}

	virtual TelephonyResult Initialize() = 0;
	virtual TelephonyResult Terminate() = 0;
	virtual void Abort() = 0;
	virtual TelephonyResult InterruptUnload() = 0;
	virtual void TerminateProc() = 0;
	virtual void SetSkipOperatorDependent() = 0;
	virtual void PinPukAuthProc() = 0;
	virtual void OperatorDependentProc() = 0;
	virtual bool IsProcessing() const = 0;
};

class TelInitGuiActionFactory {
public:
	explicit TelInitGuiActionFactory(int productCode);
	~TelInitGuiActionFactory();

	TelInitGuiAction *Create(paf::Plugin *plugin);

private:
	int m_productCode;
};

class TelInitGuiActionBase
	: public telephony::gui::common::TelObservableImpl<TelInitGuiAction>,
	  public telephony::gui::common::TelMainThreadDispatcher {
public:
	explicit TelInitGuiActionBase(paf::Plugin *plugin);
	virtual ~TelInitGuiActionBase();

	virtual TelephonyResult Initialize();
	virtual TelephonyResult Terminate();
	virtual void Abort();
	virtual TelephonyResult InterruptUnload();
	virtual void TerminateProc();
	virtual void SetSkipOperatorDependent()
	{
		m_skipOperatorDependent = true;
	}
	virtual bool IsProcessing() const
	{
		return m_processing;
	}

protected:
	virtual TelephonyResult RunPinPukAuth();
	virtual TelephonyResult SetApnInfoTemp(const TelOperatorApnInfo &apnInfo);
	virtual TelephonyResult ReconnectNetCtrl();
	virtual TelephonyResult CheckSimAndPin();
	virtual TelephonyResult CheckFlightAndWwan();
	virtual TelephonyResult CheckOperatorProfile();
	virtual TelephonyResult PostUnloadPlugin(TelephonyResult result);
	virtual TelephonyResult OpenDialog(const paf::wstring &message,
					   const CommonGuiDialogPage *page,
					   const paf::ui::Dialog::PartsList *parts,
					   const CommonGuiDialogButton *buttons);
	virtual TelephonyResult WaitForGeneralSetup();

	virtual void OnNotify(const TelEventInfo &event);
	virtual void OnMainThreadEvent(const TelEventInfo *event);

	paf::thread::Mutex m_mutex;
	telephony::gui::common::TelEventCond m_eventCond;
	bool m_aborted;
	bool m_processing;
	telephony::gui::common::TelCommonLogicMediator m_commonLogicMediator;
	paf::Plugin *m_plugin;
	bool m_skipOperatorDependent;
};

class TelInitGuiActionJp : public TelInitGuiActionBase {
public:
	__attribute__((noinline)) explicit TelInitGuiActionJp(paf::Plugin *plugin);
	virtual ~TelInitGuiActionJp();

	virtual void PinPukAuthProc();
	virtual void OperatorDependentProc();
};

class TelInitGuiActionUs : public TelInitGuiActionBase {
public:
	__attribute__((noinline)) explicit TelInitGuiActionUs(paf::Plugin *plugin);
	virtual ~TelInitGuiActionUs();

	virtual void PinPukAuthProc();
	virtual void OperatorDependentProc();

private:
	__attribute__((noinline)) TelephonyResult CheckNeedActivation();
	TelephonyResult RunNetworkRegistrationCheck();
	TelephonyResult RunBillingPlanCheck();
};

class TelInitGuiActionDefault : public TelInitGuiActionBase {
public:
	__attribute__((noinline)) explicit TelInitGuiActionDefault(paf::Plugin *plugin);
	virtual ~TelInitGuiActionDefault();

	virtual void PinPukAuthProc();
	virtual void OperatorDependentProc();

private:
	bool CheckNeedApnSelect(TelObjectList<TelOperatorApnInfo> *outList);
	__attribute__((noinline)) TelephonyResult RunApnSelect(
		const TelObjectList<TelOperatorApnInfo> &apnList,
		TelObjectList<TelOperatorApnInfo> *outSelected);
};

/* ------------------------------------------------------------------
 * SMC State Machine (TelInitGuiStateMachineSm)
 * ------------------------------------------------------------------ */

class TelInitGuiStateMachineContext;

class TelInitGuiStateMachineState : public statemap::State {
public:
	TelInitGuiStateMachineState(const char *name, int stateId)
		: statemap::State(name, stateId)
	{
	}

	virtual void Entry(TelInitGuiStateMachineContext &context) { (void)context; }
	virtual void Exit(TelInitGuiStateMachineContext &context) { (void)context; }

	virtual void OperatorDependentProcNG(TelInitGuiStateMachineContext &context);
	virtual void OperatorDependentProcOK(TelInitGuiStateMachineContext &context);
	virtual void PinPukAuthProcNG(TelInitGuiStateMachineContext &context);
	virtual void PinPukAuthProcOK(TelInitGuiStateMachineContext &context);
	virtual void RetryPinPukAuth(TelInitGuiStateMachineContext &context);
	virtual void Run(TelInitGuiStateMachineContext &context);
	virtual void Default(TelInitGuiStateMachineContext &context);
};

namespace TelInitGuiStateMachineSm {

class InitState : public TelInitGuiStateMachineState {
public:
	__attribute__((noinline)) InitState(const char *name, int stateId)
		: TelInitGuiStateMachineState(name, stateId)
	{
	}

	virtual void Run(TelInitGuiStateMachineContext &context);
};

extern InitState Init;

} /* namespace TelInitGuiStateMachineSm */

class TelInitGuiStateMachineContext : public statemap::FSMContext {
public:
	explicit TelInitGuiStateMachineContext(TelInitGuiAction &owner)
		: statemap::FSMContext(TelInitGuiStateMachineSm::Init), m_owner(owner)
	{
	}
	virtual ~TelInitGuiStateMachineContext() {}

	virtual void enterStartState() { getState().Entry(*this); }

	TelInitGuiAction &getOwner() { return m_owner; }
	TelInitGuiStateMachineState &getState()
	{
		return *static_cast<TelInitGuiStateMachineState *>(m_state);
	}

	void OperatorDependentProcNG()
	{
		setTransition("OperatorDependentProcNG");
		getState().OperatorDependentProcNG(*this);
		setTransition(NULL);
	}
	void OperatorDependentProcOK()
	{
		setTransition("OperatorDependentProcOK");
		getState().OperatorDependentProcOK(*this);
		setTransition(NULL);
	}
	void PinPukAuthProcNG()
	{
		setTransition("PinPukAuthProcNG");
		getState().PinPukAuthProcNG(*this);
		setTransition(NULL);
	}
	void PinPukAuthProcOK()
	{
		setTransition("PinPukAuthProcOK");
		getState().PinPukAuthProcOK(*this);
		setTransition(NULL);
	}
	void RetryPinPukAuth()
	{
		setTransition("RetryPinPukAuth");
		getState().RetryPinPukAuth(*this);
		setTransition(NULL);
	}
	void Run()
	{
		setTransition("Run");
		getState().Run(*this);
		setTransition(NULL);
	}

private:
	TelInitGuiAction &m_owner;
};

/* ------------------------------------------------------------------
 * GUI Mediator
 * ------------------------------------------------------------------ */

class TelInitGuiMediator : public TelObserver, public TelMessageThread {
public:
	TelInitGuiMediator(paf::Plugin *plugin, TelInitGuiAction *action);
	virtual ~TelInitGuiMediator();

	TelephonyResult Initialize();
	TelephonyResult Start();
	TelephonyResult StopThread();
	TelephonyResult Terminate();

	virtual void OnNotify(const TelEventInfo &event);

protected:
	virtual void OnHandleEvent(const TelEventInfo &event);

private:
	void OnStart(const TelEventInfo &event);
	void OnStop(const TelEventInfo &event);
	void OnPinPukAuthProcFinished(const TelEventInfo &event);
	void OnOperatorDependentProcFinished(const TelEventInfo &event);

	TelInitGuiAction *m_action;
	TelInitGuiStateMachineContext m_fsm;
	paf::Plugin *m_plugin;
};

/* ------------------------------------------------------------------
 * PIN/PUK visualizer, Dialog callback, Page base, APN select GUI
 * ------------------------------------------------------------------ */

class TelInitPinInputGui : public telephony::gui::common::TelPinPukAuthVis {
public:
	explicit TelInitPinInputGui(paf::Plugin *plugin);
	virtual ~TelInitPinInputGui();

	virtual int ShowError(int error);
	virtual int GetDialogPriority();
};

class TelInitDialogHandler : public CommonGuiDialogHandler {
};

class TelInitDialogOpenHandler : public CommonGuiLayoutDialogOpenHandler {
};

class TelInitDialogCallbackObject
	: public TelInitDialogHandler,
	  public TelInitDialogOpenHandler,
	  public telephony::gui::common::TelObservableImpl<TelObservableInterface> {
public:
	TelInitDialogCallbackObject();
	virtual ~TelInitDialogCallbackObject();

	virtual void operator()(SceInt32 value, SceInt32 button);
	virtual void operator()(SceInt32 id);
};

class TelInitGuiPageBase {
public:
	struct PageEntry {
		uint32_t m_sceneId;
		TelInitGuiPageBase *m_page;
	};

	TelInitGuiPageBase() : m_scene(NULL) {}
	virtual ~TelInitGuiPageBase() {}

	static TelephonyResult Prepare(paf::Plugin *plugin);
	static TelephonyResult Terminate();
	paf::Plugin *GetPlugin();

	virtual paf::IDParam GetPageId() const = 0;
	virtual void OnInitEvent(int32_t type, paf::ui::Handler *self,
				 paf::ui::Event *event, void *userdata);
	virtual void OnInit(int32_t type, paf::ui::Handler *self,
			    paf::ui::Event *event, void *userdata);
	virtual void OnCancelEvent(int32_t type, paf::ui::Handler *self,
				   paf::ui::Event *event, void *userdata);
	virtual void OnActivateEvent(int32_t type, paf::ui::Handler *self,
				     paf::ui::Event *event, void *userdata);
	virtual void OnWidgetEvent(int32_t type, paf::ui::Handler *self,
				   paf::ui::Event *event, void *userdata);
	virtual void AddEventListener(paf::ui::Widget *parent, paf::IDParam id,
				      int32_t eventType, void *userdata);
	virtual void DeleteEventListener(paf::ui::Widget *parent, paf::IDParam id,
					 int32_t eventType);

	static void OnInitEventCallback(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *event, void *userdata);
	static void OnCancelEventCallback(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *event, void *userdata);
	static void OnWidgetEventCallback(int32_t type, paf::ui::Handler *self,
					  paf::ui::Event *event, void *userdata);

protected:
	paf::ui::Widget *m_scene;

private:
	static paf::Plugin *s_plugin;
	static paf::vector<PageEntry> s_pages;
};

class TelOperatorApnInfoEvent : public TelEventInfo {
public:
	TelOperatorApnInfoEvent(int eventId, int eventArg, int eventResult)
		: TelEventInfo(eventId, eventArg, eventResult)
	{
		SetCategory(20);
	}
	TelOperatorApnInfoEvent(const TelOperatorApnInfoEvent &other)
		: TelEventInfo(other), m_data(other.m_data)
	{
		SetCategory(20);
	}
	virtual ~TelOperatorApnInfoEvent() {}
	virtual paf::common::SharedPtr<TelObject> Clone() const
	{
		return paf::common::SharedPtr<TelObject>(
			new (telGetAllocator()) TelOperatorApnInfoEvent(*this));
	}
	virtual bool IsValid() const
	{
		return TelEventInfo::IsValid() && m_data.IsValid();
	}

	virtual void SetData(const TelOperatorApnInfo &data) { m_data = data; }
	virtual void GetData(TelOperatorApnInfo *outData) const
	{
		if (outData != NULL)
			*outData = m_data;
	}
	virtual const TelOperatorApnInfo &GetData() const { return m_data; }

private:
	TelOperatorApnInfo m_data;
};

class TelInitApnSelectObservable : public TelObservableInterface {
public:
	virtual ~TelInitApnSelectObservable() {}
	virtual TelephonyResult Open(const TelObjectList<TelOperatorApnInfo> &apnList) = 0;
	virtual void OnEnter() = 0;
	virtual void OnLeave() = 0;
	virtual paf::IDParam GetPageId() const = 0;
};

template <class T>
class TelInitGuiEventPage : public TelInitGuiPageBase {
public:
	typedef void (T::*EventFunc)(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				     void *userdata);

	struct EventHandler {
		uint32_t m_widgetId;
		int32_t m_eventType;
		EventFunc m_func;
		void *m_userdata;
	};

	virtual ~TelInitGuiEventPage() {}

	virtual void OnInitEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				 void *userdata)
	{
		paf::ui::Scene *scene = static_cast<paf::ui::Widget *>(self)->m_scene;

		self->AddEventCallback(paf::ui::Scene::CB_SCENE_ACTIVATE, OnInitEventCallback);
		self->AddEventCallback(paf::ui::Scene::CB_SCENE_ONCANCEL, OnCancelEventCallback);
		m_eventHandlers.clear();

		const EventHandler *table = GetEventTable();

		for (int32_t i = 0; table[i].m_func != NULL; ++i)
			AddEventHandler(scene, paf::IDParam(table[i].m_widgetId),
					table[i].m_eventType, table[i].m_func,
					table[i].m_userdata);
		OnInit(type, self, event, userdata);
	}

	virtual void OnWidgetEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *event,
				   void *userdata)
	{
		for (typename paf::vector<EventHandler>::iterator it = m_eventHandlers.begin();
		     it != m_eventHandlers.end(); ++it) {
			if (it->m_widgetId ==
				    static_cast<paf::ui::Widget *>(self)->m_name.GetIDHash() &&
			    it->m_eventType == type) {
				(GetEventTarget()->*it->m_func)(type, self, event, userdata);
				return;
			}
		}
	}

	virtual void AddEventHandler(paf::ui::Widget *parent, const paf::IDParam &id,
				     int32_t eventType, EventFunc func, void *userdata)
	{
		uint32_t widgetId = id.GetIDHash();

		for (typename paf::vector<EventHandler>::iterator it = m_eventHandlers.begin();
		     it != m_eventHandlers.end(); ++it) {
			if (it->m_widgetId == widgetId && it->m_eventType == eventType)
				return;
		}

		EventHandler handler = { widgetId, eventType, func, userdata };

		m_eventHandlers.push_back(handler);
		TelInitGuiPageBase::AddEventListener(parent, id, eventType, userdata);
	}

	virtual void DeleteEventHandler(paf::ui::Widget *parent, const paf::IDParam &id)
	{
		typename paf::vector<EventHandler>::iterator it = m_eventHandlers.begin();

		while (it != m_eventHandlers.end()) {
			if (it->m_widgetId == id.GetIDHash()) {
				TelInitGuiPageBase::DeleteEventListener(parent, id,
									it->m_eventType);
				it = m_eventHandlers.erase(it);
			} else {
				++it;
			}
		}
	}

	virtual void DeleteEventHandler(paf::ui::Widget *parent, const paf::IDParam &id,
					int32_t eventType)
	{
		for (typename paf::vector<EventHandler>::iterator it = m_eventHandlers.begin();
		     it != m_eventHandlers.end(); ++it) {
			if (it->m_widgetId == id.GetIDHash() && it->m_eventType == eventType) {
				m_eventHandlers.erase(it);
				break;
			}
		}
		TelInitGuiPageBase::DeleteEventListener(parent, id, eventType);
	}

	virtual const EventHandler *GetEventTable() = 0;
	virtual T *GetEventTarget() = 0;

protected:
	paf::vector<EventHandler> m_eventHandlers;
};

class TelInitApnSelectGui
	: public TelInitGuiEventPage<TelInitApnSelectGui>,
	  public telephony::gui::common::TelObservableImpl<TelInitApnSelectObservable>,
	  public CommonGuiDialogHandler {
public:
	TelInitApnSelectGui();
	virtual ~TelInitApnSelectGui();

	virtual TelephonyResult Open(const TelObjectList<TelOperatorApnInfo> &apnList);
	virtual void OnEnter();
	virtual void OnLeave();
	TelephonyResult Close()
	{
		TelephonyResult ret;

		if (m_dialogId >= 0) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			SceCommonGuiDialog_BC311DC0(m_dialogId);
			paf::thread::RMutex::main_thread_mutex.Unlock();
			m_dialogId = -1;
		}
		return ret;
	}

	virtual paf::IDParam GetPageId() const;
	virtual const EventHandler *GetEventTable();
	virtual TelInitApnSelectGui *GetEventTarget();
	virtual void operator()(SceInt32 value, SceInt32 button);

private:
	TelObjectList<TelOperatorApnInfo> m_apnList;
	int m_selectedIndex;
	int m_dialogId;
};

} /* namespace initial_check */
} /* namespace telephony */

#endif /* TEL_INIT_GUI_H */
