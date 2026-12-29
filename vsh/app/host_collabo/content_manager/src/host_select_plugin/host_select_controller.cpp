/*
 * host_select_controller.cpp: State machine, 24 states, step base, and
 * non-UI job steps for SceContentManager host_select_plugin.
 * Sony path:
 *   vsh/app/host_collabo/content_manager/src/host_select_plugin/
 * 3.650.011-TOOL: 0x8101ed4c..0x8101fc5c, 0x81020388..0x81020418,
 *                 0x810225a0..0x81022932, 0x81024d90..0x81024dfa,
 *                 0x81026ff0..0x81027d3a, 0x8109cd94..0x8109d25c
 */
#include "host_select_jobs.h"

#include <std/string.h>

extern "C" int imposeIsDolce(void);

static void hsLoadConnectionFromSystem()
{
	if (g_hsContext != NULL)
		g_hsContext->LoadCurrentConnection();
}

static void hsSetContextHost(int hostType)
{
	if (g_hsContext != NULL)
		g_hsContext->SetHostType(hostType);
}

/* Page factories implemented in host_select_pages.cpp */
HostSelectStep *hsCreateHostSelectMenuPage();
HostSelectStep *hsCreateConnectModeMenuPage();
HostSelectStep *hsCreateRegisteredListPage();
HostSelectStep *hsCreateUnregisteredListPage();
HostSelectStep *hsCreateRegisterCompletePage();
HostSelectStep *hsCreateConfirmPage();
HostSelectStep *hsCreatePcGuidePage();
HostSelectStep *hsCreateWaitUsbPage();
HostSelectStep *hsCreateBulletGuidePage();
HostSelectStep *hsCreateConnectBulletGuidePage();
HostSelectStep *hsCreateNasneUpdateGuidePage();
HostSelectStep *hsCreatePs3UpdateGuidePage();

/* Callback adapters forwarding virtual calls to member functions. */
template <class T>
class HsMethodCallback : public HostSelectCallback {
public:
	typedef void (T::*Method)(int result, int param);

	HsMethodCallback(T *target, Method method, int param = 0)
		: m_target(target), m_method(method), m_param(param)
	{
	}

	virtual void Invoke(int result)
	{
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(result, m_param);
	}

	T *m_target;
	Method m_method;
	int m_param;
};

template <class T>
class HsMethodCallbackJob : public HostSelectCallback {
public:
	typedef void (T::*Method)(int result, int param);

	HsMethodCallbackJob(T *target, Method method, int param = 0)
		: m_target(target), m_method(method), m_param(param)
	{
	}

	virtual void Invoke(int result)
	{
		if (m_target->m_result != 0x7FFFFFFF)
			m_target->Exit();
		else if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(result, m_param);
	}

	T *m_target;
	Method m_method;
	int m_param;
};

template <class T>
class HsMethodCallbackError : public HostSelectErrorCallback {
public:
	typedef void (T::*Method)(int result);

	HsMethodCallbackError(T *target, Method method, int param = 0)
		: m_target(target), m_method(method), m_param(param)
	{
	}

	virtual void Invoke()
	{
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(m_param);
	}

	T *m_target;
	Method m_method;
	int m_param;
};

/* ---- HostSelectStep base (0x81020388..0x81020406) ---- */

HostSelectStep::HostSelectStep()
	: m_callback(NULL), m_result(0x7FFFFFFF)
{
}

HostSelectStep::~HostSelectStep()
{
}

void HostSelectStep::Enter(HostSelectCallback *callback)
{
	m_callback = callback;
}

