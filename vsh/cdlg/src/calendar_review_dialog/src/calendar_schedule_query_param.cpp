/*
 * Sony CalendarCore CalendarScheduleQuery helper methods
 * (0x810bf130..0x810bfd04).
 */
#include "calendar_schedule_dao.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

/* 0x810bf130 */
int CalendarScheduleQuery::ConvertRangeToLocal()
{
	paf::rtc::DateTime converted;
	if (CalDateTimeConvertTz(startDateTime, 122, -1, converted, -1) == 0)
		startDateTime = converted;

	int ret = CalDateTimeConvertTz(endDateTime, 122, -1, converted, -1);
	if (ret == 0)
		endDateTime = converted;
	return ret;
}

/* 0x810bf1a8 */
void CalendarScheduleQuery::AddFilterSchedule(const int32_t &mode,
					      const CalendarSchedule &src)
{
	CalendarSchedule entry(NULL);

	if (mode == 2) {
		paf::string uidStr(src.m_uid.Get());
		entry.m_uid.Set(uidStr.c_str());
	} else if (mode == 3) {
		paf::string uidStr(src.m_uid.Get());
		entry.m_uid.Set(uidStr.c_str());
		CalendarDateTime *recId = const_cast<CalendarSchedule &>(src).GetRecurrenceId();
		entry.SetRecurrenceId(recId->m_str, -1, -1, 0);
	} else {
		entry = src;
	}

	filterSchedules.push_back(entry);
}
