/*
 * SceSettings location_settings_plugin (0x8105b232..0x8105d834 CEX/TOOL):
 * Per-application and global location data permission settings.
 */
#include "location_settings_plugin.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel.h>
#include <common/char_encoding.h>
#include <thread/thread.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <telephony_internal.h>

using namespace paf;

namespace {

const char *s_locationPageIds[] = {
	"location_settings"
};


void locationOnPageInit(const char *pageId, int32_t type, ui::Scene *page)
{
	AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
	string id(pageId);
	mgr->setCurrentPageId(id);

	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		cur->onPageInit(pageId, type, page);
}

/* 0x8105b38a */
void locationOnPageActivate(const char *pageId, int32_t type, ui::Scene *page)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		cur->onPageActivate(pageId, type, page);
}

/* 0x8105b3b4 */
void locationOnPageDeactivate(const char *pageId, int32_t type, ui::Scene *page)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		cur->onPageDeactivate(pageId, type, page);
}

/* 0x8105b3de */
int32_t locationOnCheckVisible(const char *elementId, bool *visible)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		return cur->onCheckVisible(elementId, visible);
	return 0;
}

/* 0x8105b404 */
int32_t locationOnPreCreate(const char *elementId, Element *element)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		return cur->onPreCreate(elementId, element);
	return 0;
}

/* 0x8105b42a */
int32_t locationOnPostCreate(const char *elementId, ui::Widget *widget)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		return cur->onPostCreate(elementId, widget);
	return 0;
}

/* 0x8105b450 */
int32_t locationOnPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	AppConfigPageBase *cur = LocationSettingsContext::getInstance()->getPageManager()->currentPage();
	if (cur != NULL)
		return cur->onPress(elementId, newValue, widget);
	return 0;
}

/* 0x8105b47e */
void locationOnCustomEvent(SceAppMgrAppEvent *event)
{
	for (int32_t i = 0; i < 1; ++i) {
		AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
		AppConfigPageBase *page = mgr->findPage(string(s_locationPageIds[i]));
		if (page != NULL)
			page->onCustomEvent(event);
	}
}

/* 0x81294d88 */
struct LocationSettingsPluginInterface {
	void (*onPageInit)(const char *pageId, int32_t type, ui::Scene *page);
	void (*onPageActivate)(const char *pageId, int32_t type, ui::Scene *page);
	void (*onPageDeactivate)(const char *pageId, int32_t type, ui::Scene *page);
	int32_t (*onCheckVisible)(const char *elementId, bool *visible);
	int32_t (*onPreCreate)(const char *elementId, Element *element);
	int32_t (*onPostCreate)(const char *elementId, ui::Widget *widget);
	int32_t (*onPress)(const char *elementId, const char *newValue, ui::Widget *widget);
	void *onPostPress;
	void (*onCustomEvent)(SceAppMgrAppEvent *event);
	void *onTerm;
	void *onGetString;
	void *onGetSurface;
};

LocationSettingsPluginInterface s_locationPluginInterface = {
	locationOnPageInit,
	locationOnPageActivate,
	locationOnPageDeactivate,
	locationOnCheckVisible,
	locationOnPreCreate,
	locationOnPostCreate,
	locationOnPress,
	NULL,
	locationOnCustomEvent,
	NULL,
	NULL,
	NULL
};

} /* namespace */

/* 0x8105b232 */
void locationSettingsPluginInit(Plugin *plugin)
{
	LocationSettingsContext::createInstance();
	AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
	mgr->registerPage(string("location_settings"), new LocationSettingsPage(plugin));
	plugin->SetInterface(1, &s_locationPluginInterface);
}

/* 0x8105b2d8 */
void locationSettingsPluginExit(Plugin *plugin)
{
	(void)plugin;
	AppConfigPageManager *mgr = LocationSettingsContext::getInstance()->getPageManager();
	mgr->clear();
	AppConfigContextBase::destroyInstance();
}

/* =========================================================================
 * LocationSettingsPage (0x8105b598..0x8105bec6)
 * ========================================================================= */
