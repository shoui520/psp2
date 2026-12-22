/*
 * system_update_plugin.cpp: system_update_plugin entry & settings callbacks
 * Covers 0x810c2f62..0x810c37f2 (CEX).
 */
#include "system_update_plugin.h"
#include "system_update_plugin_controller.h"
#include "system_update_wizard_senario.h"
#include "system_update_extra_jobs.h"
#include <std/string.h>
#include <common/main_thread_call_list.h>
#include <system/system.h>
#include <widget/core/widget.h>
#include <ui_manager.h>
#include <element.h>
#include <system_update/system_update_registry.h>
#include <vsh/app/shell/src/idu_update_plugin/idu_update_jobs.h>

extern "C" {
int vshSblAimgrIsCEX(void);
int vshSblAimgrIsDEX(void);
}

using namespace paf;
using namespace paf::ui;

static SystemUpdateWizardScenario s_wizardScenario;
static bool s_scenarioInitialized = false;
static int s_initError = 0;

struct SystemUpdatePluginInterface {
	void (*onPageActivate)(const char *id, int pageMode, Scene *scene);
	void (*onCreateWidget)(const char *id, int widgetKind, Widget *widget);
	void (*onPageInactivate)(const char *id, int pageMode, Scene *scene);
	int (*onCheckVisible)(const char *id, bool *visible);
	int (*onGetProperty)(const char *id, Element *elem);
	int (*onPress)(const char *id, const char *val, Widget *widget);
	int (*onPostPress)(const char *id, const char *val, Widget *widget);
	void (*onEvent)(const int *eventData);
	void *reserved[4];
};

static void onMainThreadUpdate(void *userData)
{
	(void)userData;
}

static void onPageActivate(const char *id, int pageMode, Scene *scene)
{
	(void)pageMode;
	(void)scene;
	if (sce_paf_strncmp(id, "update_settings", 20) == 0 &&
	    system::Model::GetType() == 1 &&
	    s_wizardScenario.GetLaunchMode() != 3) {
		bool debugMode = false;
		SystemUpdateResult res = systemUpdateGetDebugRegFlag(3, &debugMode);
		if (res.error == 0 && vshSblAimgrIsCEX() == 1 && !debugMode)
			UIManager::hideBackButton();
	}
}

static void onCreateWidget(const char *id, int widgetKind, Widget *widget)
{
	(void)widgetKind;
	if ((sce_paf_strncmp(id, "id_main_network", 20) == 0 ||
	     sce_paf_strncmp(id, "id_main_ps3", 20) == 0 ||
	     sce_paf_strncmp(id, "id_main_pc", 20) == 0 ||
	     sce_paf_strncmp(id, "id_main_sd", 20) == 0 ||
	     sce_paf_strncmp(id, "id_main_mtp", 20) == 0 ||
	     sce_paf_strncmp(id, "id_main_dummy", 20) == 0) &&
	    widget != NULL) {
		Widget *clip = widget->FindChild(IDParam("list_view_clip_area"), 0);
		if (clip != NULL) {
			clip->m_hit_detect_b_mode = 3;
			clip->m_hit_detect_mode = 3;
		}
	}
}

static void onPageInactivate(const char *id, int pageMode, Scene *scene)
{
	(void)scene;
	if (sce_paf_strncmp(id, "update_settings", 20) == 0 && pageMode == 0)
		UIManager::hideBackButton();
}

static int onCheckVisible(const char *id, bool *visible)
{
	if (visible == NULL)
		return 0;

	*visible = (sce_paf_strncmp(id, "id_main_dummy", 20) != 0);

	if (sce_paf_strncmp(id, "id_main_sd", 20) == 0 ||
	    sce_paf_strncmp(id, "id_main_mtp", 20) == 0) {
		*visible = false;
		int isCex = vshSblAimgrIsCEX();
		int isDex = vshSblAimgrIsDEX();
		if ((isDex | isCex) < 0)
			return 0;
		if (isCex != 1) {
			*visible = true;
			return 0;
		}
		bool debugMode = false;
		SystemUpdateResult res = systemUpdateGetDebugRegFlag(3, &debugMode);
		if (res.error == 0 && debugMode)
			*visible = true;
	}

	if (system::Model::GetType() == 1 &&
	    (sce_paf_strncmp(id, "id_main_ps3", 20) == 0 ||
	     sce_paf_strncmp(id, "id_main_pc", 20) == 0)) {
		*visible = false;
	}

	if (system::Model::GetType() != 1 &&
	    sce_paf_strncmp(id, "id_main_ps3", 20) == 0 &&
	    SystemUpdateController::Instance()->GetRegionCode() == 13) {
		*visible = false;
	}

	if (sce_paf_strncmp(id, "id_main_network", 20) == 0 &&
	    system::Model::GetType() == 1 &&
	    s_wizardScenario.GetLaunchMode() != 3) {
		bool debugMode = false;
		SystemUpdateResult res = systemUpdateGetDebugRegFlag(3, &debugMode);
		if (res.error == 0 && vshSblAimgrIsCEX() == 1 && !debugMode)
			*visible = false;
	}

	return 0;
}

