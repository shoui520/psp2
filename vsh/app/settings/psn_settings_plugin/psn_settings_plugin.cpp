/*
 * SceSettings psn_settings_plugin — plugin lifecycle & SettingsPluginCallbacks
 * (0x81065514..0x810655ba CEX).
 */
#include "psn_settings_internal.h"

static paf::Plugin *s_psnPlugin = NULL;

paf::Plugin *psnGetPlugin(void)
{
	return s_psnPlugin;
}

static void onPsnPageOpen(const char *pageId, SceInt32 mode, paf::ui::Widget *pageWidget)
{
	psnPageManagerOnPageOpen(pageId, mode, pageWidget);
}

static void onPsnPageActivate(const char *pageId, SceInt32 mode)
{
	psnPageManagerOnPageActivate(pageId, mode);
}

static void onPsnPageDeactivate(const char *pageId, SceInt32 mode)
{
	psnPageManagerOnPageDeactivate(pageId, mode);
}

static SceInt32 onPsnCheckVisible(const char *elementId, bool *visible)
{
	return psnPageManagerOnCheckVisible(elementId, visible);
}

static SceInt32 onPsnGetValue(const char *elementId, Element *elem)
{
	return psnPageManagerOnGetValue(elementId, elem);
}

static SceInt32 onPsnPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	return psnPageManagerOnPostCreate(elementId, widget);
}

static SceInt32 onPsnPress(const char *elementId, const char *value, paf::ui::Widget *widget)
{
	return psnPageManagerOnPress(elementId, value, widget);
}

static SceInt32 onPsnEvent(void *event)
{
	return psnPageManagerOnEvent(event);
}

static void onPsnDeactivateAll(PsnDeactivateCallback *cb)
{
	psnDeactivateAllSystems(cb);
}

static void onPsnActivatePsm(bool showWaitDialog, PsnDeactivateCallback *cb)
{
	psnBeginInitSequence(showWaitDialog, cb);
}

struct PsnPluginInterface {
	void (*onPageOpen)(const char *, SceInt32, paf::ui::Widget *);
	void (*onPageActivate)(const char *, SceInt32);
	void (*onPageDeactivate)(const char *, SceInt32);
	SceInt32 (*onCheckVisible)(const char *, bool *);
	SceInt32 (*onGetValue)(const char *, Element *);
	SceInt32 (*onPostCreate)(const char *, paf::ui::Widget *);
	SceInt32 (*onPress)(const char *, const char *, paf::ui::Widget *);
	SceInt32 (*onUpdateValue)(const char *, const char *, paf::ui::Widget *);
	SceInt32 (*onEvent)(void *);
	void (*onPageClose)(const char *);
	void (*onBackPressed)(void);
	void (*onCustomEvent)(SceInt32);
	void (*onDeactivateAll)(PsnDeactivateCallback *);
	void (*onActivatePsm)(bool, PsnDeactivateCallback *);
};

static PsnPluginInterface s_psnInterface = {
	onPsnPageOpen,
	onPsnPageActivate,
	onPsnPageDeactivate,
	onPsnCheckVisible,
	onPsnGetValue,
	onPsnPostCreate,
	onPsnPress,
	NULL,
	onPsnEvent,
	NULL,
	NULL,
	NULL,
	onPsnDeactivateAll,
	onPsnActivatePsm
};

void psnSettingsPluginInit(paf::Plugin *plugin)
{
	s_psnPlugin = plugin;
	plugin->SetInterface(1, &s_psnInterface);
	psnAccountManagerInit(plugin);
	psnPageManagerInit(plugin);
}

void psnSettingsPluginStart(paf::Plugin *)
{
	psnAccountManagerStart();
	psnPageManagerStart();
}

void psnSettingsPluginStop(paf::Plugin *)
{
	psnAccountManagerStop();
	psnPageManagerStop();
}

void psnSettingsPluginExit(paf::Plugin *)
{
	psnAccountManagerExit();
	psnPageManagerExit();
}
