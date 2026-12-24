/*
 * A page of the application: one of the resource's pages, with the view it shows. The view comes
 * and goes with animations once the page is there. Names ours.
 */
#ifndef APP_PAGE_H
#define APP_PAGE_H

#include <stdint.h>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include "../common/src/page_wizard/page_wizard.h"
#include "../../cdlg/src/photoreview_dialog/src/event_dispatcher.h"
#include "app_view.h"

/* what a page tells its listeners */
enum AppPageEvent {
	APP_PAGE_EVENT_CLOSE = 0
};

class AppPage : public EventDispatcher, public PageBase, public EventListener {
public:
	AppPage(paf::Plugin *plugin, const paf::IDParam &pageId,
		const paf::Plugin::PageOpenParam &openParam);
	virtual ~AppPage();

	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	/* the page's view sent the event */
	virtual void OnViewEvent(EventDispatcher *sender, int32_t event, void *arg);

	/* the page comes to the front, goes behind another, comes back, or goes */
	void Enter();
	void Leave();
	void Return();
	void Exit();

	AppView *m_view;
	/* Enter or Leave waits for the page's root */
	bool m_enterPending;
	bool m_leavePending;
};

#endif
