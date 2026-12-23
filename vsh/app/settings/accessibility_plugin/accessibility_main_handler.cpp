/*
 * SceSettings AccessibilityMainHandler, CloseAppJob, and AccessibilityOverlayWatcher.
 * Covers 0x810155fc..0x8101601c (CEX).
 */
#include <kernel/processmgr.h>
#include <appmgr.h>
#include <power.h>
#include <shell_svc/shell_util.h>
#include <framework.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "accessibility_plugin.h"

using namespace paf;

extern "C" {
int _sceAppMgrGetAppState(SceAppMgrAppState *state, SceSize size, SceUInt32 version);
int sceAppMgrDestroyOtherApp(void);
int scePowerCancelRequest(void);
}

#define SETTINGS_ERROR_DEFER_TOGGLE		((SceInt32)0x8010084C)
#define RCO_ID_MSG_WAIT				0x632B6733u
#define RCO_ID_MSG_CLOSE_ALL_APPS_CONFIRM	0xD9C87BDDu

namespace {

static const char *s_pendingToggleElement = NULL;
static int s_pendingToggleValue = 0;
static SceInt32 s_closeAppsWaitDialogId = -1;

static map<string, AccessibilityOverlayWatcher::OverlayCallback> s_overlayCallbacks;
static bool s_lastSystemUiOverlaid = false;

void onShellUtilCloseAppEvent(int result, int eventType, int param, void *arg)
{
	(void)param;
	if (eventType == 1) {
		CloseAppJob *job = (CloseAppJob *)arg;
		job->m_shellEventResult = result;
		job->m_cond->NotifyAll();
	}
}

void onOverlayStateChanged(bool overlaid)
{
	const char *pageId = SceSystemSettingsCore_0277BC7A();
	string key(pageId);
	map<string, AccessibilityOverlayWatcher::OverlayCallback>::iterator it =
		s_overlayCallbacks.find(key);
	if (it != s_overlayCallbacks.end()) {
		AccessibilityOverlayWatcher::OverlayCallback cb = s_overlayCallbacks[key];
		if (cb != NULL)
			cb(overlaid);
	}
}

void onOverlayPollTimer(int32_t eventId, ui::Handler *handler, ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	(void)userData;
	SceAppMgrAppState state;
	sce_paf_memset(&state, 0, sizeof(state));
	if (_sceAppMgrGetAppState(&state, sizeof(state), 0x03650000u) == 0) {
		bool overlaid = (state.isSystemUiOverlaid == 1);
		if (s_lastSystemUiOverlaid != overlaid) {
			s_lastSystemUiOverlaid = overlaid;
			onOverlayStateChanged(overlaid);
		}
	}
}

void onMainOverlayChanged(bool overlaid)
{
	if (!overlaid)
		UIManager::reloadElement("invert_color", true);
}

void onCloseAppJobComplete(SceInt32 result)
{
	if (result != 0) {
		UIManager::reloadElement(s_pendingToggleElement, true);
	} else {
		const char *regKey = NULL;
		if (sce_paf_strcmp(s_pendingToggleElement, "large_text") == 0)
			regKey = "/CONFIG/ACCESSIBILITY/large_text";
		else if (sce_paf_strcmp(s_pendingToggleElement, "bold_text") == 0)
			regKey = "/CONFIG/ACCESSIBILITY/bold_text";
		else if (sce_paf_strcmp(s_pendingToggleElement, "high_contrast") == 0)
			regKey = "/CONFIG/ACCESSIBILITY/contrast";

		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		accessor->setInt(regKey, s_pendingToggleValue);
		Framework::Instance();
		ScePafToplevel_072EE507();
		UIManager::reloadPage2(false);
	}
	SceCommonGuiDialog_BC311DC0(s_closeAppsWaitDialogId);
}

void onCloseAppsConfirmResult(SceInt32 button)
{
	if (button != 4) {
		UIManager::reloadElement(s_pendingToggleElement, true);
		return;
	}

	CommonGuiLayoutDialogParam dlgParam;
	Plugin *plugin = Plugin::Find("accessibility_plugin");
	dlgParam.resourcePlugin = plugin;
	dlgParam.text = plugin->GetString(IDParam("", RCO_ID_MSG_WAIT));
	dlgParam.layout = SceCommonGuiDialog_2A68B4A4;
	s_closeAppsWaitDialogId = SceCommonGuiDialog_CCFCD9A6(&dlgParam);

	common::SharedPtr<job::JobItem> item(new CloseAppJob(onCloseAppJobComplete));
	if (item.get() != NULL)
		job::JobQueue::default_queue->Enqueue(item);
}

class CloseAppDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(dialogId);
		onCloseAppsConfirmResult(button);
	}
};

} /* namespace */