void HostSelectStep::Exit()
{
	if (hsHasActiveJob()) {
		hsCancelActiveJob();
		return;
	}
	hsCloseStepUi();
	HostSelectCallback *cb = m_callback;
	if (cb != NULL) {
		int result = m_result;
		m_callback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

void HostSelectStep::Cancel()
{
	m_result = -2;
	Exit();
}

/* ---- Lightweight non-UI job steps ---- */

/* 0x810225a0..0x81022932 (vtable 0x810c9b44) */
class HsInitStep : public HostSelectStep {
public:
	virtual void Enter(HostSelectCallback *callback)
	{
		HostSelectStep::Enter(callback);
		if (hsIsDefaultMode()) {
			hsBusyDialogOpen(1, hsGetString(paf::IDParam(0xB9650C36u)),
				new HsMethodCallback<HsInitStep>(this, &HsInitStep::OnDialogClosed));
			HostSelectCallback *cb = new HsMethodCallbackJob<HsInitStep>(
				this, &HsInitStep::OnPrepared);
			hsLaunchJob(new HsPrepareConnectionJob(cb));
		} else if (hsIsConnectMode()) {
			Finish(0);
		} else {
			hsBusyDialogOpen(2, hsGetString(paf::IDParam(0x632B6733u)), NULL);
			HostSelectCallback *cb = new HsMethodCallbackJob<HsInitStep>(
				this, &HsInitStep::OnDisconnected);
			hsLaunchJob(new HsDisconnectJob(cb));
		}
	}

	void OnPrepared(int result, int param)
	{
		if (result >= 0) {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsInitStep>(
				this, &HsInitStep::OnPolled);
			hsLaunchJob(new HsPollConnectionJob(cb));
		} else {
			Finish(0);
		}
	}

	void OnPolled(int result, int param)
	{
		if (result >= 0) {
			g_hsContext->LoadCurrentConnection();
			Finish(3);
		} else {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsInitStep>(
				this, &HsInitStep::OnDisconnected);
			hsLaunchJob(new HsDisconnectJob(cb));
		}
	}

	void OnDisconnected(int result, int param)
	{
		hsBusyDialogClose(-2);
		Finish(0);
	}

	void OnDialogClosed(int result, int param)
	{
		if (result == -1) {
			hsBusyDialogOpen(2, hsGetString(paf::IDParam(0x632B6733u)), NULL);
			hsCancelActiveJob();
		}
	}
};

/* 0x81026ff0 (vtable 0x810c9fc4) */
class HsConnectHostStep : public HostSelectStep {
public:
	virtual void Enter(HostSelectCallback *callback)
	{
		HostSelectStep::Enter(callback);
		hsBusyDialogOpen(1, hsGetString(paf::IDParam(0xB9650C36u)),
			new HsMethodCallback<HsConnectHostStep>(this, &HsConnectHostStep::OnCanceled));
		HostSelectCallback *cb = new HsMethodCallbackJob<HsConnectHostStep>(
			this, &HsConnectHostStep::OnFinished);
		hsLaunchJob(new HsConnectHostJob(1, cb));
	}

	void OnFinished(int result, int param)
	{
		if (result == -1) {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsConnectHostStep>(
				this, &HsConnectHostStep::OnDisconnected, result);
			hsLaunchJob(new HsDisconnectJob(cb));
		} else if (result < 0) {
			hsErrorDialogOpen(result,
				new HsMethodCallbackError<HsConnectHostStep>(
					this, &HsConnectHostStep::OnErrorClosed, result));
		} else {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsConnectHostStep>(
				this, &HsConnectHostStep::OnPollComplete);
			hsLaunchJob(new HsPollConnectionJob(cb));
		}
	}

	void OnPollComplete(int result, int param)
	{
		if (result == HS_ERROR_CONNECT_USB) {
			hsErrorDialogOpen(result,
				new HsMethodCallbackError<HsConnectHostStep>(
					this, &HsConnectHostStep::OnUpdateErrorClosed));
			HostSelectCallback *cb = new HsMethodCallbackJob<HsConnectHostStep>(
				this, &HsConnectHostStep::OnRetryJobDone);
			hsLaunchJob(new HsRetryConnectionJob(cb));
		} else if (result < 0) {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsConnectHostStep>(
				this, &HsConnectHostStep::OnDisconnected, result);
			hsLaunchJob(new HsDisconnectJob(cb));
		} else {
			hsBusyDialogClose(-2);
			Finish(0);
		}
	}

	void OnUpdateErrorClosed(int result)
	{
		(void)result;
		hsBusyDialogOpen(2, hsGetString(paf::IDParam(0x632B6733u)), NULL);
		hsCancelActiveJob();
	}

	void OnRetryJobDone(int result, int param)
	{
		hsErrorDialogClose(-2);
		if (result >= 0) {
			Finish(0);
		} else {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsConnectHostStep>(
				this, &HsConnectHostStep::OnDisconnected, result);
			hsLaunchJob(new HsDisconnectJob(cb));
		}
	}

	void OnDisconnected(int result, int param)
	{
		if (param == -1) {
			hsBusyDialogClose(-2);
			Finish(2);
		} else {
			hsErrorDialogOpen(param,
				new HsMethodCallbackError<HsConnectHostStep>(
					this, &HsConnectHostStep::OnErrorClosed, param));
		}
	}

	void OnCanceled(int result, int param)
	{
		if (result == -1) {
			hsBusyDialogOpen(2, hsGetString(paf::IDParam(0x632B6733u)), NULL);
			hsCancelActiveJob();
		}
	}

	void OnErrorClosed(int result)
	{
		if (result == HS_ERROR_NOT_CONNECTED) {
			if (g_hsContext->m_hostType == HS_HOST_PS3)
				result = 2;
			else
				result = 3;
		} else {
			result = 2;
		}
		Finish(result);
	}
};

/* 0x81027648 (vtable 0x810ca01c) */
class HsAssignConnectStep : public HostSelectStep {
public:
	virtual void Enter(HostSelectCallback *callback)
	{
		HostSelectStep::Enter(callback);
		hsBusyDialogOpen(1, hsGetString(paf::IDParam(0xB9650C36u)),
			new HsMethodCallback<HsAssignConnectStep>(this, &HsAssignConnectStep::OnDialogEvent));
		HostSelectCallback *cb = new HsMethodCallbackJob<HsAssignConnectStep>(
			this, &HsAssignConnectStep::OnConnectDone);
		hsLaunchJob(new HsConnectHostJob(2, cb));
	}

	void OnConnectDone(int result, int param)
	{
		if (result == -1) {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsAssignConnectStep>(
				this, &HsAssignConnectStep::OnDisconnected, result);
			hsLaunchJob(new HsDisconnectJob(cb));
		} else if (result < 0) {
			hsErrorDialogOpen(result,
				new HsMethodCallbackError<HsAssignConnectStep>(
					this, &HsAssignConnectStep::OnErrorDone, result));
		} else {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsAssignConnectStep>(
				this, &HsAssignConnectStep::OnPollComplete);
			hsLaunchJob(new HsPollConnectionJob(cb));
		}
	}

	void OnPollComplete(int result, int param)
	{
		if (result >= 0) {
			hsBusyDialogClose(-2);
			Finish(0);
		} else {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsAssignConnectStep>(
				this, &HsAssignConnectStep::OnDisconnected, result);
			hsLaunchJob(new HsDisconnectJob(cb));
		}
	}

	void LoadPlugin();

	void OnDisconnected(int result, int param)
	{
		if (param == -1) {
			hsBusyDialogClose(-2);
			Finish(2);
		} else if (param == HS_ERROR_FAILED) {
			HostDeviceEntry *entry = g_hsRegisteredList->m_list.GetEntry(
				g_hsRegisteredList->m_list.m_selectedIndex);
			HostSelectCallback *cb = new HsMethodCallbackJob<HsAssignConnectStep>(
				this, &HsAssignConnectStep::OnRegisterHostDone);
			hsLaunchJob(new HsRegisterHostJob(entry, cb));
		} else if (param == HS_ERROR_UPDATE_REQUIRED_VITA) {
			hsBusyDialogClose(-2);
			LoadPlugin();
		} else {
			hsErrorDialogOpen(param,
				new HsMethodCallbackError<HsAssignConnectStep>(
					this, &HsAssignConnectStep::OnErrorDone, param));
		}
	}

	void OnRegisterHostDone(int result, int param)
	{
		if (result == -1) {
			HostSelectCallback *cb = new HsMethodCallbackJob<HsAssignConnectStep>(
				this, &HsAssignConnectStep::OnCanceled);
			hsLaunchJob(new HsStopRegisterJob(cb));
		} else if (result == HS_ERROR_UPDATE_REQUIRED_VITA) {
			hsBusyDialogClose(-2);
			LoadPlugin();
		} else if (result < 0) {
			hsErrorDialogOpen(result,
				new HsMethodCallbackError<HsAssignConnectStep>(
					this, &HsAssignConnectStep::OnErrorDone, result));
		} else {
			hsBusyDialogClose(-2);
			Finish(3);
		}
	}

	void OnPluginLoaded(int result, int param)
	{
		if (result < 0) {
			hsErrorDialogOpen(result,
				new HsMethodCallbackError<HsAssignConnectStep>(
					this, &HsAssignConnectStep::OnErrorDone, result));
		} else if ((result & 0xF) == 1) {
			Finish(2);
		} else {
			hsErrorDialogOpen(HS_ERROR_UPDATE_REQUIRED_VITA,
				new HsMethodCallbackError<HsAssignConnectStep>(
					this, &HsAssignConnectStep::OnErrorDone,
					HS_ERROR_UPDATE_REQUIRED_VITA));
		}
	}

	void OnCanceled(int result, int param)
	{
		hsBusyDialogClose(-2);
		Finish(2);
	}

	void OnErrorDone(int result)
	{
		Finish(result == HS_ERROR_AUTO_CONNECT_FAILED ? 4 : 2);
	}

	void OnDialogEvent(int result, int param)
	{
		if (result == -1) {
			hsBusyDialogOpen(2, hsGetString(paf::IDParam(0x632B6733u)), NULL);
			hsCancelActiveJob();
		}
	}
};

void HsAssignConnectStep::LoadPlugin()
{
	HostSelectCallback *cb = new HsMethodCallbackJob<HsAssignConnectStep>(
		this, &HsAssignConnectStep::OnPluginLoaded);
	hsLoadPluginAsync(cb, new HsSysupchkSetupCallback(), NULL);
}

/* 0x81024d90 (vtable 0x810c9dbc) */
class HsStopDiscoveryStep : public HostSelectStep {
public:
	virtual void Enter(HostSelectCallback *callback)
	{
		HostSelectStep::Enter(callback);
		HostSelectCallback *cb = new HsMethodCallbackJob<HsStopDiscoveryStep>(
			this, &HsStopDiscoveryStep::OnDone);
		hsLaunchJob(new HsAssignAndConnectJob(cb));
	}

	void OnDone(int result, int param)
	{
		if (hsIsHostConnectMode() || result < 0) {
			Finish(0);
		} else {
			hsBusyDialogOpen(3, hsGetString(paf::IDParam(0xB9650C36u)),
				new HsMethodCallback<HsStopDiscoveryStep>(
					this, &HsStopDiscoveryStep::OnCanceled));
			HostSelectCallback *cb = new HsMethodCallbackJob<HsStopDiscoveryStep>(
				this, &HsStopDiscoveryStep::OnConnected);
			hsLaunchJob(new HsPollConnectionJob(cb));
		}
	}

	void OnConnected(int result, int param)
	{
		hsBusyDialogClose(-2);
		Finish(0);
	}

	void OnCanceled(int result, int param)
	{
		if (result == -1)
			hsCancelActiveJob();
	}
};

/* 0x81027d24 (vtable 0x810ca074) */
class HsCompleteStep : public HostSelectStep {
public:
	virtual void Enter(HostSelectCallback *callback)
	{
		HostSelectStep::Enter(callback);
		Finish(1);
	}

	virtual void Cancel()
	{
	}
};

/* ---- Forward declarations of the 24 states (0x810c94e8..0x810c9710) ---- */

class HsStateInit;
class HsStateConnectModeMenu;
class HsStateHostSelectMenu;
class HsStateRegisteredList;
class HsStateDeleteList;
class HsStateUnregisteredList;
class HsStateDeleteConfirm;
class HsStatePinInput;
class HsStateRegisterComplete;
class HsStateConnectHost;
class HsStateAssignConnect;
class HsStateStopDiscovery;
class HsStatePcGuide;
class HsStateWaitUsb;
class HsStatePs3UpdateGuide;
class HsStateNasneUpdateGuide;
class HsStateConnectGuide;
class HsStateBulletGuide;
class HsStateConnectBulletGuide;
class HsStateConfirm;
class HsStatePinVerify;
class HsStateCheckConnection;
class HsStateCancelExit;
class HsStateDone;

/* ---- Concrete state classes ---- */

class HsStateDone : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsCompleteStep(); }
	virtual HostSelectState *Next(int *result) { (void)result; return NULL; }
};

