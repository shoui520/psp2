/*
 * initialsetup_plugin/datetime_setting_view.cpp: date/time spinner view facade,
 * layout implementations (date-only, date+time, year+month), and spin background decorator
 * (0x8103c154..0x8104043c).
 */
#define PAF_VECTOR_INLINE_DTOR
#include "initialsetup_plugin/initialsetup_plugin.h"

#include <graphics/surface/surface.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_item_spin.h>
#include <widget/w_num_spin.h>
#include <widget/w_plane.h>
#include <widget/w_spin_base.h>
#include <widget/w_text.h>

static const paf::math::v4 s_darkTextColor(0.15f, 0.2f, 0.5f, 0.5f);

struct SpinBgConfig {
	paf::string centerTex;
	paf::string baseTex;
	paf::string highlightTex;
	paf::string shadowTex;
	float height;
};

static const SpinBgConfig kSpinBgNormal = {
	"tex_spin_center",
	"tex_spin_base",
	"tex_spin_line_highlight",
	"tex_spin_line_shadow",
	294.0f
};

static const SpinBgConfig kSpinBgLow = {
	"tex_spin_center",
	"tex_spin_base",
	"tex_spin_line_highlight_low",
	"tex_spin_line_shadow_low",
	230.0f
};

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

/* --- DateTimeSettingParam --- */

DateTimeSettingParam::DateTimeSettingParam()
	: mode(0),
	  flags(0),
	  showSeconds(0),
	  dateFormat(0),
	  timeFormat(0),
	  minYear(0),
	  maxYear(0),
	  plugin(NULL),
	  parentPlane(NULL)
{
	dateTime.year = 0;
	dateTime.month = 1;
	dateTime.day = 1;
	dateTime.hour = 0;
	dateTime.minute = 0;
	dateTime.second = 0;
	dateTime.microsecond = 0;
}

/* --- DateTimeSettingView --- */

DateTimeSettingView::DateTimeSettingView()
{
}

DateTimeSettingView::~DateTimeSettingView()
{
}

int32_t DateTimeSettingView::Build(const DateTimeSettingParam &param)
{
	switch (param.mode) {
	case 0:
		m_impl = paf::common::SharedPtr<DateTimeSettingImpl>(new DateTimeFullImpl());
		break;
	case 1:
		m_impl = paf::common::SharedPtr<DateTimeSettingImpl>(new DateSettingImpl());
		break;
	case 2:
		m_impl = paf::common::SharedPtr<DateTimeSettingImpl>(new YearMonthSettingImpl());
		break;
	default:
		break;
	}
	if (m_impl.get() != NULL)
		return m_impl->Build(param);
	return -2;
}

int32_t DateTimeSettingView::Cancel()
{
	if (m_impl.get() == NULL)
		return 0;
	m_impl->Cancel();
	m_impl.reset();
	return 0;
}

void DateTimeSettingView::SetChangeCallback(ChangeCallback callback, void *userdata)
{
	if (m_impl.get() != NULL)
		m_impl->SetChangeCallback(callback, userdata);
}

void DateTimeSettingView::Focus()
{
	if (m_impl.get() != NULL)
		m_impl->Focus();
}

int32_t DateTimeSettingView::SetDateTime(const SceDateTime &dt)
{
	if (m_impl.get() != NULL)
		return m_impl->SetDateTime(dt);
	return -3;
}

int32_t DateTimeSettingView::GetSelectedDateTime(SceDateTime *out)
{
	if (m_impl.get() != NULL)
		return m_impl->GetSelectedDateTime(out);
	return -3;
}

bool DateTimeSettingView::IsBusy()
{
	if (m_impl.get() != NULL)
		return m_impl->IsBusy();
	return false;
}

/* --- DateTimeSettingImpl --- */

DateTimeSettingImpl::~DateTimeSettingImpl()
{
}

float DateTimeSettingImpl::CalcTotalWidth()
{
	float total = 0.0f;
	for (paf::vector<paf::ui::SpinBase *>::iterator it = m_spins.begin();
	     it != m_spins.end(); ++it)
		total += (*it)->GetSize(paf::ui::Widget::GET_CURRENT)->extract_x();
	for (paf::vector<paf::ui::Text *>::iterator it = m_texts.begin();
	     it != m_texts.end(); ++it)
		total += (*it)->GetSize(paf::ui::Widget::GET_CURRENT)->extract_x();
	return total;
}

