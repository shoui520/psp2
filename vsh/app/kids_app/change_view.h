/*
 * The view that lengthens or shortens today's play duration, by quarters of an hour. Names ours.
 */
#ifndef CHANGE_VIEW_H
#define CHANGE_VIEW_H

#include <stdint.h>
#include <plugin.h>
#include <datetime/datetime.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include "app_view.h"

class ChangeView : public AppView {
public:
	ChangeView(paf::Plugin *plugin);
	virtual ~ChangeView();

	virtual void Create(paf::ui::Widget *root);
	virtual void Destroy();
	virtual void OnCancel();
	virtual void OnOk();

	void Update();
	void FitText(paf::ui::Text *text);
	void OnShorten();
	void OnLengthen();

	paf::ui::Button *m_shortenButton;
	paf::ui::Button *m_lengthenButton;
	paf::ui::Text *m_remainingText;
	paf::ui::Text *m_changedText;
	/* in seconds: the most today can be lengthened, what is left of today, the change made here,
	   and the change there was */
	int32_t m_maxChange;
	int32_t m_remaining;
	int32_t m_change;
	int32_t m_previousChange;
	int32_t m_reserved;
	paf::datetime::DateTime m_today;
};

#endif
