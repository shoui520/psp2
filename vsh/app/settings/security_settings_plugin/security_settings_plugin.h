/*
 * SceSettings security_settings_plugin (0x810bf972..0x810c0152 CEX):
 * Security settings & Screen Lock passcode management via auth_plugin.
 */
#ifndef SETTINGS_SECURITY_SETTINGS_PLUGIN_H
#define SETTINGS_SECURITY_SETTINGS_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <std/vector>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <element_types.h>
#include <ui_manager/ui_manager.h>

class SecurityPageBase {
public:
	__attribute__((noinline)) SecurityPageBase();
	virtual ~SecurityPageBase() = 0;

	virtual void onStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page)
	{
		(void)pageId;
		(void)type;
		(void)page;
	}
	virtual void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
	{
		(void)pageId;
		(void)type;
		(void)page;
	}
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible)
	{
		(void)elementId;
		*visible = true;
		return 0;
	}
	virtual SceInt32 onPreCreate(const char *elementId, Element *element)
	{
		(void)elementId;
		(void)element;
		return 0;
	}
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget)
	{
		(void)elementId;
		(void)widget;
		return 0;
	}
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget)
	{
		(void)elementId;
		(void)newValue;
		(void)widget;
		return 0;
	}
};

class SecurityMainPage : public SecurityPageBase {
public:
	__attribute__((noinline)) SecurityMainPage();
	virtual ~SecurityMainPage();

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
};

class ScreenLockPage : public SecurityPageBase {
public:
	__attribute__((noinline)) ScreenLockPage();
	virtual ~ScreenLockPage();

	virtual void onStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	virtual SceInt32 onPreCreate(const char *elementId, Element *element);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);

	static SceInt32 onDisablePasscodeResult(SceInt32 result, void *userData);
	static SceInt32 onEnablePasscodeResult(SceInt32 result, void *userData);

	bool m_hasPasscode;
};

typedef SceInt32 (*AuthResultCallback)(SceInt32 result, void *userData);

class SecurityPluginManager {
public:
	static __attribute__((noinline)) SecurityPluginManager *Instance();
	static __attribute__((noinline)) void Destroy();

	__attribute__((noinline)) void init(paf::Plugin *plugin);
	__attribute__((noinline)) void term(paf::Plugin *plugin);

	__attribute__((noinline)) void onStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	__attribute__((noinline)) void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	__attribute__((noinline)) SceInt32 onCheckVisible(const char *elementId, bool *visible);
	__attribute__((noinline)) SceInt32 onPreCreate(const char *elementId, Element *element);
	__attribute__((noinline)) SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	__attribute__((noinline)) SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);

	__attribute__((noinline)) void loadAuthPlugin();
	__attribute__((noinline)) void launchAuth(SceInt16 type, SceInt16 mode,
						  AuthResultCallback cb, void *userData);

	static void onAuthPluginLoaded(paf::Plugin *plugin);
	static void onAuthComplete(SceInt32 result, void *userData);

	paf::vector<SecurityPageBase *> m_pages;
	SceUInt16 m_currentPage;
	SceInt16 m_authType;
	SceInt16 m_authMode;
	AuthResultCallback m_authCb;
	void *m_authUserData;
};

/* Plugin entry points */
void securitySettingsPluginInit(paf::Plugin *plugin);
void securitySettingsPluginStart(paf::Plugin *plugin);
void securitySettingsPluginStop(paf::Plugin *plugin);
void securitySettingsPluginExit(paf::Plugin *plugin);

#endif /* SETTINGS_SECURITY_SETTINGS_PLUGIN_H */
