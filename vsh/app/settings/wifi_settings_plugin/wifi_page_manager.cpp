#include "wifi_settings_internal.h"

namespace {

struct WifiPageFactoryEntry {
	const char *pageName;
	WifiPageHandlerBase *(*create)(void);
};

static const WifiPageFactoryEntry kPageFactories[16] = {
	{ "page_wifi_main",                wifiCreateMainPageHandler },
	{ "page_wifi_main_dolce",          wifiCreateMainPageHandler },
	{ "page_wifi_start_save",          wifiCreateStartSavePageHandler },
	{ "page_wifi_save_manually",       wifiCreateSaveManuallyPageHandler },
	{ "page_wifi_saved_ap_menu",       wifiCreateSavedApMenuPageHandler },
	{ "page_wifi_saved_ap_menu_dolce", wifiCreateSavedApMenuPageHandler },
	{ "page_wifi_ap_edit",             wifiCreateApEditPageHandler },
	{ "page_wifi_ap_conn_state",       wifiCreateApConnStatePageHandler },
	{ "page_wifi_ap_conn_test",        wifiCreateApConnTestPageHandler },
	{ "page_wifi_wps",                 wifiCreateAutoConfigPageHandler },
	{ "page_wifi_wps_pin",             wifiCreateAutoConfigPageHandler },
	{ "page_wifi_aoss",                wifiCreateAutoConfigPageHandler },
	{ "page_wifi_rakuraku",            wifiCreateAutoConfigPageHandler },
	{ "page_easy_pppoe",               wifiCreateEasyPppoePageHandler },
	{ "page_easy_proxy",               wifiCreateEasyProxyPageHandler },
	{ "page_easy_complete",            wifiCreateEasyCompletePageHandler }
};

static SceInt32 g_pageMgrState = 0;
static SceUInt32 g_currentPageIdx = 16;
static WifiPageHandlerBase *g_currentHandler = NULL;
static WifiAutoConfigController *g_autoConfigCtrl = NULL;
static SceInt32 g_autoConfigMode = -1;

static void onAutoConfigFinish(SceInt32 result)
{
	if (wifiIsFromSubPage()) {
		WifiNetCtl::GetInstance()->SetPowerSaveMode(result);
		UIManager::closeAllPages();
	} else if (g_autoConfigMode == 3 && result == 1) {
		UIManager::backToPage("page_wifi_start_save", false);
	} else {
		wifiBackToMainPage();
	}
}

} /* namespace */

void wifiPageMgrInit(void)
{
	g_pageMgrState = 0;
	g_currentPageIdx = 16;
}

void wifiPageMgrStart(void)
{
	g_pageMgrState = 1;
}

void wifiPageMgrTerm(void)
{
	g_pageMgrState = 2;
	if (g_autoConfigMode >= 0 && g_autoConfigCtrl != NULL)
		wifiAutoConfigStop(g_autoConfigCtrl);
	g_autoConfigCtrl = NULL;
	g_autoConfigMode = -1;
	if (g_currentHandler != NULL) {
		delete g_currentHandler;
		g_currentHandler = NULL;
	}
	g_currentPageIdx = 16;
}

void wifiPageMgrOnPageOpen(const char *pageId)
{
	if (g_pageMgrState != 1)
		return;

	if (sce_paf_strncmp(pageId, "page_wifi_wps", sce_paf_strlen("page_wifi_wps")) == 0)
		g_autoConfigMode = 0;
	if (sce_paf_strncmp(pageId, "page_wifi_wps_pin", sce_paf_strlen("page_wifi_wps_pin")) == 0)
		g_autoConfigMode = 3;
	if (sce_paf_strncmp(pageId, "page_wifi_aoss", sce_paf_strlen("page_wifi_aoss")) == 0)
		g_autoConfigMode = 1;
	if (sce_paf_strncmp(pageId, "page_wifi_rakuraku", sce_paf_strlen("page_wifi_rakuraku")) == 0)
		g_autoConfigMode = 2;

	if (g_currentHandler == NULL) {
		if (sce_paf_strncmp(pageId, "page_wifi_start_save", sce_paf_strlen("page_wifi_start_save")) == 0 ||
		    sce_paf_strncmp(pageId, "page_wifi_wps", sce_paf_strlen("page_wifi_wps")) == 0 ||
		    sce_paf_strncmp(pageId, "page_wifi_aoss", sce_paf_strlen("page_wifi_aoss")) == 0 ||
		    sce_paf_strncmp(pageId, "page_wifi_rakuraku", sce_paf_strlen("page_wifi_rakuraku")) == 0) {
			wifiSetFromSubPage(true);
		}
	}

	for (SceUInt32 i = 0; i < 16; ++i) {
		if (sce_paf_strcmp(pageId, kPageFactories[i].pageName) == 0 && g_currentPageIdx != i) {
			if (g_currentHandler != NULL) {
				delete g_currentHandler;
				g_currentHandler = NULL;
			}
			g_currentHandler = kPageFactories[i].create();
			g_currentPageIdx = i;
			if (g_currentHandler != NULL)
				g_currentHandler->onInit();
			break;
		}
	}
}