class HsStateCancelExit : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsStopDiscoveryStep(); }
	virtual HostSelectState *Next(int *result)
	{
		return (*result == 0) ? static_cast<HostSelectState *>(new HsStateDone()) : NULL;
	}
};

class HsStatePs3UpdateGuide : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateNasneUpdateGuidePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateNasneUpdateGuide : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreatePs3UpdateGuidePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateConnectBulletGuide : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateConnectBulletGuidePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateBulletGuide : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateBulletGuidePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateConnectGuide : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new CmaUrlPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateWaitUsb : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreatePcGuidePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStatePcGuide : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateConfirmPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateConfirm : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateWaitUsbPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateConnectHost : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsConnectHostStep(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateCheckConnection : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsConnectHostStep(); }
	virtual HostSelectState *Next(int *result);
};

class HsStatePinVerify : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsPinInputPage(1); }
	virtual HostSelectState *Next(int *result);
};

class HsStatePinInput : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsPinInputPage(0); }
	virtual HostSelectState *Next(int *result);
};

class HsStateStopDiscovery : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsConnectGuidePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateRegisterComplete : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateRegisterCompletePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateAssignConnect : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsAssignConnectStep(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateUnregisteredList : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateUnregisteredListPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateDeleteConfirm : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsDeleteListPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateDeleteList : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsDeleteListPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateRegisteredList : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateRegisteredListPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateHostSelectMenu : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateHostSelectMenuPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateConnectModeMenu : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateConnectModeMenuPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateInit : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsInitStep(); }
	virtual HostSelectState *Next(int *result);
};