void DateTimeSettingImpl::LayoutWidgets()
{
	paf::vector<paf::ui::Widget *> widgets;
	CollectOrderedWidgets(m_spins, m_texts, &widgets);

	float x = CalcTotalWidth() * -0.5f;
	for (paf::vector<paf::ui::Widget *>::iterator it = widgets.begin();
	     it != widgets.end(); ++it) {
		paf::ui::Widget *w = *it;
		paf::math::v4 pos = w->GetPos(paf::ui::Widget::GET_CURRENT, NULL,
					      paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		pos.set_x(pos.extract_x() + x);
		w->SetPos(pos);
		x += w->GetSize(paf::ui::Widget::GET_CURRENT)->extract_x();
	}

	for (paf::vector<paf::ui::Widget *>::iterator it = widgets.begin();
	     it != widgets.end(); ++it) {
		paf::ui::Widget *w = *it;
		if (w->IsInherit(paf::ui::SpinBase::TypeName())) {
			w->SetFocus(NULL);
			break;
		}
	}
}

void DateTimeSettingImpl::SetupTexts(const DateTimeSettingParam &param)
{
	for (paf::vector<paf::ui::Text *>::iterator it = m_texts.begin();
	     it != m_texts.end(); ++it) {
		paf::ui::Text *text = *it;
		text->SetAlign(paf::ui::Widget::ALIGN_LEFT, 0, 0, NULL);
		text->SetLayoutAttribute((paf::graph::TextLayoutAttribute)0, (int32_t)1);
		scePafWidgetSetFontSize(text, 30.0f, (paf::graph::TextStyleAttribute)1, 0, 0);
		text->SetStyleAttribute((paf::graph::TextStyleAttribute)12, 0u, 0u, true);
		text->SetAdjustY(2);
		if (param.showSeconds == 1)
			text->SetStyleAttribute((paf::graph::TextStyleAttribute)3, 0u, 0u,
						s_darkTextColor);
	}
}

void DateTimeSettingImpl::SetupSpins(const DateTimeSettingParam &param)
{
	for (paf::vector<paf::ui::SpinBase *>::iterator it = m_spins.begin();
	     it != m_spins.end(); ++it) {
		paf::ui::SpinBase *spin = *it;
		spin->SetAlign(paf::ui::Widget::ALIGN_LEFT, 0, 0, NULL);
		ScePafWidget_176F3B21(spin, 0);
		spin->AddEventCallback(paf::ui::SpinBase::CB_VALUE_CHANGED, SpinEventHandler,
				       this);
		for (int32_t i = paf::ui::SpinBase::OBJ_DRUM;
		     i <= paf::ui::SpinBase::OBJ_DRUM_END; ++i) {
			paf::graph::TextObj *obj =
				static_cast<paf::graph::TextObj *>(spin->GetDrawObj(i));
			obj->SetStyleAttribute((paf::graph::TextStyleAttribute)12, 0, 0, true);
			obj->SetStyleAttribute((paf::graph::TextStyleAttribute)7, 0, 0, true);
			if (param.showSeconds == 1)
				obj->SetStyleAttribute((paf::graph::TextStyleAttribute)3, 0, 0,
						       s_darkTextColor);
		}
		m_spinBg->DecorateSpin(spin);
	}
}

void DateTimeSettingImpl::CreateSpinBg(const DateTimeSettingParam &param)
{
	switch (param.flags) {
	case 0:
		m_spinBg = paf::common::SharedPtr<SpinBgDecorator>(
			new SpinBgDecorator(param.plugin, kSpinBgNormal));
		break;
	case 1:
		m_spinBg = paf::common::SharedPtr<SpinBgDecorator>(
			new SpinBgDecorator(param.plugin, kSpinBgLow));
		break;
	default:
		break;
	}
}

int32_t DateTimeSettingImpl::Build(const DateTimeSettingParam &param)
{
	InitLayoutParams(param);
	CreateSpinBg(param);

	DateTimeSettingParam localParam = param;
	int32_t ret = ValidateParam(&localParam);
	if (ret != 0)
		return ret;

	m_plugin = localParam.plugin;
	float spinHeight = m_spinBg->GetSpinHeight();
	CreateSpinWidgets(localParam, &m_spins, spinHeight);
	SetupSpins(localParam);
	CreateSeparatorTexts(localParam.parentPlane, &m_texts);
	SetupTexts(localParam);
	m_spinBg->BuildBackground(localParam.parentPlane, CalcTotalWidth());
	LayoutWidgets();
	return 0;
}

int32_t DateTimeSettingImpl::Cancel()
{
	m_spins.clear();
	m_texts.clear();
	m_spinBg.reset();
	return 0;
}

bool DateTimeSettingImpl::IsBusy()
{
	for (paf::vector<paf::ui::SpinBase *>::iterator it = m_spins.begin();
	     it != m_spins.end(); ++it) {
		if ((*it)->m_state == paf::ui::SpinBase::STATE_TURNING)
			return true;
	}
	return false;
}

void DateTimeSettingImpl::SetChangeCallback(DateTimeSettingView::ChangeCallback callback,
					    void *userdata)
{
	m_callback = callback;
	m_userdata = userdata;
}

void DateTimeSettingImpl::Focus()
{
	paf::vector<paf::ui::Widget *> widgets;
	CollectOrderedWidgets(m_spins, m_texts, &widgets);
	for (paf::vector<paf::ui::Widget *>::iterator it = widgets.begin();
	     it != widgets.end(); ++it) {
		paf::ui::Widget *w = *it;
		if (w->IsInherit(paf::ui::SpinBase::TypeName())) {
			w->SetFocus(NULL);
			break;
		}
	}
}

int32_t DateTimeSettingImpl::DaysInMonth(int16_t year, int16_t month)
{
	if (month == 2) {
		if (year % 400 == 0)
			return 29;
		if (year % 100 == 0)
			return 28;
		if (year % 4 == 0)
			return 29;
		return 28;
	}
	if (month == 4 || month == 6 || month == 9 || month == 11)
		return 30;
	return 31;
}

int32_t DateTimeSettingImpl::ValidateDateTime(const SceDateTime *dt)
{
	if ((int16_t)dt->month < 1 || (int16_t)dt->month > 12)
		return -2;
	if ((int16_t)dt->day < 1)
		return -2;
	if ((int16_t)dt->day > DaysInMonth((int16_t)dt->year, (int16_t)dt->month))
		return -2;
	if ((int16_t)dt->hour < 0 || (int16_t)dt->hour > 23)
		return -2;
	if ((int16_t)dt->minute < 0 || (int16_t)dt->minute > 59)
		return -2;
	return 0;
}

int32_t DateTimeSettingImpl::SetDateTime(const SceDateTime &dt)
{
	SceDateTime local = dt;
	int32_t ret = ValidateDateTime(&local);
	if (ret == 0) {
		ApplyDate(local);
		ApplyTime(local);
		return 0;
	}
	return ret;
}

int32_t DateTimeSettingImpl::GetSelectedDateTime(SceDateTime *out)
{
	if (out == NULL)
		return -2;
	ReadDate(out);
	ReadTime(out);
	return 0;
}

int32_t DateTimeSettingImpl::ValidateParam(DateTimeSettingParam *param)
{
	if (param->parentPlane == NULL)
		return -2;
	int32_t ret = ValidateDateTime(&param->dateTime);
	if (ret != 0)
		return ret;
	if (param->dateFormat < 0 || param->dateFormat > 2)
		return -2;
	if (param->timeFormat < 0 || param->timeFormat > 2)
		return -2;
	if (param->minYear < 0 || param->maxYear < 0 || param->minYear > param->maxYear)
		return -2;
	return 0;
}

paf::ui::SpinBase *DateTimeSettingImpl::GetSpin(uint32_t index)
{
	if (index >= m_spins.size())
		return NULL;
	if (m_spins[index] != NULL &&
	    m_spins.at(index)->IsInherit(paf::ui::SpinBase::TypeName()))
		return m_spins.at(index);
	return NULL;
}

void DateTimeSettingImpl::NotifyChanged()
{
	if (m_callback != NULL)
		m_callback(m_userdata);
}

void DateTimeSettingImpl::SpinEventHandler(int32_t eventId, paf::ui::Handler *widget,
					   paf::ui::Event *event, void *userdata)
{
	DateTimeSettingImpl *self = static_cast<DateTimeSettingImpl *>(userdata);
	if (self != NULL)
		self->OnSpinEvent(eventId, static_cast<paf::ui::Widget *>(widget),
				  reinterpret_cast<int32_t>(event));
}

/* --- DateSettingImpl --- */

DateSettingImpl::DateSettingImpl()
	: m_dateFormat(0),
	  m_minYear(0),
	  m_maxYear(0)
{
}

DateSettingImpl::~DateSettingImpl()
{
}

void DateSettingImpl::SetDefaultStrings(const paf::wstring &year, const paf::wstring &month,
					    const paf::wstring &day)
{
	if (!year.empty()) {
		paf::ui::SpinBase *spin = GetSpin(0);
		spin->SetString(year);
		spin->SetValue(-1);
	}
	if (!month.empty()) {
		paf::ui::SpinBase *spin = GetSpin(1);
		spin->SetString(month);
		spin->SetValue(-1);
	}
	if (!day.empty()) {
		paf::ui::SpinBase *spin = GetSpin(2);
		spin->SetString(day);
		spin->SetValue(-1);
	}
}

void DateSettingImpl::InitLayoutParams(const DateTimeSettingParam &param)
{
	m_dateFormat = param.dateFormat;
	m_minYear = param.minYear;
	m_maxYear = param.maxYear;
}

void DateSettingImpl::CreateSpinWidgets(const DateTimeSettingParam &param,
					paf::vector<paf::ui::SpinBase *> *spins,
					float spinHeight)
{
	paf::ui::NumSpin *yearSpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(yearSpin);
	yearSpin->SetName("spin_year");
	yearSpin->Create(param.minYear, param.maxYear, (int16_t)param.dateTime.year, true, -1);
	yearSpin->SetSize(paf::math::v4(194.0f, spinHeight, 0.0f, 0.0f));

	paf::ui::NumSpin *monthSpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(monthSpin);
	monthSpin->SetName("spin_month");
	monthSpin->Create(1, 12, (int16_t)param.dateTime.month, true, -1);
	monthSpin->SetSize(paf::math::v4(194.0f, spinHeight, 0.0f, 0.0f));

	paf::ui::NumSpin *daySpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(daySpin);
	daySpin->SetName("spin_day");
	int32_t maxDay = DaysInMonth((int16_t)param.dateTime.year, (int16_t)param.dateTime.month);
	daySpin->Create(1, maxDay, (int16_t)param.dateTime.day, true, -1);
	daySpin->SetSize(paf::math::v4(194.0f, spinHeight, 0.0f, 0.0f));
}

void DateSettingImpl::CreateMarginTexts(paf::ui::Widget *parent,
					paf::vector<paf::ui::Text *> *texts)
{
	paf::ui::Text *left = new paf::ui::Text(parent, NULL);
	texts->push_back(left);
	left->SetSize(paf::math::v4(6.0f, 54.0f, 0.0f, 0.0f));

	paf::ui::Text *right = new paf::ui::Text(parent, NULL);
	texts->push_back(right);
	right->SetSize(paf::math::v4(6.0f, 54.0f, 0.0f, 0.0f));
}

void DateSettingImpl::CreateSeparatorTexts(paf::ui::Widget *parent,
					   paf::vector<paf::ui::Text *> *texts)
{
	CreateMarginTexts(parent, texts);

	paf::ui::Text *sep1 = new paf::ui::Text(parent, NULL);
	texts->push_back(sep1);
	sep1->SetString(paf::wstring(L"/"));
	sep1->SetSize(paf::math::v4(34.0f, 54.0f, 0.0f, 0.0f));

	paf::ui::Text *sep2 = new paf::ui::Text(parent, NULL);
	texts->push_back(sep2);
	sep2->SetString(paf::wstring(L"/"));
	sep2->SetSize(paf::math::v4(34.0f, 54.0f, 0.0f, 0.0f));
}

void DateSettingImpl::CollectDateWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					 const paf::vector<paf::ui::Text *> &texts,
					 paf::vector<paf::ui::Widget *> *out)
{
	paf::ui::Widget *year = spins.at(0);
	paf::ui::Widget *month = spins.at(1);
	paf::ui::Widget *day = spins.at(2);
	paf::ui::Widget *sep1 = texts.at(2);
	paf::ui::Widget *sep2 = texts.at(3);

	if (m_dateFormat == 0) {
		out->push_back(year);
		out->push_back(sep1);
		out->push_back(month);
		out->push_back(sep2);
		out->push_back(day);
	} else if (m_dateFormat == 1) {
		out->push_back(day);
		out->push_back(sep1);
		out->push_back(month);
		out->push_back(sep2);
		out->push_back(year);
	} else if (m_dateFormat == 2) {
		out->push_back(month);
		out->push_back(sep1);
		out->push_back(day);
		out->push_back(sep2);
		out->push_back(year);
	}
}

