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

/* Helper model functions defined in host_select_model.cpp */
static bool hsIsUsbHostSelected()
{
	if (g_hsContext == NULL || imposeIsDolce() != 0)
		return false;
	return g_hsContext->m_hostType == HS_HOST_PC ||
	       g_hsContext->m_hostType == HS_HOST_PS3;
}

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
HostSelectStep *hsCreateDeleteListPage();
HostSelectStep *hsCreatePinInputPage(int mode);
HostSelectStep *hsCreateRegisterCompletePage();
HostSelectStep *hsCreateConfirmPage();
HostSelectStep *hsCreatePcGuidePage();
HostSelectStep *hsCreateWaitUsbPage();
HostSelectStep *hsCreateConnectGuidePage();
HostSelectStep *hsCreateBulletGuidePage();
HostSelectStep *hsCreateConnectBulletGuidePage();
HostSelectStep *hsCreateNasneUpdateGuidePage();
HostSelectStep *hsCreatePs3UpdateGuidePage();

/* Callback adapter forwarding Invoke(int) to a member function */
template <class T>
class HsMethodCallback : public HostSelectCallback {
public:
	typedef void (T::*Method)(int result);

	HsMethodCallback(T *target, Method method)
		: m_target(target), m_method(method)
	{
	}

	virtual void Invoke(int result)
	{
		if (m_target != NULL && m_method != NULL)
			(m_target->*m_method)(result);
	}

	T *m_target;
	Method m_method;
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
			const wchar_t *msg = hsGetString(paf::IDParam(0xB9650C36u));
			hsBusyDialogOpen(1, msg,
				new HsMethodCallback<HsInitStep>(this, &HsInitStep::OnDialogClosed));
			hsLaunchJob(new HsPrepareConnectionJob(
				new HsMethodCallback<HsInitStep>(this, &HsInitStep::OnPrepared)));
		} else if (hsIsConnectMode()) {
			Finish(0);
		} else {
			const wchar_t *msg = hsGetString(paf::IDParam(0x632B6733u));
			hsBusyDialogOpen(2, msg, NULL);
			hsLaunchJob(new HsDisconnectJob(
				new HsMethodCallback<HsInitStep>(this, &HsInitStep::OnDisconnected)));
		}
	}

	void OnPrepared(int result)
	{
		if (result >= 0) {
			hsLaunchJob(new HsPollConnectionJob(
				new HsMethodCallback<HsInitStep>(this, &HsInitStep::OnPolled)));
		} else {
			Finish(0);
		}
	}

	void OnPolled(int result)
	{
		if (result >= 0) {
			hsLoadConnectionFromSystem();
			Finish(3);
		} else {
			hsLaunchJob(new HsDisconnectJob(
				new HsMethodCallback<HsInitStep>(this, &HsInitStep::OnDisconnected)));
		}
	}

	void OnDisconnected(int result)
	{
		(void)result;
		hsBusyDialogClose(-2);
		Finish(0);
	}

	void OnDialogClosed(int result)
	{
		if (result == -1) {
			const wchar_t *msg = hsGetString(paf::IDParam(0x632B6733u));
			hsBusyDialogOpen(2, msg, NULL);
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
		const wchar_t *msg = hsGetString(paf::IDParam(0xB9650C36u));
		hsBusyDialogOpen(1, msg,
			new HsMethodCallback<HsConnectHostStep>(this, &HsConnectHostStep::OnCanceled));
		hsLaunchJob(new HsConnectHostJob(1,
			new HsMethodCallback<HsConnectHostStep>(this, &HsConnectHostStep::OnFinished)));
	}

	void OnFinished(int result)
	{
		if (result == -1) {
			hsBusyDialogClose(-2);
			Finish(2);
		} else if (result == HS_ERROR_UPDATE_REQUIRED_VITA) {
			hsBusyDialogClose(-2);
			hsErrorDialogOpen(result,
				new HsMethodCallback<HsConnectHostStep>(this, &HsConnectHostStep::OnErrorClosed));
		} else if (result >= 0) {
			hsBusyDialogClose(-2);
			Finish(3);
		} else {
			hsErrorDialogOpen(result,
				new HsMethodCallback<HsConnectHostStep>(this, &HsConnectHostStep::OnErrorClosed));
		}
	}

	void OnCanceled(int result)
	{
		if (result == -1) {
			const wchar_t *msg = hsGetString(paf::IDParam(0x632B6733u));
			hsBusyDialogOpen(2, msg, NULL);
			hsCancelActiveJob();
		}
	}

	void OnErrorClosed(int result)
	{
		if (result == HS_ERROR_NOT_CONNECTED && g_hsContext->m_hostType != HS_HOST_PS3)
			Finish(3);
		else
			Finish(2);
	}
};

/* 0x81027648 (vtable 0x810ca01c) */
class HsAssignConnectStep : public HostSelectStep {
public:
	virtual void Enter(HostSelectCallback *callback)
	{
		HostSelectStep::Enter(callback);
		const wchar_t *msg = hsGetString(paf::IDParam(0xB9650C36u));
		hsBusyDialogOpen(1, msg,
			new HsMethodCallback<HsAssignConnectStep>(this, &HsAssignConnectStep::OnDialogEvent));
		hsLaunchJob(new HsConnectHostJob(2,
			new HsMethodCallback<HsAssignConnectStep>(this, &HsAssignConnectStep::OnConnectDone)));
	}

	void OnDialogEvent(int result)
	{
		if (result == -1) {
			const wchar_t *msg = hsGetString(paf::IDParam(0x632B6733u));
			hsBusyDialogOpen(2, msg, NULL);
			hsLaunchJob(new HsCancelNetSessionJob(
				new HsMethodCallback<HsAssignConnectStep>(this, &HsAssignConnectStep::OnCanceled)));
		}
	}

