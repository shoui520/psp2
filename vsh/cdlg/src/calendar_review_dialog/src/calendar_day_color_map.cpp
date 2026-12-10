/*
 * Sony CalendarCore CalendarDayPrioritySet, CalendarDayColorMap, and
 * CalendarDayQueryParam (0x810bbe0e..0x810bc306).
 */
#include <std/algorithm>
#include <std/map>
#include <std/vector>

#include "calendar_schedule_dao.h"

/* ============================================================================
 * CalendarDayPrioritySet (0x810bbe0e..0x810bbec2, vtable 0x8112C320)
 * ============================================================================ */

/* 0x810bbe42 */
CalendarDayPrioritySet::CalendarDayPrioritySet()
{
	m_calendarByPriority.clear();
}

/* 0x810bbe0e / 0x810bbe8a */
CalendarDayPrioritySet::~CalendarDayPrioritySet()
{
	m_calendarByPriority.clear();
}

/* ============================================================================
 * CalendarDayColorMap (0x810bbec2..0x810bc120)
 * ============================================================================ */

CalendarDayColorMap::CalendarDayColorMap()
{
}

CalendarDayColorMap::~CalendarDayColorMap()
{
}

/* 0x810bbec2 */
void CalendarDayColorMap::AddDayCalendar(const paf::datetime::DateTime &day,
					 int64_t calendarId)
{
	paf::datetime::DateTime key(day.m_year, day.m_month, day.m_day, 0, 0, 0, 0);

	int64_t priority = 0;
	for (paf::vector<CalendarColorPriority>::iterator pit = m_priorities.begin();
	     pit != m_priorities.end(); ++pit) {
		if (pit->calendarId == calendarId) {
			priority = pit->sortOrder;
			break;
		}
	}

	paf::map<paf::datetime::DateTime, CalendarDayPrioritySet>::iterator it =
		m_dayCalendars.find(key);
	if (it == m_dayCalendars.end()) {
		CalendarDayPrioritySet prioSet;
		prioSet.m_calendarByPriority.insert(paf::pair<int64_t, int64_t>(priority, calendarId));
		m_dayCalendars.insert(
			paf::pair<paf::datetime::DateTime, CalendarDayPrioritySet>(key, prioSet));
	} else {
		it->second.m_calendarByPriority.insert(
			paf::pair<int64_t, int64_t>(priority, calendarId));
	}
}

/* 0x810bc064 */
void CalendarDayColorMap::AddDateRangeCalendar(const paf::datetime::DateTime &startDay,
					       const paf::datetime::DateTime &endDay,
					       int64_t calendarId)
{
	paf::datetime::DateTime cur(startDay.m_year, startDay.m_month, startDay.m_day, 0, 0, 0, 0);
	do {
		AddDayCalendar(cur, calendarId);
		cur = cur + paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
	} while (cur < endDay);
}

/* ============================================================================
 * CalendarDayQueryParam (0x810bc120..0x810bc306, vtable 0x8112C330)
 * ============================================================================ */

/* 0x810bc120 */
static bool CompareCalendarIdLess(int64_t a, int64_t b)
{
	return a < b;
}

/* 0x810bc13a / 0x810bc164 */
CalendarDayQueryParam::~CalendarDayQueryParam()
{
}

/* 0x810bc194 */
unsigned int CalendarDayQueryParam::GetCalendarCount() const
{
	return m_priorities.size();
}

/* 0x810bc19a */
void CalendarDayQueryParam::CopyPriorities(
	paf::vector<CalendarColorPriority> &outPriorities) const
{
	outPriorities = m_priorities;
}

/* 0x810bc1ea */
bool CalendarDayQueryParam::GetSortedCalendarIds(paf::vector<uint16_t> &outIds) const
{
	paf::vector<uint16_t> ids;
	for (unsigned int i = 0; i < m_priorities.size(); ++i) {
		ids.push_back(static_cast<uint16_t>(m_priorities[i].calendarId));
	}
	if (ids.empty())
		return false;

	paf::sort(ids.begin(), ids.end(), CompareCalendarIdLess);
	outIds = ids;
	return true;
}
