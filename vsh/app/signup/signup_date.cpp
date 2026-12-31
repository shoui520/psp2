/*
 * signup_date.cpp: YearField, MonthField, DayField, and BirthDateModel
 * (0x8102be62..0x8102c4cc).
 */
#include <std/stdio.h>
#include <std/string>
#include <versatileparam/idparam.h>
#include "signup_models.h"
#include "signup_plugin.h"

using paf::IDParam;

static int32_t s_cachedCurrentYear = 0;
static wchar_t s_yearBuf[8];
static wchar_t s_monthBuf[4];
static wchar_t s_dayBuf[4];

static const int32_t s_daysInMonth[13] = {
	0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

#define RCO_MSG_YYYY	0x8622F99BU
#define RCO_MSG_MM	0x5C0F43EEU
#define RCO_MSG_DD	0xECDD4854U

SignupYearField::SignupYearField(int32_t minYear, int32_t maxYear, int32_t value)
{
	m_min = 0;
	m_max = 0;
	m_value = -1;
	if (minYear <= 0)
		minYear = 1900;
	if (maxYear <= 0) {
		int32_t current = s_cachedCurrentYear;
		if (current <= 0) {
			paf::rtc::DateTime date;
			int32_t ret = SignupPlugin::GetCurrentDateTime(&date);
			current = date.year;
			if (ret >= 0)
				s_cachedCurrentYear = current;
		}
		maxYear = current;
	}
	m_min = minYear;
	m_max = maxYear;
	if (m_value >= 0) {
		if (m_value < minYear)
			m_value = minYear;
		else if (m_value > maxYear)
			m_value = maxYear;
	}
	SignupSpinFieldModel *field = this;
	field->SetValue(value);
}

void SignupYearField::SetRange(int32_t minValue, int32_t maxValue)
{
	if (minValue <= 0)
		minValue = 1900;
	if (maxValue <= 0) {
		int32_t current = s_cachedCurrentYear;
		if (current <= 0) {
			paf::rtc::DateTime date;
			int32_t ret = SignupPlugin::GetCurrentDateTime(&date);
			current = date.year;
			if (ret >= 0)
				s_cachedCurrentYear = current;
		}
		maxValue = current;
	}
	m_min = minValue;
	m_max = maxValue;
	if (m_value >= 0) {
		if (m_value < minValue)
			m_value = minValue;
		else if (m_value > maxValue)
			m_value = maxValue;
	}
}

const wchar_t *SignupYearField::FormatValue(int32_t value)
{
	if (value >= m_min && value <= m_max) {
		sce_paf_swprintf(s_yearBuf, 8, L"%d", value);
		return s_yearBuf;
	}
	return SignupGetString(IDParam(RCO_MSG_YYYY));
}

SignupMonthField::SignupMonthField(int32_t value)
{
	m_min = 1;
	m_max = 12;
	m_value = -1;
	SignupSpinFieldModel *field = this;
	field->SetValue(value);
}

const wchar_t *SignupMonthField::FormatValue(int32_t value)
{
	if (value >= m_min && value <= m_max) {
		sce_paf_swprintf(s_monthBuf, 4, L"%d", value);
		return s_monthBuf;
	}
	return SignupGetString(IDParam(RCO_MSG_MM));
}

SignupDayField::SignupDayField(int32_t value)
{
	m_min = 1;
	m_max = 31;
	m_value = -1;
	SignupSpinFieldModel *field = this;
	field->SetValue(value);
}

const wchar_t *SignupDayField::FormatValue(int32_t value)
{
	if (value >= m_min && value <= m_max) {
		sce_paf_swprintf(s_dayBuf, 4, L"%d", value);
		return s_dayBuf;
	}
	return SignupGetString(IDParam(RCO_MSG_DD));
}

int32_t SignupBirthDateModel::Validate()
{
	SignupSpinFieldModel *yearField = &m_year;
	SignupSpinFieldModel *monthField = &m_month;
	int32_t year = yearField->GetValue();
	int32_t month = monthField->GetValue();
	int32_t maxDay;

	if (month > 0 && month <= 12) {
		if (month == 2) {
			if ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)
				maxDay = 29;
			else
				maxDay = 28;
		} else {
			maxDay = s_daysInMonth[month];
		}
	} else {
		maxDay = 31;
	}

	m_day.m_max = maxDay;
	if (m_day.m_value > maxDay)
		m_day.m_value = maxDay;

	m_status = (m_year.m_value >= 0 && m_month.m_value >= 0 && m_day.m_value >= 0) ? 1 : 2;
	m_error = 0;
	return 0;
}

