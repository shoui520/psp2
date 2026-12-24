/*
 * The page of the main menu, which the passcode opens as well. Names ours.
 */
#ifndef MENU_PAGE_H
#define MENU_PAGE_H

#include <stdint.h>
#include <plugin.h>
#include "app_page.h"
#include "menu_view.h"

/* what the page tells its listeners: the menu's choice */
enum MenuPageEvent {
	MENU_PAGE_EVENT_FEATURES = 0,
	MENU_PAGE_EVENT_GAMES = 1,
	MENU_PAGE_EVENT_PSN = 2,
	MENU_PAGE_EVENT_DURATION = 3,
	MENU_PAGE_EVENT_PASSCODE = 4
};

class MenuPage : public AppPage {
public:
	MenuPage(paf::Plugin *plugin);
	virtual ~MenuPage();

	virtual int Open();
	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnDecide(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnButton(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	/* auth_plugin loaded, to change the passcode */
	void ChangePasscode();

	static void AuthPluginLoadedCB(paf::Plugin *plugin);
	static void AuthFinishedCB(int32_t result, void *userdata);

	MenuView m_menuView;
};

#endif
