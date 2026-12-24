/*
 * The view a play duration is chosen in. Names ours.
 */
#ifndef TIME_VIEW_H
#define TIME_VIEW_H

#include <stdint.h>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <widget/core/widget.h>
#include "app_view.h"
#include "time_setting_view.h"

/* the time chosen (APP_VIEW_EVENT_OK's argument) */
class TimeViewResult {
public:
	int32_t hours;
	int32_t minutes;
};

class TimeView : public AppView {
public:
	TimeView(paf::Plugin *plugin);
	virtual ~TimeView();

	virtual void Create(paf::ui::Widget *root);
	virtual void Destroy();
	virtual void OnCancel();
	virtual void OnOk();

	void SetTime(int16_t hours, int16_t minutes);

	/* never set */
	int32_t m_reserved[8];
	paf::ui::Widget *m_plane;
	paf::common::SharedPtr<TimeSettingView> m_setting;
};

#endif
