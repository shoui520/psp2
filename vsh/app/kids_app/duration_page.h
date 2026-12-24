/*
 * The page of the play durations: the list of the settings, and in front of it the view that
 * sets a duration or the one that changes today's. Names ours.
 */
#ifndef DURATION_PAGE_H
#define DURATION_PAGE_H

#include <stdint.h>
#include <plugin.h>
#include "app_page.h"
#include "change_view.h"
#include "duration_view.h"
#include "time_view.h"

class DurationPage : public AppPage {
public:
	DurationPage(paf::Plugin *plugin);
	virtual ~DurationPage();

	virtual int Open();
	virtual int Close();
	virtual void OnInit(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnDecide(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnButton(int32_t eventCode, paf::ui::Handler *handler, paf::ui::Event *event);
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	void OnChangeEvent(EventDispatcher *sender, int32_t event, void *arg);
	void OnTimeEvent(EventDispatcher *sender, int32_t event, void *arg);
	void OnDurationEvent(EventDispatcher *sender, int32_t event, void *arg);

	DurationView m_durationView;
	ChangeView m_changeView;
	TimeView m_timeView;
	/* the button of the duration the time view sets */
	paf::ui::Button *m_timeButton;
};

#endif