/* ---- State transition implementations (0x8101efba..0x8101fc5c) ---- */

/* 0x8101efba */
HostSelectState *HsStateInit::Next(int *result)
{
	if (*result == 0) {
		hsSetTransitionAnim(1);
		return new HsStateHostSelectMenu();
	}
	if (*result == 3)
		return new HsStateDone();
	return NULL;
}

/* 0x8101f00e */
HostSelectState *HsStateHostSelectMenu::Next(int *result)
{
	switch (*result) {
	case 0: return new HsStateConnectModeMenu();
	case 3: return new HsStateConnectHost();
	case 4:
		hsCreateRegisteredList();
		g_hsRegisteredList->Refresh();
		if (g_hsRegisteredList->m_list.GetCount() != 0)
			return new HsStateRegisteredList();
		hsCreateUnregisteredList();
		return new HsStateUnregisteredList();
	case 5: return new HsStateDone();
	default: return NULL;
	}
}

/* 0x8101f0e8 */
HostSelectState *HsStateConnectModeMenu::Next(int *result)
{
	if (*result == 0) {
		hsCreateRegisteredList();
		g_hsRegisteredList->Refresh();
		if (g_hsRegisteredList->m_list.GetCount() != 0)
			return new HsStateRegisteredList();
		hsCreateUnregisteredList();
		return new HsStateUnregisteredList();
	}
	if (*result == 3)
		return new HsStateConnectHost();
	if (*result == 2)
		return new HsStateHostSelectMenu();
	return NULL;
}

