/*
 * SceSettings accessibility_plugin entry points and UIManagerCallbacks dispatcher.
 * Covers 0x810049aa..0x8100545c (CEX).
 */
#include <std/map>
#include <std/string>
#include "accessibility_plugin.h"

using namespace paf;

#define SETTINGS_ERROR_INVALID_ARG	((SceInt32)0x80100801)

namespace {

static map<string, AccessibilityPageHandler *> s_handlerMap;

void onStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	string key(pageId);
	AccessibilityPageHandler *handler = s_handlerMap[key];
	handler->onStartPageTransition(pageId, type, page);
}

void onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	string key(pageId);
	AccessibilityPageHandler *handler = s_handlerMap[key];
	handler->onPageActivate(pageId, type, page);
}

void onPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	string key(pageId);
	AccessibilityPageHandler *handler = s_handlerMap[key];
	handler->onPageDeactivate(pageId, type, page);
}

SceInt32 onCheckVisible(const char *elementId, bool *visible)
{
	if (elementId == NULL || visible == NULL)
		return SETTINGS_ERROR_INVALID_ARG;
	const char *pageId = SceSystemSettingsCore_0277BC7A();
	string key(pageId);
	AccessibilityPageHandler *handler = s_handlerMap[key];
	return handler->onCheckVisible(elementId, visible);
}

SceInt32 onPreCreate(const char *elementId, Element *element)
{
	if (elementId == NULL || element == NULL)
		return SETTINGS_ERROR_INVALID_ARG;
	const char *pageId = SceSystemSettingsCore_0277BC7A();
	string key(pageId);
	AccessibilityPageHandler *handler = s_handlerMap[key];
	return handler->onPreCreate(elementId, element);
}

SceInt32 onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return SETTINGS_ERROR_INVALID_ARG;
	const char *pageId = SceSystemSettingsCore_0277BC7A();
	string key(pageId);
	AccessibilityPageHandler *handler = s_handlerMap[key];
	return handler->onPostCreate(elementId, widget);
}

SceInt32 onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return SETTINGS_ERROR_INVALID_ARG;
	const char *pageId = SceSystemSettingsCore_0277BC7A();
	string key(pageId);
	AccessibilityPageHandler *handler = s_handlerMap[key];
	return handler->onPress(elementId, newValue, widget);
}

SceInt32 onPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return SETTINGS_ERROR_INVALID_ARG;
	const char *pageId = SceSystemSettingsCore_0277BC7A();
	string key(pageId);
	AccessibilityPageHandler *handler = s_handlerMap[key];
	return handler->onPress2(elementId, newValue, widget);
}

void onCustomEvent(SceInt32 event)
{
	const char *pageId = SceSystemSettingsCore_0277BC7A();
	string key(pageId);
	AccessibilityPageHandler *handler = s_handlerMap[key];
	handler->onCustomEvent(event);
}

static UIManagerCallbacks s_accessibilityCallbacks = {
	onStartPageTransition,
	onPageActivate,
	onPageDeactivate,
	onCheckVisible,
	onPreCreate,
	onPostCreate,
	onPress,
	onPress2,
	(void *)onCustomEvent,
	NULL,
	NULL,
	NULL,
};

} /* namespace */

void accessibilityPluginInit(Plugin *plugin)
{
	plugin->SetInterface(1, &s_accessibilityCallbacks);

	AccessibilityMainHandler *mainHandler = new AccessibilityMainHandler(plugin);
	ZoomHandler *zoomHandler = new ZoomHandler(plugin);
	ClosedCaptionHandler *ccHandler = new ClosedCaptionHandler(plugin);
	ButtonAssignHandler *btnHandler = new ButtonAssignHandler(plugin);

	s_handlerMap.insert(pair<string, AccessibilityPageHandler *>(string("accessibility"), mainHandler));
	s_handlerMap.insert(pair<string, AccessibilityPageHandler *>(string("zoom"), zoomHandler));
	s_handlerMap.insert(pair<string, AccessibilityPageHandler *>(string("closed_caption"), ccHandler));
	s_handlerMap.insert(pair<string, AccessibilityPageHandler *>(string("cc_advanced_settings"), ccHandler));
	s_handlerMap.insert(pair<string, AccessibilityPageHandler *>(string("button_assign"), btnHandler));
	s_handlerMap.insert(pair<string, AccessibilityPageHandler *>(string("button_change"), btnHandler));
}

void accessibilityPluginExit(Plugin *plugin)
{
	(void)plugin;
	s_handlerMap.clear();
}
