/*
 * The application's main page: the background behind the others, and the stack of the pages in
 * front of it. Names ours.
 */
#ifndef MAIN_PAGE_H
#define MAIN_PAGE_H

#include <stdint.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include "../common/src/page_wizard/page_wizard.h"
#include "../../cdlg/src/photoreview_dialog/src/event_dispatcher.h"
#include "app_page.h"
#include "change_page.h"
#include "duration_page.h"
#include "features_page.h"
#include "games_page.h"
#include "menu_page.h"
#include "psn_page.h"

class MainPage : public EventDispatcher, public PageBase, public EventListener {
public:
	MainPage(paf::Plugin *plugin);
	virtual ~MainPage();

	virtual int OnCreate();
	virtual int Open();
	virtual int Close();
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnDecide(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnButton(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);

	void PushPage(AppPage *page);
	void PopPage();
	void CloseAllPages();
	/* the command decides which pages are open */
	int32_t SetCommand(const paf::string &command);
	/* the menu's choice */
	void OnMenuEvent(int32_t event);
	void HideOptionButton(float time);
	void HideBackButton(float time);

	MenuPage m_menuPage;
	FeaturesPage m_featuresPage;
	GamesPage m_gamesPage;
	PsnPage m_psnPage;
	DurationPage m_durationPage;
	ChangePage m_changePage;
	paf::vector<AppPage *> m_stack;
};

#endif