/* 0x8101f1a0 */
HostSelectState *HsStateRegisteredList::Next(int *result)
{
	switch (*result) {
	case 0: return new HsStateAssignConnect();
	case 2:
		hsDestroyRegisteredList();
		return hsIsUsbHostSelected(g_hsContext)
			? static_cast<HostSelectState *>(new HsStateConnectModeMenu())
			: static_cast<HostSelectState *>(new HsStateHostSelectMenu());
	case 3:
		hsCreateUnregisteredList();
		return new HsStateUnregisteredList();
	case 4:
		hsCreateDeleteList();
		return new HsStateDeleteList();
	default:
		return NULL;
	}
}

/* 0x8101f274 */
HostSelectState *HsStateDeleteList::Next(int *result)
{
	if (*result == 0 || *result == 2) {
		hsDestroyDeleteList();
		return new HsStateRegisteredList();
	}
	return NULL;
}

/* 0x8101f2a6 */
HostSelectState *HsStateUnregisteredList::Next(int *result)
{
	if (*result == 0) {
		HostDeviceEntry *entry = g_hsUnregisteredList->m_list.GetEntry(
			g_hsUnregisteredList->m_list.m_selectedIndex);
		hsCreateSelectedDevice(entry);
		return new HsStatePinInput();
	}
	switch (*result) {
	case 2:
		hsDestroyUnregisteredList();
		if (g_hsRegisteredList != NULL && g_hsRegisteredList->m_list.GetCount() != 0)
			return new HsStateRegisteredList();
		hsDestroyRegisteredList();
		return hsIsUsbHostSelected(g_hsContext)
			? static_cast<HostSelectState *>(new HsStateConnectModeMenu())
			: static_cast<HostSelectState *>(new HsStateHostSelectMenu());
	case 3:
		if (g_hsContext != NULL && g_hsContext->m_hostType == HS_HOST_NASNE)
			return new HsStateNasneUpdateGuide();
		if (g_hsContext != NULL && g_hsContext->m_hostType == HS_HOST_PS3)
			return new HsStatePs3UpdateGuide();
		return new HsStatePcGuide();
	case 4:
		hsDestroyUnregisteredList();
		return new HsStateRegisterComplete();
	case 5:
		hsCreateDeleteList();
		return new HsStateDeleteConfirm();
	case 6:
		hsDestroyUnregisteredList();
		hsDestroyRegisteredList();
		return hsIsUsbHostSelected(g_hsContext)
			? static_cast<HostSelectState *>(new HsStateConnectModeMenu())
			: static_cast<HostSelectState *>(new HsStateHostSelectMenu());
	default:
		return NULL;
	}
}