SceInt32 WifiPageHandlerBase::onCheckVisible(const char *elementId, bool *visible)
{
	if (sce_paf_strncmp(elementId, "page_wifi_wps_dummy",
			    sce_paf_strlen("page_wifi_wps_dummy")) == 0) {
		*visible = false;
		return 0;
	}
	if (sce_paf_strncmp(elementId, "page_wifi_wps_pin_dummy",
			    sce_paf_strlen("page_wifi_wps_pin_dummy")) == 0) {
		*visible = false;
		return 0;
	}
	if (sce_paf_strncmp(elementId, "page_wifi_aoss_dummy",
			    sce_paf_strlen("page_wifi_aoss_dummy")) == 0) {
		*visible = false;
		return 0;
	}
	if (sce_paf_strncmp(elementId, "page_wifi_rakuraku_dummy",
			    sce_paf_strlen("page_wifi_rakuraku_dummy")) == 0) {
		*visible = false;
		return 0;
	}
	*visible = true;
	return 0;
}

SceInt32 wifiPageMgrCheckVisible(const char *elementId, bool *visible)
{
	if (elementId == NULL || visible == NULL)
		return WIFI_ERR_INVALID_ARG;
	if (g_pageMgrState == 1 && g_currentHandler != NULL)
		return g_currentHandler->onCheckVisible(elementId, visible);
	*visible = false;
	return WIFI_ERR_INVALID_ARG;
}

SceInt32 wifiPageMgrElementCreated(const char *elementId, void *element)
{
	if (elementId == NULL || element == NULL)
		return WIFI_ERR_INVALID_ARG;
	if (g_currentHandler != NULL)
		return g_currentHandler->onElementCreated(elementId, element);
	return WIFI_ERR_INVALID_ARG;
}

SceInt32 wifiPageMgrGetValue(const char *elementId, void *value)
{
	if (elementId == NULL || value == NULL)
		return WIFI_ERR_INVALID_ARG;
	if (g_currentHandler != NULL)
		return g_currentHandler->onGetValue(elementId, value);
	return WIFI_ERR_INVALID_ARG;
}

SceInt32 wifiPageMgrSetValue(const char *elementId, const char *value, void *arg)
{
	if (elementId == NULL || arg == NULL)
		return WIFI_ERR_INVALID_ARG;
	if (g_currentHandler != NULL)
		return g_currentHandler->onSetValue(elementId, value, arg);
	return WIFI_ERR_INVALID_ARG;
}

SceInt32 wifiPageMgrElementSelect(const char *elementId, const char *value, void *arg)
{
	if (elementId == NULL || arg == NULL)
		return WIFI_ERR_INVALID_ARG;
	if (g_currentHandler != NULL)
		return g_currentHandler->onElementSelect(elementId, value, arg);
	return WIFI_ERR_INVALID_ARG;
}

void wifiPageMgrOnEvent(void *event)
{
	if (g_currentHandler != NULL)
		g_currentHandler->onEvent(event);
}

void wifiPageMgrOnPageClose(const char *pageId, void *arg)
{
	(void)arg;
	if (g_currentHandler != NULL)
		g_currentHandler->onPageOpen(pageId);
}

void wifiPageMgrOnPageBack(const char *pageId, void *arg)
{
	(void)arg;
	if (g_currentHandler != NULL)
		g_currentHandler->onPageClose(pageId);
}

SceInt32 WifiPageHandlerBase::onPageOpen(const char *pageId)
{
	if (sce_paf_strncmp(pageId, "page_wifi_wps", sce_paf_strlen("page_wifi_wps")) == 0 ||
	    sce_paf_strncmp(pageId, "page_wifi_wps_pin", sce_paf_strlen("page_wifi_wps_pin")) == 0 ||
	    sce_paf_strncmp(pageId, "page_wifi_aoss", sce_paf_strlen("page_wifi_aoss")) == 0 ||
	    sce_paf_strncmp(pageId, "page_wifi_rakuraku", sce_paf_strlen("page_wifi_rakuraku")) == 0) {
		if (g_autoConfigCtrl == NULL)
			g_autoConfigCtrl = wifiAutoConfigCreate();
		if (g_autoConfigCtrl != NULL) {
			WifiNetCtl::GetInstance()->InetDisconnect();
			return wifiAutoConfigStart(g_autoConfigCtrl, g_autoConfigMode, onAutoConfigFinish);
		}
	}
	return 0;
}
