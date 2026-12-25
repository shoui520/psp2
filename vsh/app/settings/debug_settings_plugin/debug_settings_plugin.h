#ifndef VSH_APP_SETTINGS_DEBUG_SETTINGS_PLUGIN_H
#define VSH_APP_SETTINGS_DEBUG_SETTINGS_PLUGIN_H

#include <scetypes.h>
#include <std/vector>
#include <plugin.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <data_accessor.h>
#include <ui_manager.h>
#include <element.h>
#include "../common/widget_cast.h"

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
Element *SceSystemSettingsCore_15E54A2D(const char *elementId);
}

struct DebugMenuItemEntry {
	const char *name;
	bool isCategory;
};

class DebugPageBase {
public:
	DebugPageBase();
	virtual ~DebugPageBase();

	virtual void onStart(paf::Plugin *) {}
	virtual void onStop(paf::Plugin *) {}
	virtual bool onPageInit(const char *, SceInt32, paf::ui::Scene *) { return false; }
	virtual bool onPageActivate(const char *, SceInt32, paf::ui::Scene *) { return false; }
	virtual bool onPageDeactivate(const char *, SceInt32, paf::ui::Scene *) { return false; }
	virtual bool onCheckVisible(SceInt32 *, const char *, bool *) { return false; }
	virtual bool onGetValue(SceInt32 *, const char *, Element *) { return false; }
	virtual bool onPostCreate(SceInt32 *, const char *, paf::ui::Widget *) { return false; }
	virtual bool onSetValue(SceInt32 *, const char *, const char *, paf::ui::Widget *) { return false; }
	virtual bool onUpdateValue(SceInt32 *, const char *, const char *, paf::ui::Widget *) { return false; }
	virtual bool onPageEnd(const char *) { return false; }
};

void debugSettingsPluginInit(paf::Plugin *plugin);
void debugSettingsPluginStart(paf::Plugin *plugin);
void debugSettingsPluginStop(paf::Plugin *plugin);
void debugSettingsPluginExit(paf::Plugin *plugin);

void debugMenuFlagsInit(void);
bool isDebugMenuAllowed(SceInt32 mode);
bool isDebugIduMode(void);
bool isDebug3GModel(void);
#if FW_TYPE_TOOL
bool isDebugDevelopmentMode(void);
bool isDebugShowMode(void);
#endif

bool debugIsMenuVisible(const char *name);
bool debugIsModelSupported(const char *name);
bool debugIsComTestMenu(const char *name);
bool debugIsStoreMenu(const char *name);
void debugCollectMenuItems(paf::vector<DebugMenuItemEntry> *outList);

SceInt32 debugCheckMenuVisibility(SceInt32 *outErr, const char *elementId, bool *outVisible);
void debugShowProgressDialog(bool blockInput);
void debugCloseProgressDialog(void);
void debugShowMessageDialog(SceUInt32 msgHash);
void debugShowErrorDialog(SceInt32 errCode);
SceInt32 debugIpAddressTextFilter(wchar_t *outBuf, SceUInt32 *outLen,
				  const wchar_t *inBuf, SceUInt32 inLen);
#if FW_TYPE_TOOL
SceInt32 debugHexTextFilter(wchar_t *outBuf, SceUInt32 *outLen,
			    const wchar_t *inBuf, SceUInt32 inLen);
#endif
void debugAdjustButtonLayout(paf::ui::Widget *widget);
void debugShowError(SceInt32 err);

SceInt32 debugFormatExecute(SceInt32 type);
void debugFormatStart(SceInt32 type, void (*callback)(SceInt32));
void debugStartFormatWithProgress(SceInt32 type);

/* Sub-component helpers */
void debugCreateNatTraversalInfoWidget(paf::ui::Widget *parent);
void debugCreateSystemHardwareInfoWidget(paf::ui::Widget *parent);
bool debugAdClockIsEnabled(void);
SceInt32 debugAdClockReset(void);
#if FW_TYPE_TOOL
SceInt32 debugAdClockResetNetwork(void);
#endif
void debugAdClockCreateWidget(paf::ui::Widget *parent);
SceInt32 debugAdClockOnButton(bool isCancel);
SceInt32 debugLaunchDtcpipReset(void);
#if FW_TYPE_TOOL
SceInt32 debugApplyNetEmulation(void);
#endif

/* Page classes (instantiated directly in DebugSettingsManager::Init) */
/* the debug settings' pages, and what the settings ask of them */
class DebugSettingsManager {
public:
	static DebugSettingsManager *Instance();
	static void Destroy();
	void Init(paf::Plugin *plugin);
	void Term(paf::Plugin *plugin);
	void OnPageInit(const char *pageId, SceInt32 flags, paf::ui::Scene *scene);
	void OnPageActivate(const char *pageId, SceInt32 flags, paf::ui::Scene *scene);
	void OnPageDeactivate(const char *pageId, SceInt32 flags, paf::ui::Scene *scene);
	SceInt32 OnCheckVisible(const char *elementId, bool *outVisible);
	SceInt32 OnGetValue(const char *elementId, Element *element);
	SceInt32 OnPostCreate(const char *elementId, paf::ui::Widget *widget);
	SceInt32 OnSetValue(const char *elementId, const char *value, paf::ui::Widget *widget);
	SceInt32 OnUpdateValue(const char *elementId, const char *value, paf::ui::Widget *widget);
	void OnPageEnd(const char *pageId);

private:
	paf::vector<DebugPageBase *> m_pages;
	static DebugSettingsManager *s_instance;
};

