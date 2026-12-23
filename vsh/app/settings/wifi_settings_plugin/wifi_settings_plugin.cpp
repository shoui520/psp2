/*
 * SceSettings wifi_settings_plugin — plugin entrypoints & interface callbacks
 * (0x811204d0..0x81120b56 CEX).
 */
#include "wifi_settings_plugin.h"
#include "wifi_settings_internal.h"

#include <std/string.h>
#include <common/encoded_string.h>

using namespace paf;

namespace {

void onPageOpen(const char *pageId, SceInt32 flags, ui::Widget *pageRoot)
{
	(void)flags;
	wifiSetCurrentPage(pageRoot);
	wifiPageMgrOnPageOpen(pageId);

	if (sce_paf_strncmp(pageId, "page_wifi_main", sce_paf_strlen("page_wifi_main")) != 0) {
		if (wifiGetScanPhase() == 0)
			wifiSetScanPhase(4);
	}

	if (sce_paf_strncmp(pageId, "page_wifi_saved_ap_menu", sce_paf_strlen("page_wifi_saved_ap_menu")) == 0) {
		WifiApInfo *ap = wifiGetSelectedSavedAp();
		if (ap != NULL) {
			if (pageRoot->FindChild(IDParam("main_page_title_text"), 0) != NULL) {
				ui::Widget *w = pageRoot->FindChild(IDParam("main_page_title_text"), 0);
				if (w->IsInherit(ui::Text::TypeName())) {
					ui::Text *title = (ui::Text *)pageRoot->FindChild(IDParam("main_page_title_text"), 0);
					if (title != NULL) {
						common::EncodedString enc;
						ScePafMisc_C11CB5E4(&enc, ap->confName, 1);
						const wchar_t *wname = ScePafMisc_53948F03(&enc);
						wstring ws(wname);
						title->SetString(ws);
						ScePafMisc_B45A7521(&enc);
					}
				}
			}
		}
	}
}

void onPageClose(const char *pageId, void *arg)
{
	if (Plugin::Find("wifi_settings_plugin") != NULL)
		wifiPageMgrOnPageClose(pageId, arg);
}

void onPageBack(const char *pageId, void *arg)
{
	if (Plugin::Find("wifi_settings_plugin") != NULL)
		wifiPageMgrOnPageBack(pageId, arg);
}

SceInt32 onCheckVisible(const char *elementId, bool *visible)
{
	if (Plugin::Find("wifi_settings_plugin") == NULL)
		return WIFI_ERR_NOT_READY;
	return wifiPageMgrCheckVisible(elementId, visible);
}

SceInt32 onElementCreated(const char *elementId, void *element)
{
	if (Plugin::Find("wifi_settings_plugin") == NULL)
		return WIFI_ERR_NOT_READY;
	return wifiPageMgrElementCreated(elementId, element);
}

SceInt32 onGetValue(const char *elementId, void *value)
{
	if (Plugin::Find("wifi_settings_plugin") == NULL)
		return WIFI_ERR_NOT_READY;
	return wifiPageMgrGetValue(elementId, value);
}

SceInt32 onSetValue(const char *elementId, const char *value, void *arg)
{
	if (Plugin::Find("wifi_settings_plugin") == NULL)
		return WIFI_ERR_NOT_READY;
	return wifiPageMgrSetValue(elementId, value, arg);
}

SceInt32 onElementSelect(const char *elementId, const char *value, void *arg)
{
	if (Plugin::Find("wifi_settings_plugin") == NULL)
		return WIFI_ERR_NOT_READY;
	return wifiPageMgrElementSelect(elementId, value, arg);
}

void onPluginEvent(SceUInt32 *event)
{
	if (event != NULL) {
		if (*event == 0x10000003u)
			wifiApListRefreshFromRegistry();
		wifiPageMgrOnEvent(event);
	}
}

struct WifiPluginInterface {
	void (*onPageOpen)(const char *pageId, SceInt32 flags, ui::Widget *pageRoot);
	void (*onPageClose)(const char *pageId, void *arg);
	void (*onPageBack)(const char *pageId, void *arg);
	SceInt32 (*onCheckVisible)(const char *elementId, bool *visible);
	SceInt32 (*onElementCreated)(const char *elementId, void *element);
	SceInt32 (*onGetValue)(const char *elementId, void *value);
	SceInt32 (*onSetValue)(const char *elementId, const char *value, void *arg);
	SceInt32 (*onElementSelect)(const char *elementId, const char *value, void *arg);
	void (*onPluginEvent)(SceUInt32 *event);
};

static WifiPluginInterface s_wifiPluginInterface = {
	onPageOpen,
	onPageClose,
	onPageBack,
	onCheckVisible,
	onElementCreated,
	onGetValue,
	onSetValue,
	onElementSelect,
	onPluginEvent
};

} /* anonymous namespace */

void wifiSettingsPluginInit(Plugin *plugin)
{
	string arg;
	arg = (string)plugin->GetArg("arg", NULL);

	plugin->SetInterface(1, &s_wifiPluginInterface);
	wifiContextInit(plugin);
	wifiPageMgrInit();
	WifiNetCtl::Create();
	wifiEasySetupInit();
	WifiJobQueueMgr::Create();
	WifiJobQueueMgr::GetInstance()->Init();

	if (arg.empty() || sce_paf_strcmp(arg.c_str(), wifiGetPageName(WIFI_PAGE_MAIN)) == 0) {
		wifiApListInit();
	}
}

void wifiSettingsPluginStart(Plugin *plugin)
{
	string arg;
	arg = (string)plugin->GetArg("arg", NULL);

	if (sce_paf_strcmp(arg.c_str(), "page_wifi_wps") == 0 ||
	    sce_paf_strcmp(arg.c_str(), "page_wifi_aoss") == 0 ||
	    sce_paf_strcmp(arg.c_str(), "page_wifi_rakuraku") == 0) {
		wifiPageMgrStart();
	} else if (sce_paf_strcmp(arg.c_str(), "page_wifi_start_save") == 0) {
		wifiPageMgrStart();
		wifiApListInit();
	} else if (sce_paf_strcmp(arg.c_str(), "page_wifi_ap_conn_state") == 0 ||
	           sce_paf_strcmp(arg.c_str(), "page_wifi_ap_conn_test") == 0) {
		wifiSetFromSubPage(true);
		wifiPageMgrStart();
		wifiApListInit();
	} else if (sce_paf_strcmp(arg.c_str(), "page_wifi_main_dolce") == 0) {
		if (UIManager::isSubMode()) {
			wifiSetDolceSubMode(true);
			wifiPageMgrStart();
			wifiApListInit();
		} else {
			wifiPageMgrStart();
		}
	} else {
		wifiPageMgrStart();
	}
}

void wifiSettingsPluginExit(Plugin *plugin)
{
	(void)plugin;
	wifiPageMgrTerm();
	wifiEasySetupTerm();
	WifiNetCtl::Destroy();
	wifiApListTerm();
	wifiContextTerm();
	WifiJobQueueMgr::Destroy();
}