void DateSettingImpl::CollectOrderedWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					    const paf::vector<paf::ui::Text *> &texts,
					    paf::vector<paf::ui::Widget *> *out)
{
	if (out == NULL)
		return;
	out->push_back(texts.at(0));
	CollectDateWidgets(spins, texts, out);
	out->push_back(texts.at(1));
}

void DateSettingImpl::ApplyDate(const SceDateTime &dt)
{
	GetSpin(0)->SetValue((int16_t)dt.year);
	GetSpin(1)->SetValue((int16_t)dt.month);
	GetSpin(2)->SetValue((int16_t)dt.day);
}

int32_t DateSettingImpl::ReadDate(SceDateTime *out)
{
	out->year = (uint16_t)GetSpin(0)->m_value;
	out->month = (uint16_t)GetSpin(1)->m_value;
	out->day = (uint16_t)GetSpin(2)->m_value;
	return 0;
}

void DateSettingImpl::OnSpinEvent(int32_t eventId, paf::ui::Widget *widget, int32_t param)
{
	(void)eventId;
	(void)param;
	paf::string name = widget->m_name.GetID();
	if (name == "spin_year") {
		if (GetSpin(1)->m_value == 2) {
			int16_t year = (int16_t)GetSpin(0)->m_value;
			int16_t month = (int16_t)GetSpin(1)->m_value;
			paf::ui::SpinBase *daySpin = GetSpin(2);
			int16_t day = (int16_t)daySpin->m_value;
			int32_t maxDay = DaysInMonth(year, month);
			if (day > maxDay)
				daySpin->SetValue(maxDay);
			daySpin->SetRange(1, maxDay);
		}
		NotifyChanged();
	} else if (name == "spin_month") {
		int16_t year = (int16_t)GetSpin(0)->m_value;
		int16_t month = (int16_t)GetSpin(1)->m_value;
		paf::ui::SpinBase *daySpin = GetSpin(2);
		int16_t day = (int16_t)daySpin->m_value;
		int32_t maxDay = DaysInMonth(year, month);
		if (day > maxDay)
			daySpin->SetValue(maxDay);
		daySpin->SetRange(1, maxDay);
		NotifyChanged();
	} else if (name == "spin_day") {
		NotifyChanged();
	}
}

