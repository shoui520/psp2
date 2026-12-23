/*
 * SceSettings notification_settings_plugin (0x8105e43a..0x810617c6 CEX/TOOL):
 * Per-application, per-function, and global notification alert settings.
 */
#include "notification_settings_plugin.h"
#include "../common/appinfo_ipc_client.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <system/system.h>
#include <thread/thread.h>
#include <ui_manager.h>
#include <data_accessor.h>
#include <common_gui_dialog/common_gui_dialog.h>

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
int32_t SceShellUtil_0E7EAD89(int32_t enabled);
int32_t vshIdStorageLookup(uint16_t leaf, uint32_t offset, void *buf, uint32_t len);
}

namespace {

enum {
	NOTIF_RCO_MAIN_PAGE_TITLE_TEXT = 0x857FDA14u,
	NOTIF_RCO_TEX_SPANNER = 0x68ECC7C3u,
	NOTIF_RCO_MSG_NOTIFICATION_ALERT = 0xF2054C58u,
	NOTIF_RCO_MSG_NO_CONTENT = 0x3C307F65u,
	NOTIF_LSDB_KEY_NOTIFICATION = 0x5142196Bu,
	NOTIF_FLAG_DISPLAY = 0x2,
	NOTIF_FLAG_SOUND = 0x4,
	NOTIF_FLAG_PS_BUTTON = 0x8,
	NOTIF_FLAG_MASK = 0xE
};

static const char *s_notificationPageIds[2] = {
	"notification_settings",
	"notification_settings_status",
};

/* Plugin UIManager callbacks (0x8105e55e..0x8105e754) */

struct NotificationSettingsPluginInterface {
	void (*onPageInit)(const char *pageId, int32_t type, paf::ui::Scene *page);
	void (*onPageActivate)(const char *pageId, int32_t type, paf::ui::Scene *page);
	void (*onPageDeactivate)(const char *pageId, int32_t type, paf::ui::Scene *page);
	int32_t (*onCheckVisible)(const char *elementId, bool *visible);
	int32_t (*onPreCreate)(const char *elementId, Element *element);
	int32_t (*onPostCreate)(const char *elementId, paf::ui::Widget *widget);
	int32_t (*onPress)(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	void *onPostPress;
	void (*onCustomEvent)(SceAppMgrAppEvent *event);
	void *onTerm;
	void *onGetString;
	void *onGetSurface;
};

static void onPluginPageInit(const char *pageId, int32_t type, paf::ui::Scene *page)
{
	AppConfigPageManager *mgr = NotificationSettingsContext::getInstance()->getPageManager();
	mgr->setCurrentPageId(paf::string(pageId));
	AppConfigPageBase *p = mgr->currentPage();
	if (p != NULL)
		p->onPageInit(pageId, type, page);
}

static void onPluginPageActivate(const char *pageId, int32_t type, paf::ui::Scene *page)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		p->onPageActivate(pageId, type, page);
}

static void onPluginPageDeactivate(const char *pageId, int32_t type, paf::ui::Scene *page)
{
	AppConfigPageManager *mgr = NotificationSettingsContext::getInstance()->getPageManager();
	AppConfigPageBase *p = mgr->currentPage();
	if (p != NULL)
		p->onPageDeactivate(pageId, type, page);
}

static int32_t onPluginCheckVisible(const char *elementId, bool *visible)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		return p->onCheckVisible(elementId, visible);
	return 0;
}

static int32_t onPluginPreCreate(const char *elementId, Element *element)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		return p->onPreCreate(elementId, element);
	return 0;
}

static int32_t onPluginPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		return p->onPostCreate(elementId, widget);
	return 0;
}

static int32_t onPluginPress(const char *elementId, const char *newValue, paf::ui::Widget *widget)
{
	AppConfigPageBase *p = NotificationSettingsContext::getInstance()
				       ->getPageManager()
				       ->currentPage();
	if (p != NULL)
		return p->onPress(elementId, newValue, widget);
	return 0;
}

static void onPluginCustomEvent(SceAppMgrAppEvent *event)
{
	AppConfigPageManager *mgr = NotificationSettingsContext::getInstance()->getPageManager();
	for (int32_t i = 0; i < 2; ++i) {
		AppConfigPageBase *p = mgr->findPage(paf::string(s_notificationPageIds[i]));
		if (p != NULL)
			p->onCustomEvent(event);
	}
}

static NotificationSettingsPluginInterface s_notificationPluginInterface = {
	onPluginPageInit,
	onPluginPageActivate,
	onPluginPageDeactivate,
	onPluginCheckVisible,
	onPluginPreCreate,
	onPluginPostCreate,
	onPluginPress,
	NULL,
	onPluginCustomEvent,
	NULL,
	NULL,
	NULL,
};

} /* namespace */

/* ---- Plugin entrypoints (0x8105e43a, 0x8105e54a) ---- */

void notificationSettingsPluginInit(paf::Plugin *plugin)
{
	NotificationSettingsContext::createInstance();
	AppConfigPageManager *mgr = NotificationSettingsContext::getInstance()->getPageManager();
	mgr->registerPage(paf::string("notification_settings"),
			  new NotificationSettingsPage(plugin));
	mgr->registerPage(paf::string("notification_settings_status"),
			  new NotificationStatusPage(plugin));
	plugin->SetInterface(1, &s_notificationPluginInterface);
}

void notificationSettingsPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	NotificationSettingsContext::getInstance()->getPageManager()->clear();
	AppConfigContextBase::destroyInstance();
}