/* 0x8101f4a8 */
HostSelectState *HsStateDeleteConfirm::Next(int *result)
{
	if (*result == 0 || *result == 2) {
		hsDestroyDeleteList();
		if (g_hsRegisteredList != NULL)
			g_hsRegisteredList->Refresh();
		return new HsStateUnregisteredList();
	}
	return NULL;
}

/* 0x8101f4e8 */
HostSelectState *HsStatePinInput::Next(int *result)
{
	if (*result == 0) {
		hsDestroySelectedDevice();
		return new HsStateRegisterComplete();
	}
	if (*result == 2) {
		hsDestroySelectedDevice();
		return new HsStateUnregisteredList();
	}
	if (*result == 3) {
		hsDestroySelectedDevice();
		hsDestroyUnregisteredList();
		hsDestroyRegisteredList();
		return hsIsUsbHostSelected(g_hsContext)
			? static_cast<HostSelectState *>(new HsStateConnectModeMenu())
			: static_cast<HostSelectState *>(new HsStateHostSelectMenu());
	}
	return NULL;
}

/* 0x8101f5a4 */
HostSelectState *HsStateRegisterComplete::Next(int *result)
{
	return (*result == 0) ? new HsStateAssignConnect() : NULL;
}

/* 0x8101f5ce */
HostSelectState *HsStateAssignConnect::Next(int *result)
{
	if (*result == 0) {
		hsDestroyRegisteredList();
		return new HsStateDone();
	}
	if (*result == 2) {
		hsSetTransitionAnim(1);
		return new HsStateRegisteredList();
	}
	if (*result == 3) {
		HostDeviceEntry *entry = g_hsRegisteredList->m_list.GetEntry(
			g_hsRegisteredList->m_list.m_selectedIndex);
		hsCreateSelectedDevice(entry);
		hsSetTransitionAnim(1);
		return new HsStatePinVerify();
	}
	if (*result == 4) {
		hsDestroyRegisteredList();
		if (hsIsUsbHostSelected(g_hsContext)) {
			hsSetTransitionAnim(1);
			return new HsStateConnectModeMenu();
		}
		hsSetTransitionAnim(hsIsConnectMode() ? 1 : 5);
		return new HsStateHostSelectMenu();
	}
	return NULL;
}