/* --- DateTimeFullImpl --- */

DateTimeFullImpl::DateTimeFullImpl()
	: m_dateFormat(0),
	  m_timeFormat(0),
	  m_minYear(0),
	  m_maxYear(0)
{
}

DateTimeFullImpl::~DateTimeFullImpl()
{
}

void DateTimeFullImpl::InitLayoutParams(const DateTimeSettingParam &param)
{
	m_dateFormat = param.dateFormat;
	m_timeFormat = param.timeFormat;
	m_minYear = param.minYear;
	m_maxYear = param.maxYear;
}

int32_t DateTimeFullImpl::ValidateParam(DateTimeSettingParam *param)
{
	int32_t ret = DateTimeSettingImpl::ValidateParam(param);
	if (ret != 0)
		return ret;
	if ((int16_t)param->dateTime.year < m_minYear) {
		param->dateTime.year = (uint16_t)m_minYear;
		param->dateTime.month = 1;
		param->dateTime.day = 1;
		param->dateTime.hour = 0;
		param->dateTime.minute = 0;
		param->dateTime.second = 0;
		param->dateTime.microsecond = 0;
	}
	if ((int16_t)param->dateTime.year > m_maxYear) {
		param->dateTime.year = (uint16_t)m_maxYear;
		param->dateTime.month = 1;
		param->dateTime.day = 1;
		param->dateTime.hour = 0;
		param->dateTime.minute = 0;
		param->dateTime.second = 0;
		param->dateTime.microsecond = 0;
	}
	return 0;
}

