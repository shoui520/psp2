#include "Date.h"
#include <rtc.h>
#include <stddef.h>

IbisDate::IbisDate()
{
	SceDateTime time;
	if (sceRtcGetCurrentClock(&time, 0) == 0) {
		m_year = time.year;
		m_month = time.month;
		m_day = time.day;
		m_hour = time.hour;
		m_minute = time.minute;
		m_second = time.second;
	}
}

__attribute__((noinline)) void IbisDate::Parse(const char *str)
{
	int year = 0;
	while (*str) {
		if (*str < '0' || *str > '9') {
			++str;
			break;
		}
		year = year * 10 + (*str - '0');
		++str;
	}
	m_year = year;

	int month = 0;
	while (*str) {
		if (*str < '0' || *str > '9') {
			++str;
			break;
		}
		month = month * 10 + (*str - '0');
		++str;
	}
	m_month = month;

	int day = 0;
	while (*str) {
		if (*str < '0' || *str > '9') {
			++str;
			break;
		}
		day = day * 10 + (*str - '0');
		++str;
	}
	m_day = day;

	int hour = 0;
	while (*str) {
		if (*str < '0' || *str > '9') {
			++str;
			break;
		}
		hour = hour * 10 + (*str - '0');
		++str;
	}
	m_hour = hour;

	int minute = 0;
	while (*str) {
		if (*str < '0' || *str > '9') {
			++str;
			break;
		}
		minute = minute * 10 + (*str - '0');
		++str;
	}
	m_minute = minute;

	int second = 0;
	while (*str) {
		if (*str < '0' || *str > '9')
			break;
		second = second * 10 + (*str - '0');
		++str;
	}
	m_second = second;
}

IbisDate::IbisDate(const char *str)
{
	Parse(str);
}

IbisDate::IbisDate(const StringBase *str)
{
	Parse(str->GetString());
}

IbisDate::~IbisDate()
{
}

__attribute__((noinline)) StringBase *IbisDate::GetMonthName(int month) const
{
	switch (month) {
	case 1: return new StringBase("Jan");
	case 2: return new StringBase("Feb");
	case 3: return new StringBase("Mar");
	case 4: return new StringBase("Apr");
	case 5: return new StringBase("May");
	case 6: return new StringBase("Jun");
	case 7: return new StringBase("Jul");
	case 8: return new StringBase("Aug");
	case 9: return new StringBase("Sep");
	case 10: return new StringBase("Oct");
	case 11: return new StringBase("Nov");
	case 12: return new StringBase("Dec");
	default: return NULL;
	}
}

__attribute__((noinline)) StringBase *IbisDate::GetDayOfWeekName(int dayOfWeek) const
{
	switch (dayOfWeek) {
	case 0: return new StringBase("Sun");
	case 1: return new StringBase("Mon");
	case 2: return new StringBase("Tue");
	case 3: return new StringBase("Wed");
	case 4: return new StringBase("Thu");
	case 5: return new StringBase("Fri");
	case 6: return new StringBase("Sat");
	default: return NULL;
	}
}

StringBase *IbisDate::ToRfc2822String() const
{
	StringBase *out = new StringBase("");
	int dow = sceRtcGetDayOfWeek(m_year, m_month, m_day);
	StringBase *dowStr = GetDayOfWeekName(dow);
	out->Append(dowStr);
	if (dowStr)
		delete dowStr;
	out->Append(", ");

	StringBase *dayStr = StringBase::ValueOf(m_day);
	out->Append(dayStr);
	out->Append(" ");
	StringBase *monStr = GetMonthName(m_month);
	out->Append(monStr);
	if (monStr)
		delete monStr;
	out->Append(" ");
	if (dayStr)
		delete dayStr;

	StringBase *yearStr = StringBase::ValueOf(m_year);
	out->Append(yearStr);
	out->Append(" ");
	if (yearStr)
		delete yearStr;

	StringBase *hourStr = StringBase::ValueOf(m_hour);
	out->Append(hourStr);
	out->Append(":");
	if (hourStr)
		delete hourStr;

	StringBase *minStr = StringBase::ValueOf(m_minute);
	out->Append(minStr);
	out->Append(":");
	if (minStr)
		delete minStr;

	StringBase *secStr = StringBase::ValueOf(m_second);
	out->Append(secStr);
	if (secStr)
		delete secStr;

	out->Append(" ");
	out->Append("+0000");
	return out;
}

__attribute__((noinline)) StringBase *IbisDate::FormatDateTime(int year, int month, int day, int hour, int minute, int second) const
{
	StringBase *out = new StringBase("");

	StringBase *yearStr = StringBase::ValueOf(year);
	out->Append(yearStr);
	out->Append("-");
	if (month < 10)
		out->Append("0");
	if (yearStr)
		delete yearStr;

	StringBase *monStr = StringBase::ValueOf(month);
	out->Append(monStr);
	out->Append("-");
	if (day < 10)
		out->Append("0");
	if (monStr)
		delete monStr;

	StringBase *dayStr = StringBase::ValueOf(day);
	out->Append(dayStr);
	out->Append(" ");
	if (hour < 10)
		out->Append("0");
	if (dayStr)
		delete dayStr;

	StringBase *hourStr = StringBase::ValueOf(hour);
	out->Append(hourStr);
	out->Append(":");
	if (minute < 10)
		out->Append("0");
	if (hourStr)
		delete hourStr;

	StringBase *minStr = StringBase::ValueOf(minute);
	out->Append(minStr);
	out->Append(":");
	if (second < 10)
		out->Append("0");
	if (minStr)
		delete minStr;

	StringBase *secStr = StringBase::ValueOf(second);
	out->Append(secStr);
	if (secStr)
		delete secStr;

	return out;
}

StringBase *IbisDate::ToUtcString() const
{
	return FormatDateTime(m_year, m_month, m_day, m_hour, m_minute, m_second);
}

StringBase *IbisDate::ToLocalString() const
{
	SceDateTime time;
	SceRtcTick utcTick;
	SceRtcTick localTick;

	time.year = m_year;
	time.month = m_month;
	time.day = m_day;
	time.hour = m_hour;
	time.minute = m_minute;
	time.second = m_second;
	time.microsecond = 0;

	if (sceRtcGetTick(&time, &utcTick) != 0 ||
		sceRtcConvertUtcToLocalTime(&utcTick, &localTick) != 0 ||
		sceRtcSetTick(&time, &localTick) != 0)
		return new StringBase("");

	return FormatDateTime(time.year, time.month, time.day, time.hour, time.minute, time.second);
}