/* 0x8101f6dc */
HostSelectState *HsStatePinVerify::Next(int *result)
{
	if (*result == 0) {
		hsDestroySelectedDevice();
		return new HsStateAssignConnect();
	}
	if (*result == 2) {
		hsDestroySelectedDevice();
		return new HsStateRegisteredList();
	}
	if (*result == 3) {
		hsDestroySelectedDevice();
		hsDestroyRegisteredList();
		return hsIsUsbHostSelected(g_hsContext)
			? static_cast<HostSelectState *>(new HsStateConnectModeMenu())
			: static_cast<HostSelectState *>(new HsStateHostSelectMenu());
	}
	return NULL;
}

/* 0x8101f790 */
HostSelectState *HsStateConnectHost::Next(int *result)
{
	if (*result == 0)
		return new HsStateDone();
	if (*result == 3) {
		hsSetTransitionAnim(1);
		return new HsStatePcGuide();
	}
	if (*result == 2) {
		if (hsIsUsbHostSelected(g_hsContext)) {
			hsSetTransitionAnim(1);
			return new HsStateConnectModeMenu();
		}
		hsSetTransitionAnim(hsIsConnectMode() ? 1 : 5);
		return new HsStateHostSelectMenu();
	}
	return NULL;
}

/* 0x8101f856 */
HostSelectState *HsStatePcGuide::Next(int *result)
{
	if (*result == 0) {
		if (g_hsContext != NULL && g_hsContext->m_connectionType == 2)
			return new HsStateBulletGuide();
		return new HsStateConnectBulletGuide();
	}
	if (*result == 3)
		return imposeIsDolce()
			? static_cast<HostSelectState *>(new HsStateConnectGuide())
			: static_cast<HostSelectState *>(new HsStateWaitUsb());
	if (*result == 2) {
		if (g_hsContext != NULL && g_hsContext->m_connectionType == 2)
			return new HsStateUnregisteredList();
		return hsIsUsbHostSelected(g_hsContext)
			? static_cast<HostSelectState *>(new HsStateConnectModeMenu())
			: static_cast<HostSelectState *>(new HsStateHostSelectMenu());
	}
	return NULL;
}

/* 0x8101f978 */
HostSelectState *HsStateWaitUsb::Next(int *result)
{
	if (*result == 0) {
		if (g_hsContext != NULL && g_hsContext->m_connectionType == 2)
			return new HsStateConfirm();
		return new HsStateStopDiscovery();
	}
	if (*result == 2)
		return new HsStatePcGuide();
	return NULL;
}

/* 0x8101f9f8 */
HostSelectState *HsStateConnectGuide::Next(int *result)
{
	if (*result == 0)
		return new HsStateBulletGuide();
	if (*result == 2)
		return new HsStatePcGuide();
	return NULL;
}

/* 0x8101fa46 */
HostSelectState *HsStateConfirm::Next(int *result)
{
	if (*result == 0)
		return new HsStateBulletGuide();
	if (*result == 2)
		return new HsStateWaitUsb();
	return NULL;
}