void DateTimeFullImpl::CreateSpinWidgets(const DateTimeSettingParam &param,
					 paf::vector<paf::ui::SpinBase *> *spins,
					 float spinHeight)
{
	paf::ui::NumSpin *yearSpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(yearSpin);
	yearSpin->SetName("spin_year");
	yearSpin->Create(param.minYear, param.maxYear, (int16_t)param.dateTime.year, true, -1);
	yearSpin->SetSize(paf::math::v4(114.0f, spinHeight, 0.0f, 0.0f));

	paf::ui::NumSpin *monthSpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(monthSpin);
	monthSpin->SetName("spin_month");
	monthSpin->Create(1, 12, (int16_t)param.dateTime.month, true, -1);
	monthSpin->SetSize(paf::math::v4(80.0f, spinHeight, 0.0f, 0.0f));

	paf::ui::NumSpin *daySpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(daySpin);
	daySpin->SetName("spin_day");
	int32_t maxDay = DaysInMonth((int16_t)param.dateTime.year, (int16_t)param.dateTime.month);
	daySpin->Create(1, maxDay, (int16_t)param.dateTime.day, true, -1);
	daySpin->SetSize(paf::math::v4(80.0f, spinHeight, 0.0f, 0.0f));

	paf::ui::NumSpin *hourSpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(hourSpin);
	hourSpin->SetName("spin_hour");
	hourSpin->SetSize(paf::math::v4(80.0f, spinHeight, 0.0f, 0.0f));

	paf::ui::NumSpin *minuteSpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(minuteSpin);
	minuteSpin->SetName("spin_minute");
	minuteSpin->Create(0, 59, (int16_t)param.dateTime.minute, true, 0);
	minuteSpin->SetSize(paf::math::v4(80.0f, spinHeight, 0.0f, 0.0f));

	if (param.timeFormat == 0) {
		int16_t hour12 = (int16_t)param.dateTime.hour % 12;
		if (hour12 == 0)
			hour12 = 12;
		hourSpin->Create(1, 12, hour12, true, -1);

		paf::vector<paf::wstring> items;
		items.push_back(param.amText);
		items.push_back(param.pmText);
		int32_t ampm = ((int16_t)param.dateTime.hour >= 12) ? 1 : 0;

		paf::ui::ItemSpin *ampmSpin = new paf::ui::ItemSpin(param.parentPlane, NULL);
		spins->push_back(ampmSpin);
		ampmSpin->SetName("spin_ampm");
		ampmSpin->Create(items, ampm, false);
		ampmSpin->SetSize(paf::math::v4(80.0f, spinHeight, 0.0f, 0.0f));
	} else {
		hourSpin->Create(0, 23, (int16_t)param.dateTime.hour, true, -1);
	}
}

