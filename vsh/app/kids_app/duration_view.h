/*
 * The view of the play duration's restriction: none, a duration for every day, or one for each
 * day of the week. Names ours.
 */
#ifndef DURATION_VIEW_H
#define DURATION_VIEW_H

#include <stdint.h>
#include <plugin.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include "app_view.h"
#include "parental_control.h"

/* what the view tells its listeners, besides AppViewEvent */
enum DurationViewEvent {
	/* a duration is to be set, with its DurationTime */
	DURATION_VIEW_EVENT_SET_TIME = 4,
	DURATION_VIEW_EVENT_CHANGE_TODAY = 5
};

/* a duration, and the button that shows it */
class DurationTime {
public:
	int32_t hours;
	int32_t minutes;
	paf::ui::Button *button;
};

class DurationView : public AppView {
public:
	DurationView(paf::Plugin *plugin);
	virtual ~DurationView();

	virtual void Create(paf::ui::Widget *root);
	virtual void Destroy();
	virtual void OnCancel();
	virtual void OnOk();

	void SetMode(int32_t mode);
	int32_t GetDurationIndex(paf::ui::Button *button);
	void SetTime(const DurationTime &time);

	void OnChangeToday();
	void OnNoRestriction();
	void OnDaily();
	void OnByDay();
	void OnTimeButton(paf::ui::Button *button);

	paf::ui::ScrollView *m_scrollView;
	/* the modes, and the mark beside the one that is set */
	paf::ui::Button *m_noneButton;
	paf::ui::Button *m_dailyButton;
	paf::ui::Button *m_byDayButton;
	paf::ui::Button *m_changeButton;
	paf::ui::Plane *m_noneMark;
	paf::ui::Plane *m_dailyMark;
	paf::ui::Plane *m_byDayMark;
	paf::ui::Button *m_timeButtons[PARENTAL_CONTROL_DURATION_COUNT];
};

#endif