/* 0x8101fa94 */
HostSelectState *HsStateBulletGuide::Next(int *result)
{
	if (*result == 0)
		return new HsStateUnregisteredList();
	if (*result == 2)
		return new HsStatePcGuide();
	return NULL;
}

/* 0x8101fae2 */
HostSelectState *HsStateStopDiscovery::Next(int *result)
{
	if (*result == 0)
		return new HsStateCheckConnection();
	if (*result == 2)
		return new HsStateWaitUsb();
	return NULL;
}

/* 0x8101fb30 */
HostSelectState *HsStateConnectBulletGuide::Next(int *result)
{
	if (*result == 0)
		return new HsStateCheckConnection();
	if (*result == 2)
		return new HsStatePcGuide();
	return NULL;
}

/* 0x8101fb7e */
HostSelectState *HsStateCheckConnection::Next(int *result)
{
	if (*result == 0)
		return new HsStateDone();
	if (*result == 2 || *result == 3) {
		hsSetTransitionAnim(1);
		return new HsStateConnectBulletGuide();
	}
	return NULL;
}

/* 0x8101fc04 */
HostSelectState *HsStatePs3UpdateGuide::Next(int *result)
{
	return (*result == 0 || *result == 2) ? new HsStateUnregisteredList() : NULL;
}

/* 0x8101fc32 */
HostSelectState *HsStateNasneUpdateGuide::Next(int *result)
{
	return (*result == 0) ? new HsStateDone() : NULL;
}

/* ---- HostSelectStateMachine (0x8101ed4c..0x8101efa8) ---- */

HostSelectStateMachine::HostSelectStateMachine()
	: m_callback(NULL), m_state(NULL), m_result(0)
{
	hsUiInit();
}

HostSelectStateMachine::~HostSelectStateMachine()
{
	hsPageCloseAll();
	hsUiTerm();
}

void HostSelectStateMachine::Start(HostSelectCallback *callback)
{
	m_callback = callback;
	hsInitHostSelect();
	hsCreateContext();
	if (hsIsConnectMode()) {
		hsCreateConnInfo();
		g_hsConnInfo->Update();
	}

	m_state = new HsStateInit();
	HostSelectCallback *cb = new HsMethodCallback<HostSelectStateMachine>(
		this, &HostSelectStateMachine::OnStateFinished);
	m_state->CreatePage();
	m_state->m_step->Enter(cb);
}

void HostSelectStateMachine::Cancel()
{
	if (m_state != NULL && m_state->m_step != NULL)
		m_state->m_step->Cancel();
}

void HostSelectStateMachine::Finish()
{
	if (m_result == 0) {
		switch (g_hsContext->m_connectionType) {
		case 0: m_result = 2; break;
		case 1: m_result = 0; break;
		case 2: m_result = 1; break;
		default: m_result = -3; break;
		}
	}
	if (hsIsConnectMode())
		hsDestroyConnInfo();
	hsDestroyContext();
	hsCleanupSingletons();

	HostSelectCallback *cb = m_callback;
	if (cb != NULL) {
		int finalResult = m_result;
		m_callback = NULL;
		cb->Invoke(finalResult);
		delete cb;
	}
}

void HostSelectStateMachine::OnStateFinished(int result, int param)
{
	(void)param;
	HostSelectState *state = m_state;
	if (state->m_step != NULL) {
		delete state->m_step;
		state->m_step = NULL;
	}
	HostSelectState *next = state->Next(&result);
	delete m_state;
	m_state = next;
	if (m_state == NULL) {
		if (result == -1 && hsIsConnectMode()) {
			m_result = result;
			next = new HsStateCancelExit();
			m_state = next;
		}
	}
	if (m_state == NULL) {
		if (result == 1) {
			Finish();
			return;
		}
		m_result = result;
		next = new HsStateDone();
		m_state = next;
	}
	HostSelectCallback *cb = new HsMethodCallback<HostSelectStateMachine>(
		this, &HostSelectStateMachine::OnStateFinished);
	next->CreatePage();
	next->m_step->Enter(cb);
}