void DateTimeFullImpl::CreateMarginTexts(paf::ui::Widget *parent,
					 paf::vector<paf::ui::Text *> *texts)
{
	paf::ui::Text *left = new paf::ui::Text(parent, NULL);
	texts->push_back(left);
	left->SetSize(paf::math::v4(6.0f, 54.0f, 0.0f, 0.0f));

	paf::ui::Text *right = new paf::ui::Text(parent, NULL);
	texts->push_back(right);
	right->SetSize(paf::math::v4(6.0f, 54.0f, 0.0f, 0.0f));
}

void DateTimeFullImpl::CreateSeparatorTexts(paf::ui::Widget *parent,
					    paf::vector<paf::ui::Text *> *texts)
{
	CreateMarginTexts(parent, texts);

	paf::ui::Text *sep1 = new paf::ui::Text(parent, NULL);
	texts->push_back(sep1);
	sep1->SetString(paf::wstring(L"/"));
	sep1->SetSize(paf::math::v4(34.0f, 54.0f, 0.0f, 0.0f));

	paf::ui::Text *sep2 = new paf::ui::Text(parent, NULL);
	texts->push_back(sep2);
	sep2->SetString(paf::wstring(L"/"));
	sep2->SetSize(paf::math::v4(34.0f, 54.0f, 0.0f, 0.0f));

	paf::ui::Text *gap = new paf::ui::Text(parent, NULL);
	texts->push_back(gap);
	gap->SetSize(paf::math::v4(34.0f, 54.0f, 0.0f, 0.0f));

	paf::ui::Text *colon = new paf::ui::Text(parent, NULL);
	texts->push_back(colon);
	colon->SetString(paf::wstring(L":"));
	colon->SetSize(paf::math::v4(34.0f, 54.0f, 0.0f, 0.0f));

	if (m_timeFormat == 0) {
		paf::ui::Text *ampmGap = new paf::ui::Text(parent, NULL);
		texts->push_back(ampmGap);
		ampmGap->SetSize(paf::math::v4(2.0f, 54.0f, 0.0f, 0.0f));
	}
}

void DateTimeFullImpl::CollectTimeWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					  const paf::vector<paf::ui::Text *> &texts,
					  paf::vector<paf::ui::Widget *> *out)
{
	out->push_back(spins.at(3));
	out->push_back(texts.at(5));
	out->push_back(spins.at(4));
	if (m_timeFormat == 0) {
		out->push_back(texts.at(6));
		out->push_back(spins.at(5));
	}
}

void DateTimeFullImpl::CollectDateWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					  const paf::vector<paf::ui::Text *> &texts,
					  paf::vector<paf::ui::Widget *> *out)
{
	paf::ui::Widget *year = spins.at(0);
	paf::ui::Widget *month = spins.at(1);
	paf::ui::Widget *day = spins.at(2);
	paf::ui::Widget *sep1 = texts.at(2);
	paf::ui::Widget *sep2 = texts.at(3);

	if (m_dateFormat == 0) {
		out->push_back(year);
		out->push_back(sep1);
		out->push_back(month);
		out->push_back(sep2);
		out->push_back(day);
	} else if (m_dateFormat == 1) {
		out->push_back(day);
		out->push_back(sep1);
		out->push_back(month);
		out->push_back(sep2);
		out->push_back(year);
	} else if (m_dateFormat == 2) {
		out->push_back(month);
		out->push_back(sep1);
		out->push_back(day);
		out->push_back(sep2);
		out->push_back(year);
	}
}

void DateTimeFullImpl::CollectOrderedWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					     const paf::vector<paf::ui::Text *> &texts,
					     paf::vector<paf::ui::Widget *> *out)
{
	if (out == NULL)
		return;
	out->push_back(texts.at(0));
	CollectDateWidgets(spins, texts, out);
	out->push_back(texts.at(4));
	CollectTimeWidgets(spins, texts, out);
	out->push_back(texts.at(1));
}

void DateTimeFullImpl::ApplyDate(const SceDateTime &dt)
{
	int16_t year = (int16_t)dt.year;
	int16_t month = (int16_t)dt.month;
	int16_t day = (int16_t)dt.day;
	if (year < m_minYear) {
		year = m_minYear;
		month = 1;
		day = 1;
	}
	if (year > m_maxYear) {
		year = m_maxYear;
		month = 1;
		day = 1;
	}
	GetSpin(0)->SetValue(year);
	GetSpin(1)->SetValue(month);
	GetSpin(2)->SetValue(day);
}

void DateTimeFullImpl::ApplyTime(const SceDateTime &dt)
{
	paf::ui::SpinBase *hourSpin = GetSpin(3);
	if (m_timeFormat == 0) {
		int16_t hour12 = (int16_t)dt.hour % 12;
		if (hour12 == 0)
			hour12 = 12;
		hourSpin->SetValue(hour12);
	} else {
		hourSpin->SetValue((int16_t)dt.hour);
	}
	GetSpin(4)->SetValue((int16_t)dt.minute);
	if (m_timeFormat == 0)
		GetSpin(5)->SetValue(((int16_t)dt.hour >= 12) ? 1 : 0);
}