#if FW_TYPE_CEX
class DebugDefaultPage : public DebugPageBase {
public:
	DebugDefaultPage();
	virtual ~DebugDefaultPage();
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};
#endif

class DebugNetworkPage : public DebugPageBase {
public:
	DebugNetworkPage();
	virtual ~DebugNetworkPage();
	virtual bool onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible);
	virtual bool onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual bool onUpdateValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugMobilePage : public DebugPageBase {
public:
	DebugMobilePage();
	virtual ~DebugMobilePage();
	virtual bool onPageInit(const char *pageId, SceInt32 mode, paf::ui::Scene *scene);
	virtual bool onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene);
	virtual bool onPageDeactivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene);
	virtual bool onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible);
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugNpPage : public DebugPageBase {
public:
	DebugNpPage();
	virtual ~DebugNpPage();
	virtual void onStart(paf::Plugin *plugin);
	virtual void onStop(paf::Plugin *plugin);
	virtual bool onPageInit(const char *pageId, SceInt32 mode, paf::ui::Scene *scene);
	virtual bool onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene);
	virtual bool onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible);
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual bool onUpdateValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugSystemPage : public DebugPageBase {
public:
	DebugSystemPage();
	virtual ~DebugSystemPage();
	virtual bool onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene);
	virtual bool onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible);
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual bool onUpdateValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugCoredumpSettingsPage : public DebugPageBase {
public:
	DebugCoredumpSettingsPage();
	virtual ~DebugCoredumpSettingsPage();
	virtual bool onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible);
	virtual bool onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual bool onUpdateValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugCoredumpListPage : public DebugPageBase {
public:
	DebugCoredumpListPage();
	virtual ~DebugCoredumpListPage();
	virtual bool onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene);
	virtual bool onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible);
	virtual bool onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);

private:
	void updateFooterButtons(void);
	void setItemChecked(SceInt32 index, bool checked);
	void showNoItemText(void);
	void setupFooter(void);
	void onLoadComplete(SceInt32 err);
	static void onLoadCompleteStatic(SceInt32 err, void *userData);
	static void onOpCompleteStatic(SceInt32 err, void *userData);
	static void onCheckBoxChanged(SceInt32 eventId, paf::ui::Handler *handler,
				      paf::ui::Event *ev, void *userData);

	paf::ui::Scene *m_scene;
	paf::string m_mode;
	bool m_selectAllMode;
};

class DebugBootParamPage : public DebugPageBase {
public:
	DebugBootParamPage();
	virtual ~DebugBootParamPage();
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugUpdatePage : public DebugPageBase {
public:
	DebugUpdatePage();
	virtual ~DebugUpdatePage();
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugGamePage : public DebugPageBase {
public:
	DebugGamePage();
	virtual ~DebugGamePage();
	virtual bool onPageInit(const char *pageId, SceInt32 mode, paf::ui::Scene *scene);
#if FW_TYPE_TOOL
	virtual bool onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene);
#endif
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual bool onUpdateValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual bool onPageEnd(const char *pageId);
};

class DebugVideoPage : public DebugPageBase {
public:
	DebugVideoPage();
	virtual ~DebugVideoPage();
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugLibgxmPage : public DebugPageBase {
public:
	DebugLibgxmPage();
	virtual ~DebugLibgxmPage();
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugDtcpipPage : public DebugPageBase {
public:
	DebugDtcpipPage();
	virtual ~DebugDtcpipPage();
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugLaunchAppPage : public DebugPageBase {
public:
	DebugLaunchAppPage();
	virtual ~DebugLaunchAppPage();
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

class DebugLocationPage : public DebugPageBase {
public:
	DebugLocationPage();
	virtual ~DebugLocationPage();
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onPageEnd(const char *pageId);
};

class DebugIduPage : public DebugPageBase {
public:
	DebugIduPage();
	virtual ~DebugIduPage();
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};

#if FW_TYPE_TOOL
class DebugActivationPage : public DebugPageBase {
public:
	DebugActivationPage();
	virtual ~DebugActivationPage();
	virtual bool onGetValue(SceInt32 *outErr, const char *elementId, Element *elem);
	virtual bool onSetValue(SceInt32 *outErr, const char *elementId, const char *value, paf::ui::Widget *widget);
};
#endif

#endif /* VSH_APP_SETTINGS_DEBUG_SETTINGS_PLUGIN_H */
