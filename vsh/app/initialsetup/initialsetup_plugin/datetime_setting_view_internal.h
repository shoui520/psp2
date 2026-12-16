/*
 * initialsetup_plugin/datetime_setting_view_internal.h: internal classes shared between
 * datetime_setting_view.cpp and datetime_setting_layouts.cpp.
 */
#ifndef INITIALSETUP_DATETIME_SETTING_VIEW_INTERNAL_H
#define INITIALSETUP_DATETIME_SETTING_VIEW_INTERNAL_H

#define PAF_VECTOR_INLINE_DTOR
#include "initialsetup_plugin/initialsetup_plugin.h"

#include <graphics/surface/surface.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_item_spin.h>
#include <widget/w_num_spin.h>
#include <widget/w_plane.h>
#include <widget/w_spin_base.h>
#include <widget/w_text.h>

struct SpinBgConfig {
	paf::string centerTex;
	paf::string baseTex;
	paf::string highlightTex;
	paf::string shadowTex;
	float height;
};

extern const SpinBgConfig kSpinBgNormal;
extern const SpinBgConfig kSpinBgLow;

class SpinBgDecorator {
public:
	SpinBgDecorator(paf::Plugin *plugin, const SpinBgConfig &config);
	~SpinBgDecorator();

	void BuildBackground(paf::ui::Widget *parent, float totalWidth);
	float GetSpinHeight() const;
	void DecorateSpin(paf::ui::Widget *spin);

private:
	paf::Plugin *m_plugin;
	paf::string m_centerTex;
	paf::string m_baseTex;
	paf::string m_highlightTex;
	paf::string m_shadowTex;
	float m_height;
};

class DateTimeSettingImpl {
public:
	inline __attribute__((noinline)) DateTimeSettingImpl()
		: m_callback(NULL),
		  m_userdata(NULL),
		  m_plugin(NULL)
	{
	}
	virtual ~DateTimeSettingImpl() = 0;

	virtual void SetDefaultStrings(const paf::wstring &year, const paf::wstring &month,
				       const paf::wstring &day)
	{
		(void)year;
		(void)month;
		(void)day;
	}
	virtual int32_t ValidateParam(DateTimeSettingParam *param);
	virtual void InitLayoutParams(const DateTimeSettingParam &param) = 0;
	virtual void CreateSpinWidgets(const DateTimeSettingParam &param,
				       paf::vector<paf::ui::SpinBase *> *spins,
				       float spinHeight) = 0;
	virtual void CreateSeparatorTexts(paf::ui::Widget *parent,
					  paf::vector<paf::ui::Text *> *texts) = 0;
	virtual void CollectOrderedWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					   const paf::vector<paf::ui::Text *> &texts,
					   paf::vector<paf::ui::Widget *> *out) = 0;
	virtual void ApplyDate(const SceDateTime &dt) = 0;
	virtual void ApplyTime(const SceDateTime &dt) = 0;
	virtual int32_t ReadDate(SceDateTime *out) = 0;
	virtual int32_t ReadTime(SceDateTime *out) = 0;
	virtual void OnSpinEvent(int32_t eventId, paf::ui::Widget *widget, int32_t param) = 0;

	float CalcTotalWidth();
	void LayoutWidgets();
	void SetupTexts(const DateTimeSettingParam &param);
	void SetupSpins(const DateTimeSettingParam &param);
	void CreateSpinBg(const DateTimeSettingParam &param);
	int32_t Build(const DateTimeSettingParam &param);
	int32_t Cancel();
	bool IsBusy();
	void SetChangeCallback(DateTimeSettingView::ChangeCallback callback, void *userdata);
	void Focus();
	int32_t DaysInMonth(int16_t year, int16_t month);
	int32_t ValidateDateTime(const SceDateTime *dt);
	int32_t SetDateTime(const SceDateTime &dt);
	int32_t GetSelectedDateTime(SceDateTime *out);
	paf::ui::SpinBase *GetSpin(uint32_t index);
	void NotifyChanged();
	static void SpinEventHandler(int32_t eventId, paf::ui::Handler *widget,
				     paf::ui::Event *event, void *userdata);

protected:
	paf::vector<paf::ui::SpinBase *> m_spins;
	paf::vector<paf::ui::Text *> m_texts;
	DateTimeSettingView::ChangeCallback m_callback;
	void *m_userdata;
	paf::Plugin *m_plugin;
	paf::common::SharedPtr<SpinBgDecorator> m_spinBg;
};

class DateSettingImpl : public DateTimeSettingImpl {
public:
	DateSettingImpl();
	virtual ~DateSettingImpl();

