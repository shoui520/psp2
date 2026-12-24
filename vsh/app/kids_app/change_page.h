/*
 * The page that changes today's play duration, for the launch command that asks for it alone. Names ours.
 */
#ifndef CHANGE_PAGE_H
#define CHANGE_PAGE_H

#include <stdint.h>
#include <plugin.h>
#include "app_page.h"
#include "change_view.h"

class ChangePage : public AppPage {
public:
	ChangePage(paf::Plugin *plugin);
	virtual ~ChangePage();

	virtual int Open();
	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnDecide(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnButton(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	ChangeView m_content;
};

#endif
