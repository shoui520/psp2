/*
 * A time's spinners: its hours, and its minutes by quarters of an hour. After the setup's date and
 * time view (DateTimeSettingView). Names ours.
 */
#ifndef TIME_SETTING_VIEW_H
#define TIME_SETTING_VIEW_H

#include <stddef.h>
#include <stdint.h>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <widget/core/widget.h>

/* a time of a day */
class SettingTime {
public:
	SettingTime() : hour(0), minute(0), second(0), microsecond(0)
	{
	}

	SettingTime(int16_t hour_, int16_t minute_)
		: hour(hour_), minute(minute_), second(0), microsecond(0)
	{
	}

	int16_t hour;
	int16_t minute;
	int16_t second;
	int32_t microsecond;
};

/* the spinners' background: 294 or 230 pixels high */
enum TimeSettingHeight {
	TIME_SETTING_HEIGHT_NORMAL = 0,
	TIME_SETTING_HEIGHT_LOW = 1
};

enum TimeSettingShadow {
	TIME_SETTING_SHADOW_DEFAULT = 0,
	TIME_SETTING_SHADOW_DARK = 1
};

class TimeSettingParam {
public:
	TimeSettingParam();

	SettingTime time;
	int32_t height;		/* TimeSettingHeight */
	int32_t shadow;		/* TimeSettingShadow */
	paf::Plugin *plugin;
	paf::ui::Widget *parent;
};

class TimeSettingImpl;

class TimeSettingView {
public:
	TimeSettingView();
	~TimeSettingView();

	int32_t Build(const TimeSettingParam &param);
	int32_t Cancel();
	int32_t SetTime(const SettingTime &time);
	int32_t GetTime(SettingTime *time);

	paf::common::SharedPtr<TimeSettingImpl> m_impl;
};

#endif