	void OnCanceled(int result)
	{
		(void)result;
		hsBusyDialogClose(-2);
		Finish(2);
	}

	void OnConnectDone(int result)
	{
		if (result == -1) {
			hsBusyDialogClose(-2);
			Finish(2);
		} else if (result == HS_ERROR_FAILED && g_hsRegisteredList != NULL) {
			HostDeviceEntry *entry = g_hsRegisteredList->m_list.GetEntry(
				g_hsRegisteredList->m_list.m_selectedIndex);
			hsLaunchJob(new HsRegisterPs3Job(entry != NULL ? &entry->raw : NULL,
				new HsMethodCallback<HsAssignConnectStep>(this, &HsAssignConnectStep::OnPs3Registered)));
		} else if (result == HS_ERROR_UPDATE_REQUIRED_VITA) {
			hsBusyDialogClose(-2);
			hsErrorDialogOpen(result,
				new HsMethodCallback<HsAssignConnectStep>(this, &HsAssignConnectStep::OnErrorDone));
		} else if (result >= 0) {
			hsBusyDialogClose(-2);
			Finish(3);
		} else {
			hsErrorDialogOpen(result,
				new HsMethodCallback<HsAssignConnectStep>(this, &HsAssignConnectStep::OnErrorDone));
		}
	}

	void OnPs3Registered(int result)
	{
		if (result < 0) {
			hsErrorDialogOpen(result,
				new HsMethodCallback<HsAssignConnectStep>(this, &HsAssignConnectStep::OnErrorDone));
		} else if ((result & 0xF) == 1) {
			Finish(2);
		} else {
			hsErrorDialogOpen(HS_ERROR_UPDATE_REQUIRED_VITA,
				new HsMethodCallback<HsAssignConnectStep>(this, &HsAssignConnectStep::OnErrorDone));
		}
	}

	void OnErrorDone(int result)
	{
		Finish(result == HS_ERROR_AUTO_CONNECT_FAILED ? 4 : 2);
	}
};

/* 0x81024d90 (vtable 0x810c9dbc) */
class HsStopDiscoveryStep : public HostSelectStep {
public:
	virtual void Enter(HostSelectCallback *callback)
	{
		HostSelectStep::Enter(callback);
		hsLaunchJob(new HsAssignAndConnectJob(
			new HsMethodCallback<HsStopDiscoveryStep>(this, &HsStopDiscoveryStep::OnDone)));
	}

	void OnDone(int result)
	{
		if (hsIsHostConnectMode() || result < 0) {
			Finish(0);
		} else {
			const wchar_t *msg = hsGetString(paf::IDParam(0xB9650C36u));
			hsBusyDialogOpen(3, msg,
				new HsMethodCallback<HsStopDiscoveryStep>(this, &HsStopDiscoveryStep::OnCanceled));
			hsLaunchJob(new HsPollConnectionJob(
				new HsMethodCallback<HsStopDiscoveryStep>(this, &HsStopDiscoveryStep::OnConnected)));
		}
	}

	void OnConnected(int result)
	{
		(void)result;
		hsBusyDialogClose(-2);
		Finish(0);
	}

	void OnCanceled(int result)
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
	virtual void CreatePage() { m_step = hsCreatePs3UpdateGuidePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateNasneUpdateGuide : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateNasneUpdateGuidePage(); }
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
	virtual void CreatePage() { m_step = hsCreateConnectGuidePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateWaitUsb : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateWaitUsbPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStatePcGuide : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreatePcGuidePage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateConfirm : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateConfirmPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateConnectHost : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsConnectHostStep(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateCheckConnection : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsCompleteStep(); }
	virtual HostSelectState *Next(int *result);
};

class HsStatePinVerify : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreatePinInputPage(1); }
	virtual HostSelectState *Next(int *result);
};

class HsStatePinInput : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreatePinInputPage(0); }
	virtual HostSelectState *Next(int *result);
};

class HsStateStopDiscovery : public HostSelectState {
public:
	virtual void CreatePage() { m_step = new HsStopDiscoveryStep(); }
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
	virtual void CreatePage() { m_step = hsCreateDeleteListPage(); }
	virtual HostSelectState *Next(int *result);
};

class HsStateDeleteList : public HostSelectState {
public:
	virtual void CreatePage() { m_step = hsCreateDeleteListPage(); }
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
		return hsIsUsbHostSelected()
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
		return hsIsUsbHostSelected()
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
		return hsIsUsbHostSelected()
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
		return hsIsUsbHostSelected()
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
		if (hsIsUsbHostSelected()) {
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
		return hsIsUsbHostSelected()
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
		if (hsIsUsbHostSelected()) {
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
		return hsIsUsbHostSelected()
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
	hsCreateContext();
	if (hsIsConnectMode()) {
		hsCreateConnInfo();
		hsUpdateConnInfo();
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

void HostSelectStateMachine::OnStateFinished(int result)
{
	if (m_state->m_step != NULL) {
		delete m_state->m_step;
		m_state->m_step = NULL;
	}

	int nextCode = result;
	HostSelectState *next = m_state->Next(&nextCode);
	delete m_state;
	m_state = next;

	if (m_state == NULL && nextCode == -1 && hsIsConnectMode()) {
		m_result = nextCode;
		m_state = new HsStateCancelExit();
	}
	if (m_state == NULL) {
		if (nextCode == 1) {
			Finish();
			return;
		}
		m_result = nextCode;
		m_state = new HsStateDone();
	}

	HostSelectCallback *cb = new HsMethodCallback<HostSelectStateMachine>(
		this, &HostSelectStateMachine::OnStateFinished);
	m_state->CreatePage();
	m_state->m_step->Enter(cb);
}