int32_t DateTimeFullImpl::ReadDate(SceDateTime *out)
{
	out->year = (uint16_t)GetSpin(0)->m_value;
	out->month = (uint16_t)GetSpin(1)->m_value;
	out->day = (uint16_t)GetSpin(2)->m_value;
	return 0;
}

int32_t DateTimeFullImpl::ReadTime(SceDateTime *out)
{
	int16_t hour = (int16_t)GetSpin(3)->m_value;
	if (m_timeFormat == 0) {
		int32_t ampm = GetSpin(5)->m_value;
		if (hour == 12)
			hour = 0;
		if (ampm == 1)
			hour = (int16_t)(hour + 12);
	}
	out->hour = (uint16_t)hour;
	out->minute = (uint16_t)GetSpin(4)->m_value;
	out->second = 0;
	out->microsecond = 0;
	return 0;
}

void DateTimeFullImpl::OnSpinEvent(int32_t eventId, paf::ui::Widget *widget, int32_t param)
{
	(void)eventId;
	(void)param;
	paf::string name = widget->m_name.GetID();
	if (name == "spin_year") {
		if (GetSpin(1)->m_value == 2) {
			int16_t year = (int16_t)GetSpin(0)->m_value;
			int16_t month = (int16_t)GetSpin(1)->m_value;
			paf::ui::SpinBase *daySpin = GetSpin(2);
			int16_t day = (int16_t)daySpin->m_value;
			int32_t maxDay = DaysInMonth(year, month);
			if (day > maxDay)
				daySpin->SetValue(maxDay);
			daySpin->SetRange(1, maxDay);
		}
		NotifyChanged();
	} else if (name == "spin_month") {
		int16_t year = (int16_t)GetSpin(0)->m_value;
		int16_t month = (int16_t)GetSpin(1)->m_value;
		paf::ui::SpinBase *daySpin = GetSpin(2);
		int16_t day = (int16_t)daySpin->m_value;
		int32_t maxDay = DaysInMonth(year, month);
		if (day > maxDay)
			daySpin->SetValue(maxDay);
		daySpin->SetRange(1, maxDay);
		NotifyChanged();
	} else if (name == "spin_day" || name == "spin_hour" || name == "spin_minute" ||
		   name == "spin_ampm") {
		NotifyChanged();
	}
}

/* --- YearMonthSettingImpl --- */

YearMonthSettingImpl::YearMonthSettingImpl()
	: m_dateFormat(0),
	  m_minYear(0),
	  m_maxYear(0)
{
}

YearMonthSettingImpl::~YearMonthSettingImpl()
{
}

void YearMonthSettingImpl::InitLayoutParams(const DateTimeSettingParam &param)
{
	m_dateFormat = param.dateFormat;
	m_minYear = param.minYear;
	m_maxYear = param.maxYear;
}

void YearMonthSettingImpl::CreateSpinWidgets(const DateTimeSettingParam &param,
					     paf::vector<paf::ui::SpinBase *> *spins,
					     float spinHeight)
{
	paf::ui::NumSpin *yearSpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(yearSpin);
	yearSpin->SetName("spin_year");
	yearSpin->Create(param.minYear, param.maxYear, (int16_t)param.dateTime.year, true, -1);
	yearSpin->SetSize(paf::math::v4(315.0f, spinHeight, 0.0f, 0.0f));

	paf::ui::NumSpin *monthSpin = new paf::ui::NumSpin(param.parentPlane, NULL);
	spins->push_back(monthSpin);
	monthSpin->SetName("spin_month");
	monthSpin->Create(1, 12, (int16_t)param.dateTime.month, true, -1);
	monthSpin->SetSize(paf::math::v4(315.0f, spinHeight, 0.0f, 0.0f));
}

void YearMonthSettingImpl::CreateMarginTexts(paf::ui::Widget *parent,
					     paf::vector<paf::ui::Text *> *texts)
{
	paf::ui::Text *left = new paf::ui::Text(parent, NULL);
	texts->push_back(left);
	left->SetSize(paf::math::v4(6.0f, 54.0f, 0.0f, 0.0f));

	paf::ui::Text *right = new paf::ui::Text(parent, NULL);
	texts->push_back(right);
	right->SetSize(paf::math::v4(6.0f, 54.0f, 0.0f, 0.0f));
}

void YearMonthSettingImpl::CreateSeparatorTexts(paf::ui::Widget *parent,
						paf::vector<paf::ui::Text *> *texts)
{
	CreateMarginTexts(parent, texts);

	paf::ui::Text *sep = new paf::ui::Text(parent, NULL);
	texts->push_back(sep);
	sep->SetString(paf::wstring(L"/"));
	sep->SetSize(paf::math::v4(34.0f, 54.0f, 0.0f, 0.0f));
}

