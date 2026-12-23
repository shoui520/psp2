#include "quick_signup_model.h"
#include "quick_signup_internal.h"
#include <std/stdio.h>

using paf::IDParam;

static int32_t s_cachedCurrentYear = 0;
static wchar_t s_yearBuf[8];
static wchar_t s_monthBuf[4];
static wchar_t s_dayBuf[4];

static const int32_t s_daysInMonth[13] = {
	0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

void SignupYearField::SetRange(int32_t minYear, int32_t maxYear)
{
	if (minYear < 0) {
		minYear = s_cachedCurrentYear;
		if (minYear <= 0) {
			paf::rtc::DateTime date;
			int32_t result = QuickSignupPlugin::GetCurrentDateTime(&date);
			minYear = date.year;
			if (result >= 0)
				s_cachedCurrentYear = minYear;
		}
		minYear -= 20;
	}
	if (maxYear < 0) {
		maxYear = s_cachedCurrentYear;
		if (maxYear <= 0) {
			paf::rtc::DateTime date;
			int32_t result = QuickSignupPlugin::GetCurrentDateTime(&date);
			maxYear = date.year;
			if (result >= 0)
				s_cachedCurrentYear = maxYear;
		}
	}
	SpinFieldModel::SetRange(minYear, maxYear);
}

SignupYearField::SignupYearField(int32_t minYear, int32_t maxYear, int32_t value)
{
	m_min = m_max = 0;
	m_value = -1;
	SetRange(minYear, maxYear);
	SetValue(value);
}

const wchar_t *SignupYearField::FormatValue(int32_t value)
{
	if (value >= m_min && value <= m_max) {
		sce_paf_swprintf(s_yearBuf, 8, L"%d", value);
		return s_yearBuf;
	}
	return QuickSignupGetString(IDParam(RCO_STR_YEAR_PLACEHOLDER));
}

MonthField::MonthField(int32_t value)
{
	m_min = 1;
	m_max = 12;
	m_value = -1;
	SetValue(value);
}

const wchar_t *MonthField::FormatValue(int32_t value)
{
	if (value >= m_min && value <= m_max) {
		sce_paf_swprintf(s_monthBuf, 4, L"%d", value);
		return s_monthBuf;
	}
	return QuickSignupGetString(IDParam(RCO_STR_MONTH_PLACEHOLDER));
}

DayField::DayField(int32_t value)
{
	m_min = 1;
	m_max = 31;
	m_value = -1;
	SetValue(value);
}

const wchar_t *DayField::FormatValue(int32_t value)
{
	if (value >= m_min && value <= m_max) {
		sce_paf_swprintf(s_dayBuf, 4, L"%d", value);
		return s_dayBuf;
	}
	return QuickSignupGetString(IDParam(RCO_STR_DAY_PLACEHOLDER));
}

void SignupBirthDate::Validate(void)
{
	int32_t year = m_year.GetValue();
	int32_t month = m_month.GetValue();
	int32_t maxDay = 31;

	if (month > 0 && month <= 12) {
		if (month == 2) {
			maxDay = ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0) ? 29 : 28;
		} else {
			maxDay = s_daysInMonth[month];
		}
	}
	m_day.SetRange(m_day.m_min, maxDay);
}

void SignupBirthDate::CopyFrom(const SignupBirthDate &src)
{
	m_dateFormat = src.m_dateFormat;
	m_year.m_min = src.m_year.m_min;
	m_year.m_max = src.m_year.m_max;
	m_year.m_value = src.m_year.m_value;
	m_month.m_min = src.m_month.m_min;
	m_month.m_max = src.m_month.m_max;
	m_month.m_value = src.m_month.m_value;
	m_day.m_min = src.m_day.m_min;
	m_day.m_max = src.m_day.m_max;
	m_day.m_value = src.m_day.m_value;
	Validate();
}

void SignupBirthDate::SetRange(int32_t field, int32_t min, int32_t max)
{
	switch (field) {
	case 0:
		m_year.SetRange(min, max);
		break;
	case 1:
		m_month.SetRange(min, max);
		break;
	case 2:
		m_day.SetRange(min, max);
		break;
	}
	Validate();
}

int32_t QuickSignupCurrentYear()
{
	if (s_cachedCurrentYear > 0)
		return s_cachedCurrentYear;
	paf::rtc::DateTime date;
	int32_t result = QuickSignupPlugin::GetCurrentDateTime(&date);
	if (result >= 0)
		s_cachedCurrentYear = date.year;
	return date.year;
}
