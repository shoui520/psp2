/*
 * The page about PlayStation Network. Names ours.
 */
#ifndef PSN_PAGE_H
#define PSN_PAGE_H

#include <stdint.h>
#include <plugin.h>
#include "app_page.h"
#include "psn_view.h"

class PsnPage : public AppPage {
public:
	PsnPage(paf::Plugin *plugin);
	virtual ~PsnPage();

	virtual int Open();
	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnDecide(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnButton(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	PsnView m_content;
};

#endif
