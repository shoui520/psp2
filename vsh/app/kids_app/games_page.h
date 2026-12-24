/*
 * The page of the content's parental control level. Names ours.
 */
#ifndef GAMES_PAGE_H
#define GAMES_PAGE_H

#include <stdint.h>
#include <plugin.h>
#include "app_page.h"
#include "games_view.h"

class GamesPage : public AppPage {
public:
	GamesPage(paf::Plugin *plugin);
	virtual ~GamesPage();

	virtual int Open();
	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnDecide(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnButton(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	GamesView m_content;
};

#endif