static int onGetProperty(const char *id, Element *elem)
{
	if (elem == NULL)
		return 0;

	if (sce_paf_strncmp(id, "id_main_network", 20) == 0) {
		if (Bgdl_811330A6() != 0) {
			SceAppSettings_5FD4997E(elem, "title", "msg_update_wifi_mn_jp");
			SceAppSettings_5FD4997E(elem, "hint", "msg_update_wifi_mn_info_jp");
		} else if (system::Model::GetType() == 1) {
			SceAppSettings_5FD4997E(elem, "title", "msg_tool_update_using_internet");
			SceAppSettings_5FD4997E(elem, "hint", "");
		} else {
			SceAppSettings_5FD4997E(elem, "title", "msg_update_wifi");
		}
	} else if (sce_paf_strncmp(id, "id_main_ps3", 20) == 0) {
		SceAppSettings_5FD4997E(elem, "title", "msg_update_ps3");
	} else if (sce_paf_strncmp(id, "id_main_pc", 20) == 0) {
		SceAppSettings_5FD4997E(elem, "title", "msg_update_pc");
	} else if (sce_paf_strncmp(id, "id_main_sd", 20) == 0) {
		SceAppSettings_5FD4997E(elem, "title", "msg_tool_update_using_storage_media");
	} else if (sce_paf_strncmp(id, "id_main_mtp", 20) == 0) {
		SceAppSettings_5FD4997E(elem, "title", "msg_tool_update_using_mtp");
	}
	return 0;
}

static int onPress(const char *id, const char *val, Widget *widget)
{
	(void)val;
	(void)widget;
	if (sce_paf_strncmp(id, "main_network", 20) == 0) {
		SystemUpdateController::Instance()->SetUpdateSource(0);
		s_wizardScenario.BeginUpdateFlow();
	} else if (sce_paf_strncmp(id, "main_ps3", 20) == 0) {
		SystemUpdateController::Instance()->SetUpdateSource(2);
		s_wizardScenario.BeginUpdateFlow();
	} else if (sce_paf_strncmp(id, "main_pc", 20) == 0) {
		SystemUpdateController::Instance()->SetUpdateSource(1);
		s_wizardScenario.BeginUpdateFlow();
	} else if (sce_paf_strncmp(id, "main_sd", 20) == 0) {
		SystemUpdateController::Instance()->SetUpdateSource(3);
		s_wizardScenario.BeginUpdateFlow();
	} else if (sce_paf_strncmp(id, "main_mtp", 20) == 0) {
		SystemUpdateController::Instance()->SetUpdateSource(4);
		s_wizardScenario.BeginUpdateFlow();
	} else {
		sce_paf_strncmp(id, "main_dummy", 20);
	}
	return 0;
}

static int onPostPress(const char *id, const char *val, Widget *widget)
{
	(void)val;
	if (id != NULL && widget != NULL)
		return 0;
	return (int)0x80100801;
}

static void onEvent(const int *eventData)
{
	if (eventData != NULL && *eventData == 0x10000003)
		SystemUpdateController::Instance()->RequestCancel();
}

void systemUpdatePluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

void systemUpdatePluginOnStart(Plugin *plugin)
{
	int ret = s_wizardScenario.Init(plugin);
	if (ret != 0) {
		s_initError = ret;
		s_scenarioInitialized = false;
	} else {
		s_scenarioInitialized = true;
	}

	common::MainThreadCallList::Register(onMainThreadUpdate, NULL);

	static SystemUpdatePluginInterface s_iface = {
		onPageActivate,
		onCreateWidget,
		onPageInactivate,
		onCheckVisible,
		onGetProperty,
		onPress,
		onPostPress,
		onEvent,
		{ NULL, NULL, NULL, NULL }
	};
	plugin->SetInterface(1, &s_iface);
}

void systemUpdatePluginOnStartAfter(Plugin *plugin)
{
	(void)plugin;
	int ret = s_wizardScenario.Start();
	if (ret != 0) {
		s_scenarioInitialized = false;
		if (ret != (int)0x801825F8)
			s_initError = ret;
	} else {
		s_scenarioInitialized = true;
	}

	int mode = s_wizardScenario.GetLaunchMode();
	switch (mode) {
	case 0:
		if (!s_scenarioInitialized) {
			if (UIManager::isSubMode() == 1)
				UIManager::closeAllPages();
			else
				UIManager::backToPage("system_settings", false);
			return;
		}
		{
			bool skipBgdl = false;
			SystemUpdateResult res = systemUpdateGetDebugRegFlag(0, &skipBgdl);
			if (res.error == 0 && skipBgdl) {
				SystemUpdatePupDownloadJob::RemoveAllPupFiles();
				return;
			}
			bool shown = false;
			s_wizardScenario.CheckAlreadyDownloaded(&shown);
		}
		break;
	case 1:
		break;
	case 2:
		{
			bool shown = false;
			s_wizardScenario.CheckAlreadyDownloaded(&shown);
		}
		break;
	case 3:
		if (s_scenarioInitialized) {
			SystemUpdateController::Instance()->SetUpdateSource(6);
			SystemUpdateController::Instance()->SetIsMcMode(s_wizardScenario.GetLocalMediaMode() != 0);
			s_wizardScenario.BeginUpdateFlow();
		} else {
			if (UIManager::isSubMode() == 1)
				UIManager::closeAllPages();
			else
				UIManager::backToPage("system_settings", false);
			return;
		}
		break;
	default:
		break;
	}

	if (system::Model::GetType() == 1 && s_wizardScenario.GetLaunchMode() != 3) {
		bool debugMode = false;
		SystemUpdateResult res = systemUpdateGetDebugRegFlag(3, &debugMode);
		if (res.error == 0 && vshSblAimgrIsCEX() == 1 && !debugMode) {
			SystemUpdateController::Instance()->SetUpdateSource(0);
			s_wizardScenario.BeginUpdateFlow();
		}
	}
}

void systemUpdatePluginOnStop(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Unregister(onMainThreadUpdate, NULL);
	s_wizardScenario.Stop();
}

void systemUpdatePluginOnExit(Plugin *plugin)
{
	(void)plugin;
	s_wizardScenario.Term();
}
