/*
 * The settings UI an application shows from its settings XML (the settings core's
 * ui_manager/ui_manager.cpp): the pages built from the XML's elements on the application's
 * plugin, driven through the interface app_settings_plugin.cpp sets on the plugin.
 *
 * Sony's class, method and callback names are not in any binary; the interface slot and
 * callback names follow ScePaf-RE's app_settings.h, the others are ours.
 */
#ifndef APP_SETTINGS_UI_MANAGER_H
#define APP_SETTINGS_UI_MANAGER_H

#include <stddef.h>
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <plugin.h>
#include <std/memory>
#include <std/string>
#include <widget/core/event.h>
#include "data_accessor.h"
#include "page_stack.h"
#include "settings_xml.h"

class Element;
class ElementWidgetFactory;
class ListItemWidgetFactory;

namespace paf {
namespace ui {
class Button;
class Handler;
class Widget;
}
namespace graph {
class Surface;
}
}

/* what the settings UI calls the application back with */
typedef void (*AppSettingsPageCallback)(const char *pageId, SceInt32 type, paf::ui::Scene *page);
typedef SceInt32 (*AppSettingsCheckVisibleCallback)(const char *elementId, bool *visible);
typedef SceInt32 (*AppSettingsPreCreateCallback)(const char *elementId, Element *element);
typedef SceInt32 (*AppSettingsPostCreateCallback)(const char *elementId, paf::ui::Widget *widget);
/* an element pressed or its value changed: 0 takes it; the widget pressed */
typedef SceInt32 (*AppSettingsPressCallback)(const char *elementId, const char *newValue,
					     paf::ui::Widget *widget);
typedef void (*AppSettingsTermCallback)(SceInt32 result);
typedef wchar_t *(*AppSettingsGetStringCallback)(const char *elementId);
/* the application's texture for the key (an empty pointer: the plugin's own texture of that id) */
typedef paf::intrusive_ptr<paf::graph::Surface> (*AppSettingsGetSurfaceCallback)(const char *key);

/* the callbacks the application passes to the interface's show */
struct AppSettingsInterfaceCallbacks {
	AppSettingsPageCallback onStartPageTransition;
	AppSettingsPageCallback onPageActivate;
	AppSettingsPageCallback onPageDeactivate;
	AppSettingsCheckVisibleCallback onCheckVisible;
	AppSettingsPreCreateCallback onPreCreate;
	AppSettingsPostCreateCallback onPostCreate;
	AppSettingsPressCallback onPress;
	AppSettingsPressCallback onPress2;
	AppSettingsTermCallback onTerm;
	AppSettingsGetStringCallback onGetString;
	AppSettingsGetSurfaceCallback onGetSurface;
};

/* the UI's copy: the application's callbacks around one the interface never sets */
struct UIManagerCallbacks {
	AppSettingsPageCallback onStartPageTransition;
	AppSettingsPageCallback onPageActivate;
	AppSettingsPageCallback onPageDeactivate;
	AppSettingsCheckVisibleCallback onCheckVisible;
	AppSettingsPreCreateCallback onPreCreate;
	AppSettingsPostCreateCallback onPostCreate;
	AppSettingsPressCallback onPress;
	AppSettingsPressCallback onPress2;
	void *notSetByInterface;	/* left NULL by show */
	AppSettingsTermCallback onTerm;
	AppSettingsGetStringCallback onGetString;
	AppSettingsGetSurfaceCallback onGetSurface;
};

/* a press on an element held while the auth plugin loads, handled again once it has (52 bytes;
   name ours) */
struct UIManagerHeldPress {
	UIManagerHeldPress(SceInt32 type, paf::ui::Handler *handler, const paf::ui::Event &event,
			   Element *element, bool held)
		: type(type), handler(handler), event(event), element(element), held(held)
	{
	}

	SceInt32 type;
	paf::ui::Handler *handler;
	paf::ui::Event event;
	Element *element;
	bool held;
};

#ifdef SYSTEM_SETTINGS_CORE
/* a stacked background page entry for system_settings_core (60 bytes; name ours) */
struct SettingsBgPage {
	SettingsBgPage(bool isSystem, paf::string title, paf::string pluginName = NULL,
		       const char *param = NULL, const char *bgPageId = NULL)
		: m_isSystem(isSystem), m_title(title), m_pluginName(pluginName), m_param(param),
		  m_bgPageId(bgPageId), m_priority(255), m_loadedPlugin(NULL)
	{
	}

	bool m_isSystem;
	paf::string m_title;
	paf::string m_pluginName;
	paf::string m_param;
	paf::string m_bgPageId;
	SceInt32 m_priority;
	paf::Plugin *m_loadedPlugin;
};

/* interface 1 of system_settings_main plugin (names ours) */
struct SystemSettingsMainInterface {
	SceInt32 (*loadPlugin)(const char *pluginName, const char *callerName,
			       void (*callback)(paf::Plugin *));
	paf::common::SharedPtr<paf::File> (*openXmlFile)(const char *name);
	UIManagerCallbacks *(*getCallbacks)(const char *pluginName);
	SceInt32 (*getMode)();
	void (*onCloseAll)();
	SceInt32 (*openPage)(const char *xmlName, const char *pageId);
	SceInt32 (*backToPage)(const char *pageId, bool animate);
};
#endif

/* the settings UI on the application's plugin: one, made by the plugin's init */
class UIManager {
public:
	UIManager();
	~UIManager();