	virtual void SetDefaultStrings(const paf::wstring &year, const paf::wstring &month,
				       const paf::wstring &day);
	virtual void InitLayoutParams(const DateTimeSettingParam &param);
	virtual void CreateSpinWidgets(const DateTimeSettingParam &param,
				       paf::vector<paf::ui::SpinBase *> *spins,
				       float spinHeight);
	virtual void CreateSeparatorTexts(paf::ui::Widget *parent,
					  paf::vector<paf::ui::Text *> *texts);
	virtual void CollectOrderedWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					   const paf::vector<paf::ui::Text *> &texts,
					   paf::vector<paf::ui::Widget *> *out);
	virtual void ApplyDate(const SceDateTime &dt);
	virtual void ApplyTime(const SceDateTime &dt)
	{
		(void)dt;
	}
	virtual int32_t ReadDate(SceDateTime *out);
	virtual int32_t ReadTime(SceDateTime *out)
	{
		(void)out;
		return 0;
	}
	virtual void OnSpinEvent(int32_t eventId, paf::ui::Widget *widget, int32_t param);

private:
	void CreateMarginTexts(paf::ui::Widget *parent, paf::vector<paf::ui::Text *> *texts);
	void CollectDateWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
				const paf::vector<paf::ui::Text *> &texts,
				paf::vector<paf::ui::Widget *> *out);

	int32_t m_dateFormat;
	int16_t m_minYear;
	int16_t m_maxYear;
};

class DateTimeFullImpl : public DateTimeSettingImpl {
public:
	DateTimeFullImpl();
	virtual ~DateTimeFullImpl();

	virtual int32_t ValidateParam(DateTimeSettingParam *param);
	virtual void InitLayoutParams(const DateTimeSettingParam &param);
	virtual void CreateSpinWidgets(const DateTimeSettingParam &param,
				       paf::vector<paf::ui::SpinBase *> *spins,
				       float spinHeight);
	virtual void CreateSeparatorTexts(paf::ui::Widget *parent,
					  paf::vector<paf::ui::Text *> *texts);
	virtual void CollectOrderedWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					   const paf::vector<paf::ui::Text *> &texts,
					   paf::vector<paf::ui::Widget *> *out);
	virtual void ApplyDate(const SceDateTime &dt);
	virtual void ApplyTime(const SceDateTime &dt);
	virtual int32_t ReadDate(SceDateTime *out);
	virtual int32_t ReadTime(SceDateTime *out);
	virtual void OnSpinEvent(int32_t eventId, paf::ui::Widget *widget, int32_t param);

private:
	void CreateMarginTexts(paf::ui::Widget *parent, paf::vector<paf::ui::Text *> *texts);
	void CollectTimeWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
				const paf::vector<paf::ui::Text *> &texts,
				paf::vector<paf::ui::Widget *> *out);
	void CollectDateWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
				const paf::vector<paf::ui::Text *> &texts,
				paf::vector<paf::ui::Widget *> *out);

	int32_t m_dateFormat;
	int32_t m_timeFormat;
	int16_t m_minYear;
	int16_t m_maxYear;
};

class YearMonthSettingImpl : public DateTimeSettingImpl {
public:
	YearMonthSettingImpl();
	virtual ~YearMonthSettingImpl();

	virtual void InitLayoutParams(const DateTimeSettingParam &param);
	virtual void CreateSpinWidgets(const DateTimeSettingParam &param,
				       paf::vector<paf::ui::SpinBase *> *spins,
				       float spinHeight);
	virtual void CreateSeparatorTexts(paf::ui::Widget *parent,
					  paf::vector<paf::ui::Text *> *texts);
	virtual void CollectOrderedWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					   const paf::vector<paf::ui::Text *> &texts,
					   paf::vector<paf::ui::Widget *> *out);
	virtual void ApplyDate(const SceDateTime &dt);
	virtual void ApplyTime(const SceDateTime &dt)
	{
		(void)dt;
	}
	virtual int32_t ReadDate(SceDateTime *out);
	virtual int32_t ReadTime(SceDateTime *out)
	{
		(void)out;
		return 0;
	}
	virtual void OnSpinEvent(int32_t eventId, paf::ui::Widget *widget, int32_t param);

private:
	void CreateMarginTexts(paf::ui::Widget *parent, paf::vector<paf::ui::Text *> *texts);
	void CollectDateWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
				const paf::vector<paf::ui::Text *> &texts,
				paf::vector<paf::ui::Widget *> *out);

	int32_t m_dateFormat;
	int16_t m_minYear;
	int16_t m_maxYear;
};

#endif /* INITIALSETUP_DATETIME_SETTING_VIEW_INTERNAL_H */