void YearMonthSettingImpl::CollectDateWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
					      const paf::vector<paf::ui::Text *> &texts,
					      paf::vector<paf::ui::Widget *> *out)
{
	paf::ui::Widget *year = spins.at(0);
	paf::ui::Widget *month = spins.at(1);
	paf::ui::Widget *sep = texts.at(2);

	out->push_back(month);
	out->push_back(sep);
	out->push_back(year);
}

void YearMonthSettingImpl::CollectOrderedWidgets(const paf::vector<paf::ui::SpinBase *> &spins,
						 const paf::vector<paf::ui::Text *> &texts,
						 paf::vector<paf::ui::Widget *> *out)
{
	if (out == NULL)
		return;
	out->push_back(texts.at(0));
	CollectDateWidgets(spins, texts, out);
	out->push_back(texts.at(1));
}

void YearMonthSettingImpl::ApplyDate(const SceDateTime &dt)
{
	GetSpin(0)->SetValue((int16_t)dt.year);
	GetSpin(1)->SetValue((int16_t)dt.month);
}

int32_t YearMonthSettingImpl::ReadDate(SceDateTime *out)
{
	out->year = (uint16_t)GetSpin(0)->m_value;
	out->month = (uint16_t)GetSpin(1)->m_value;
	return 0;
}

void YearMonthSettingImpl::OnSpinEvent(int32_t eventId, paf::ui::Widget *widget, int32_t param)
{
	(void)eventId;
	(void)param;
	paf::string name = widget->m_name.GetID();
	if (name == "spin_year" || name == "spin_month")
		NotifyChanged();
}

/* --- SpinBgDecorator --- */

SpinBgDecorator::SpinBgDecorator(paf::Plugin *plugin, const SpinBgConfig &config)
	: m_plugin(plugin),
	  m_centerTex(config.centerTex),
	  m_baseTex(config.baseTex),
	  m_highlightTex(config.highlightTex),
	  m_shadowTex(config.shadowTex),
	  m_height(config.height)
{
}

SpinBgDecorator::~SpinBgDecorator()
{
}

void SpinBgDecorator::BuildBackground(paf::ui::Widget *parent, float totalWidth)
{
	paf::intrusive_ptr<paf::graph::Surface> centerSurf =
		m_plugin->GetTexture(paf::IDParam(m_centerTex));
	if (centerSurf.get() != NULL) {
		paf::ui::Plane *center = new paf::ui::Plane(parent, NULL);
		center->SetSize(paf::math::v4(totalWidth, 54.0f, 0.0f, 0.0f));
		center->SetTexture(centerSurf);
		center->m_hit_detect_mode = 3;
		center->m_hit_detect_b_mode = 3;
	}

	paf::intrusive_ptr<paf::graph::Surface> baseSurf =
		m_plugin->GetTexture(paf::IDParam(m_baseTex));
	if (baseSurf.get() != NULL) {
		paf::ui::Plane *base = new paf::ui::Plane(parent, NULL);
		base->SetSize(paf::math::v4(totalWidth, m_height, 0.0f, 0.0f));
		base->SetTexture(baseSurf);
		base->m_hit_detect_mode = 3;
		base->m_hit_detect_b_mode = 3;
	}
}

float SpinBgDecorator::GetSpinHeight() const
{
	return m_height - (float)((int32_t)m_height % 32);
}

void SpinBgDecorator::DecorateSpin(paf::ui::Widget *spin)
{
	float lineHeight = m_height - (float)((int32_t)m_height % 32);
	float spinWidth = spin->GetSize(paf::ui::Widget::GET_CURRENT)->extract_x();
	float leftX = spinWidth * -0.5f + 1.0f;
	float rightX = spinWidth * 0.5f - 1.0f;

	paf::intrusive_ptr<paf::graph::Surface> hiSurf =
		m_plugin->GetTexture(paf::IDParam(m_highlightTex));
	if (hiSurf.get() != NULL) {
		paf::ui::Plane *hi = new paf::ui::Plane(spin, NULL);
		hi->SetSize(paf::math::v4(2.0f, lineHeight, 0.0f, 0.0f));
		hi->SetPos(paf::math::v4(leftX, 0.0f, 0.0f, 0.0f));
		hi->SetTexture(hiSurf);
	}

	paf::intrusive_ptr<paf::graph::Surface> shSurf =
		m_plugin->GetTexture(paf::IDParam(m_shadowTex));
	if (shSurf.get() != NULL) {
		paf::ui::Plane *sh = new paf::ui::Plane(spin, NULL);
		sh->SetSize(paf::math::v4(2.0f, lineHeight, 0.0f, 0.0f));
		sh->SetPos(paf::math::v4(rightX, 0.0f, 0.0f, 0.0f));
		sh->SetTexture(shSurf);
	}
}