	/* the UI's parser, page stack and page factories made on the plugin */
	int initialize(paf::Plugin *plugin);
	/* the plugin and the callbacks set, then initialize */
	int setup(paf::Plugin *plugin, UIManagerCallbacks *callbacks);
	/* everything initialize made deleted */
	int terminate();
	/* the settings XML parsed and its first page (or pageId) opened */
	int open(paf::common::SharedPtr<paf::File> xmlFile, const char *pageId, SceInt32 option);
	/* the page of the settings XML's list (the first without pageId) read and built on top */
	int openPage(paf::common::SharedPtr<paf::File> xmlFile, const char *pageId, SceInt32 option);
	/* the top page's widgets built and shown */
	int buildPage();
	/* the top page closed, the one below it shown again (quiet: its page callback not
	   called) */
	void popPage(bool quiet);
	/* a list item grayed out (a count of the callers that did) or shown again once the
	   count is back at 0 */
	int setItemEnabled(paf::ui::ListItem *item, bool enabled);
	/* an element's widget made in its list item (or, reload: its contents set again) */
	int createElementWidget(paf::ui::Widget *item, Element *element, Page *page, bool reload);
	/* the open pages and the settings background closed */
#ifdef SYSTEM_SETTINGS_CORE
	static void closeAllPages();
	void popBgPage();
	static SceUInt32 getBgPageCount();
	void pushBgPage(SettingsBgPage *bgPage);
	static SettingsBgPage *getBgPage(SceUInt32 index);
	void setOnBgPop(void (*callback)(UIManager *));
	static bool isSubMode();
	static bool isStandaloneMode();
	static void notifyCustomCallback(SceInt32 arg);
	static void focusDefaultWidget();
	static void setInfobarVisible(bool visible);
	static paf::ui::Scene *getBgPageRoot();
	SceInt32 openPage(const char *xmlName, const char *pageId, SceInt32 option);
	static SceInt32 open(const char *xmlName, const char *pageId, SceInt32 option);
#else
	int closeAllPages();
#endif
	/* an element enabled or disabled */
	int setElementEnabled(const char *elementId, bool enabled);
	/* the top page's content (and the one below's) sized to the space under its header, short
	   of the footer when it is shown */
	void fitPageContent(bool footerShown);
	/* the page's back button shown or hidden, the previous page's along with it; the button */
	paf::ui::Widget *setBackButtonVisible(paf::ui::Widget *page, bool visible, bool animate,
					      paf::ui::Widget *prevPage);
	/* the page's footer slid in or out, its list made room for it; the footer */
	paf::ui::Widget *setFooterVisible(paf::ui::Widget *page, bool visible, bool animate);
	/* the page's list view pushed on the page frame, faded in when the frame has an overlay */
	void pushPage(paf::ui::Widget *page, SceInt32 mode);
	/* the settings background page (pageId, or "settings_bg") opened, with the title; Sony's one
	   caller passes 150 as reserved, which the body never reads */
	int openBackground(const wchar_t *title, const char *pageId, SceInt32 reserved);
	/* a footer button made from the template in the footer, at the position, with the label */
	paf::ui::Button *createFooterButton(paf::ui::Widget *footer, const char *buttonId,
					    const paf::wstring *label, SceInt32 position);
#ifndef SYSTEM_SETTINGS_CORE
	/* never: the pages are closed one by one */
	static bool isClosing();
#endif
	/* the system's infobar is over the application (or its status cannot be read) */
	static bool isInfobarVisible();

	/* the interface's calls on the instance */
	static int backToPage(const char *pageId, bool animate);
	/* the element added to the top page after the one with the ID (NULL: at its end) */
	static int addElement(const char *afterId, Element *element);
	static int removeElement(const char *elementId);
	/* the element's widget made again (reload: only its contents set again) */
	static int reloadElement(const char *elementId, bool reload);
	static int enableElement(const char *elementId);
	static int disableElement(const char *elementId);
	/* the page's list made again (NULL: the top page's), the focus kept on what it was on */
	static int reloadPage(bool keepFocus, Page *page);
	/* every page's title and list made again, the focus kept on the top page's (keepFocus) and
	   on the ones below it */
	static int reloadPage2(bool keepFocus);
	static int setFooterButtonStatus(SceInt32 status, const char *buttonId);
	/* a button added to the top page's footer; NULL without a page or footer */
	static paf::ui::Button *addFooterButton(const char *buttonId, paf::wstring *label,
						SceInt32 position);
	static int showFooter();
	static int hideFooter();
	static int showBackButton();
	static int hideBackButton();
	static int editText(const char *elementId);
	/* the application told of the element's press or new value: its result, the element's
	   success message shown on 0, its error message (or a general one) on an error */
	int notifyPress(AppSettingsPressCallback callback, Element *element, paf::ui::Widget *widget,
			const char *value);

	/* the instance initialize set up; the interface's calls work on it */
	static UIManager *s_instance;

	paf::Plugin *m_plugin;
	UIManagerCallbacks *m_callbacks;
	PageStack *m_pageStack;
	SettingsXmlParser *m_parser;
	DataAccessor *m_dataAccessor;	/* the values the elements show */
	PageFrame *m_pageFrame;
	SceInt32 *m_inputLock;
#ifdef SYSTEM_SETTINGS_CORE
	paf::vector<SettingsBgPage *> m_bgPages;
	void (*m_onBgPop)(UIManager *);
#endif
	UIManagerHeldPress *m_heldPress;
	bool m_editing;		/* a text field is being edited */
	bool m_editEnded;	/* the edit ended while m_editing */
	SceInt32 m_popupHandle;
	SceInt32 m_dialogHandle;
	ElementWidgetFactory *m_itemFactory;
	ListItemWidgetFactory *m_listItemFactory;
};

#endif
