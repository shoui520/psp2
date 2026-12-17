#pragma once

#include "StringBase.h"

class IbisDate {
public:
	IbisDate();
	explicit IbisDate(const char *str);
	explicit IbisDate(const StringBase *str);
	~IbisDate();

	void Parse(const char *str);
	StringBase *GetMonthName(int month) const;
	StringBase *GetDayOfWeekName(int dayOfWeek) const;
	StringBase *ToRfc2822String() const;
	StringBase *FormatDateTime(int year, int month, int day, int hour, int minute, int second) const;
	StringBase *ToUtcString() const;
	StringBase *ToLocalString() const;

	int m_year;
	int m_month;
	int m_day;
	int m_hour;
	int m_minute;
	int m_second;
};
