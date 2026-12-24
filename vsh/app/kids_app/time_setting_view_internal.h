/*
 * What TimeSettingView shows its time with. Names ours.
 */
#ifndef TIME_SETTING_VIEW_INTERNAL_H
#define TIME_SETTING_VIEW_INTERNAL_H

#include <std/string>
#include <std/vector>
#include <widget/w_spin_base.h>
#include <widget/w_text.h>
#include "initialsetup_plugin/spin_bg_decorator.h"
#include "time_setting_view.h"

#define TIME_SETTING_ERROR_INVALID_PARAM	(-2)
#define TIME_SETTING_ERROR_NOT_BUILT		(-3)

class TimeSettingImpl {
public:
	typedef void (*ChangeCallback)(void *userdata);

	TimeSettingImpl();
	virtual ~TimeSettingImpl() = 0;

	virtual int32_t ValidateParam(TimeSettingParam *param);
	virtual void InitLayoutParams(const TimeSettingParam &param) = 0;
	virtual void CreateSpinWidgets(const TimeSettingParam &param,
				       paf::vector<paf::ui::SpinBase *> *spins,
				       float spinHeight) = 0;
	virtual void CreateSeparatorTexts(paf::ui::Widget *parent,
					  paf::vector<paf::ui::Text *> *texts) = 0;
	virtual void CollectOrderedWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					   const paf::vector<paf::ui::Text *> &texts,
					   paf::vector<paf::ui::Widget *> *widgets) = 0;
	virtual void ApplyTime(const SettingTime &time) = 0;
	virtual int32_t ReadTime(SettingTime *time) = 0;
	virtual void OnSpinEvent(int32_t type, paf::ui::Widget *widget, paf::ui::Event *event) = 0;

	float CalcTotalWidth();
	void LayoutWidgets();
	void SetupTexts(const TimeSettingParam &param);
	void SetupSpins(const TimeSettingParam &param);
	void CreateSpinBg(const TimeSettingParam &param);
	int32_t Build(const TimeSettingParam &param);
	int32_t Cancel();
	int32_t SetTime(const SettingTime &time);
	int32_t GetTime(SettingTime *time);
	paf::ui::SpinBase *GetSpin(uint32_t index);
	void NotifyChanged();

	static void SpinEventHandler(int32_t type, paf::ui::Handler *widget, paf::ui::Event *event,
				     void *userdata);

	paf::vector<paf::ui::SpinBase *> m_spins;
	paf::vector<paf::ui::Text *> m_texts;
	ChangeCallback m_callback;
	void *m_userdata;
	paf::Plugin *m_plugin;
	paf::common::SharedPtr<SpinBgDecorator> m_spinBg;
};

/* hours, and minutes by quarters */
class QuarterTimeSettingImpl : public TimeSettingImpl {
public:
	QuarterTimeSettingImpl();
	virtual ~QuarterTimeSettingImpl();

	virtual int32_t ValidateParam(TimeSettingParam *param);
	virtual void InitLayoutParams(const TimeSettingParam &param);
	virtual void CreateSpinWidgets(const TimeSettingParam &param,
				       paf::vector<paf::ui::SpinBase *> *spins, float spinHeight);
	virtual void CreateSeparatorTexts(paf::ui::Widget *parent,
					  paf::vector<paf::ui::Text *> *texts);
	virtual void CollectOrderedWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					   const paf::vector<paf::ui::Text *> &texts,
					   paf::vector<paf::ui::Widget *> *widgets);
	virtual void ApplyTime(const SettingTime &time);
	virtual int32_t ReadTime(SettingTime *time);
	virtual void OnSpinEvent(int32_t type, paf::ui::Widget *widget, paf::ui::Event *event);

	void CreateMarginTexts(paf::ui::Widget *parent, paf::vector<paf::ui::Text *> *texts);
	void CollectTimeWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
				const paf::vector<paf::ui::Text *> &texts,
				paf::vector<paf::ui::Widget *> *widgets);

	/* the minutes to choose from */
	paf::vector<paf::wstring> m_minutes;
};

#endif