CloseAppJob::CloseAppJob(CompleteCallback cb)
	: job::JobItem("SceSettingsCloseAppJob", NULL),
	  m_callback(cb),
	  m_shellEventResult(0)
{
	_Z9lockInputPi(SceSystemSettingsCore_5666E5C5());
	m_mutex = new thread::Mutex("SceSettingsCloseAppShellUtilWait", 0);
	m_cond = new thread::Cond(*m_mutex, "SceSettingsCloseAppShellUtilWait", 0);
}

CloseAppJob::~CloseAppJob()
{
}

int CloseAppJob::Run()
{
	sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
	m_mutex->Lock();
	sceShellUtilRegisterEventHandler(onShellUtilCloseAppEvent, this);
	sceShellUtilLock(5);
	m_cond->Wait(0);
	sceShellUtilRegisterEventHandler(NULL, NULL);
	m_mutex->Unlock();

	if (m_shellEventResult != 0) {
		scePowerCancelRequest();
		sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
		return m_shellEventResult;
	}

	int ret = sceAppMgrDestroyOtherApp();
	sceShellUtilUnlock(5);
	scePowerCancelRequest();
	sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	return ret;
}

void CloseAppJob::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result);
	_Z11unlockInputPi(SceSystemSettingsCore_5666E5C5());
}

AccessibilityOverlayWatcher::AccessibilityOverlayWatcher()
{
}

AccessibilityOverlayWatcher::~AccessibilityOverlayWatcher()
{
}

void AccessibilityOverlayWatcher::start(ui::Widget *widget)
{
	if (widget != NULL) {
		m_widget = widget;
		ui::EventListener *listener =
			new ui::EventCBListener(onOverlayPollTimer, NULL);
		widget->SetTimerListener(0x2000000, 100.0f, listener);
	}
}

void AccessibilityOverlayWatcher::registerCallback(const string &pageId, OverlayCallback cb)
{
	s_overlayCallbacks.insert(pair<string, OverlayCallback>(pageId, cb));
}

void AccessibilityOverlayWatcher::stop()
{
	if (m_widget->m_map_t_listener.find(0x2000000) != m_widget->m_map_t_listener.end()) {
		m_widget->KillTimer(0x2000000);
		m_widget = NULL;
	}
	s_overlayCallbacks.clear();
	s_lastSystemUiOverlaid = false;
}

AccessibilityMainHandler::AccessibilityMainHandler(Plugin *plugin)
	: AccessibilityPageHandler(plugin),
	  m_watcher(NULL)
{
	m_watcher = new AccessibilityOverlayWatcher();
	s_pendingToggleElement = NULL;
	s_pendingToggleValue = 0;
	s_closeAppsWaitDialogId = -1;
}

AccessibilityMainHandler::~AccessibilityMainHandler()
{
	delete m_watcher;
	m_watcher = NULL;
}

void AccessibilityMainHandler::onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	m_watcher->registerCallback(string(pageId), onMainOverlayChanged);
	m_watcher->start(page);
	if (type == 1)
		UIManager::reloadElement("invert_color", true);
}

void AccessibilityMainHandler::onPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
	m_watcher->stop();
}

SceInt32 AccessibilityMainHandler::onCheckVisible(const char *elementId, bool *visible)
{
	(void)elementId;
	*visible = true;
	return 0;
}

SceInt32 AccessibilityMainHandler::onPress(const char *elementId, const char *newValue,
					   ui::Widget *widget)
{
	(void)widget;
	if (sce_paf_strcmp(elementId, "large_text") != 0 &&
	    sce_paf_strcmp(elementId, "bold_text") != 0 &&
	    sce_paf_strcmp(elementId, "high_contrast") != 0)
		return 0;

	s_pendingToggleElement = elementId;
	s_pendingToggleValue = sce_paf_atoi(newValue);

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.resourcePlugin = m_plugin;
	dlgParam.text = m_plugin->GetString(IDParam("", RCO_ID_MSG_CLOSE_ALL_APPS_CONFIRM));
	dlgParam.layout = SceCommonGuiDialog_6CD802FC;
	dlgParam.handler = new CloseAppDialogHandler();
	SceCommonGuiDialog_CCFCD9A6(&dlgParam);

	return SETTINGS_ERROR_DEFER_TOGGLE;
}

void AccessibilityMainHandler::onCustomEvent(SceInt32 event)
{
	(void)event;
	UIManager::reloadElement("invert_color", true);
}
