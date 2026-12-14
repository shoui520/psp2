/*
 * CalendarScheduleList: heap-backed vector of CalendarSchedule with
 * chronological start/end sorting (0x81007730..0x81008090).
 */
#include <stddef.h>
#include <std/algorithm>
#include <datetime/datetime.h>
#include <allocator/heap_allocator.h>
#include "cal_tz_const.h"
#include "calendar_review_dialog_plugin.h"

using namespace paf;

static bool compareSchedules(const CalendarSchedule &lhs, const CalendarSchedule &rhs)
{
	rtc::DateTime lhsStartRaw;
	rtc::DateTime rhsStartRaw;

	lhs.GetStartDateTime(lhsStartRaw);
	rhs.GetStartDateTime(rhsStartRaw);

	datetime::DateTime lhsStart(lhsStartRaw.year, lhsStartRaw.month, lhsStartRaw.day,
				    lhsStartRaw.hour, lhsStartRaw.minute, 0, 0);
	datetime::DateTime rhsStart(rhsStartRaw.year, rhsStartRaw.month, rhsStartRaw.day,
				    rhsStartRaw.hour, rhsStartRaw.minute, 0, 0);

	if (lhsStart.m_year == rhsStart.m_year &&
	    lhsStart.m_month == rhsStart.m_month &&
	    lhsStart.m_day == rhsStart.m_day &&
	    lhsStart.m_hour == rhsStart.m_hour &&
	    lhsStart.m_minute == rhsStart.m_minute &&
	    lhsStart.m_second == rhsStart.m_second &&
	    lhsStart.m_microsecond == rhsStart.m_microsecond) {
		rtc::DateTime lhsEndRaw;
		rtc::DateTime rhsEndRaw;

		lhs.GetEndDateTime(lhsEndRaw);
		rhs.GetEndDateTime(rhsEndRaw);

		datetime::DateTime lhsEnd(lhsEndRaw.year, lhsEndRaw.month, lhsEndRaw.day,
					  lhsEndRaw.hour, lhsEndRaw.minute, 0, 0);
		datetime::DateTime rhsEnd(rhsEndRaw.year, rhsEndRaw.month, rhsEndRaw.day,
					  rhsEndRaw.hour, rhsEndRaw.minute, 0, 0);
		return lhsEnd < rhsEnd;
	}

	return lhsStart < rhsStart;
}

CalendarScheduleList::~CalendarScheduleList()
{
}

int CalendarScheduleList::GetCount() const
{
	return (int)m_list.size();
}

const CalendarSchedule *CalendarScheduleList::GetAt(int index) const
{
	if ((unsigned int)index >= m_list.size())
		return NULL;
	return &m_list[(unsigned int)index];
}

void CalendarScheduleList::Add(const CalendarSchedule &schedule)
{
	m_list.push_back(schedule);
}

void CalendarScheduleList::Clear()
{
	m_list.clear();
}

void CalendarScheduleList::Sort()
{
	paf::sort(m_list.begin(), m_list.end(), compareSchedules);
}

template paf::_vector_iterator<CalendarSchedule, CalHeapAllocator<CalendarSchedule> >::~_vector_iterator();
