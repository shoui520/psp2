/*
 * initialsetup_plugin/datetime_setting_layouts.cpp: date-only, date+time, year+month
 * layout implementations and spin background decorator (0x8103d1d4..0x8104043c).
 */
#include "datetime_setting_view_internal.h"

const SpinBgConfig kSpinBgNormal = {
	"tex_spin_center",
	"tex_spin_base",
	"tex_spin_line_highlight",
	"tex_spin_line_shadow",
	294.0f
};

const SpinBgConfig kSpinBgLow = {
	"tex_spin_center",
	"tex_spin_base",
	"tex_spin_line_highlight_low",
	"tex_spin_line_shadow_low",
	230.0f
};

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