void SignupBirthDateModel::SetField(int32_t fieldIndex, int32_t value)
{
	switch (fieldIndex) {
	case 0:
		if (value < m_year.m_min || value > m_year.m_max)
			value = -1;
		m_year.m_value = value;
		break;
	case 1:
		if (value < m_month.m_min || value > m_month.m_max)
			value = -1;
		m_month.m_value = value;
		break;
	case 2:
		if (value < m_day.m_min || value > m_day.m_max)
			value = -1;
		m_day.m_value = value;
		break;
	}
	Validate();
}

void SignupBirthDateModel::CopyFrom(const SignupBirthDateModel &src)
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

void SignupBirthDateModel::SetYear(int32_t value)
{
	SignupSpinFieldModel *year = &m_year;
	year->SetValue(value);
	Validate();
}

void SignupBirthDateModel::SetMonth(int32_t value)
{
	SignupSpinFieldModel *month = &m_month;
	month->SetValue(value);
	Validate();
}

void SignupBirthDateModel::SetDay(int32_t value)
{
	SignupSpinFieldModel *day = &m_day;
	day->SetValue(value);
	Validate();
}

void SignupBirthDateModel::SetRange(int32_t fieldIndex, int32_t minValue, int32_t maxValue)
{
	switch (fieldIndex) {
	case 0:
		if (minValue <= 0)
			minValue = 1900;
		if (maxValue <= 0) {
			int32_t current = s_cachedCurrentYear;
			if (current <= 0) {
				paf::rtc::DateTime date;
				int32_t ret = SignupPlugin::GetCurrentDateTime(&date);
				current = date.year;
				if (ret >= 0)
					s_cachedCurrentYear = current;
			}
			maxValue = current;
		}
		m_year.m_min = minValue;
		m_year.m_max = maxValue;
		if (m_year.m_value >= 0) {
			if (m_year.m_value < minValue)
				m_year.m_value = minValue;
			else if (m_year.m_value > maxValue)
				m_year.m_value = maxValue;
		}
		break;
	case 1:
		m_month.m_min = minValue;
		m_month.m_max = maxValue;
		if (m_month.m_value >= 0) {
			if (m_month.m_value < minValue)
				m_month.m_value = minValue;
			else if (m_month.m_value > maxValue)
				m_month.m_value = maxValue;
		}
		break;
	case 2:
		m_day.m_min = minValue;
		m_day.m_max = maxValue;
		if (m_day.m_value >= 0) {
			if (m_day.m_value < minValue)
				m_day.m_value = minValue;
			else if (m_day.m_value > maxValue)
				m_day.m_value = maxValue;
		}
		break;
	}
	Validate();
}

paf::wstring SignupBirthDateModel::Format() const
{
	const wchar_t *first;
	const wchar_t *second;
	const wchar_t *third;
	SignupSpinFieldModel *year = const_cast<SignupYearField *>(&m_year);
	SignupSpinFieldModel *month = const_cast<SignupMonthField *>(&m_month);
	SignupSpinFieldModel *day = const_cast<SignupDayField *>(&m_day);

	switch (m_dateFormat) {
	case 0:
		first = year->FormatValue(m_year.m_value);
		second = month->FormatValue(m_month.m_value);
		third = day->FormatValue(m_day.m_value);
		break;
	case 1:
		first = month->FormatValue(m_month.m_value);
		second = day->FormatValue(m_day.m_value);
		third = year->FormatValue(m_year.m_value);
		break;
	default:
		first = day->FormatValue(m_day.m_value);
		second = month->FormatValue(m_month.m_value);
		third = year->FormatValue(m_year.m_value);
		break;
	}

	wchar_t buf[16];
	sce_paf_swprintf(buf, 16, L"%s / %s / %s", first, second, third);
	return paf::wstring(buf);
}

void SignupBirthDateModel::SetError(int32_t errorCode)
{
	m_status = (errorCode < 0) ? 1 : 0;
	m_error = (errorCode == SIGNUP_ERR_NP_BIRTHDATE_INVALID) ? errorCode : 0;
}
