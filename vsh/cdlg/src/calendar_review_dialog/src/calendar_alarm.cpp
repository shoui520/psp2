/*
 * Sony CalendarCore CalendarAlarm, CalendarAlarmList, and CalendarStringList
 * (0x81021010..0x810217da).
 */
#include <std/string.h>
#include <rtc/rtc.h>
extern "C" {
#include <icalduration.h>
}

#include "calendar_core_types.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarAlarm, paf::allocator<CalendarAlarm>)

CalendarAlarm::CalendarAlarm()
	: m_summary("")
	, m_description("")
	, m_attendee("")
	, m_action(kCalAlarmActionDisplay)
{
	m_trigger.duration.is_neg = 1;
	m_trigger.duration.days = 0;
	m_trigger.duration.weeks = 0;
	m_trigger.duration.hours = 0;
	m_trigger.duration.minutes = 0;
	m_trigger.duration.seconds = 0;
}

CalendarAlarm::~CalendarAlarm()
{
}

paf::string CalendarAlarm::GetActionString() const
{
	paf::string strAudio("AUDIO");
	paf::string strDisplay("DISPLAY");
	paf::string strEmail("EMAIL");
	paf::string strProcedure("PROCEDURE");
	paf::string result("");

	switch (m_action) {
	case kCalAlarmActionAudio:
		result = strAudio;
		break;
	case kCalAlarmActionDisplay:
		result = strDisplay;
		break;
	case kCalAlarmActionEmail:
		result = strEmail;
		break;
	case kCalAlarmActionProcedure:
		result = strProcedure;
		break;
	default:
		break;
	}
	return result;
}

bool CalendarAlarm::GetTriggerString(paf::string &outStr) const
{
	const char *str = icaldurationtype_as_ical_string(m_trigger.duration);
	size_t len = 0;
	if (str != NULL)
		len = sce_paf_strlen(str);
	outStr.assign(str, len);
	return !outStr.empty();
}

bool CalendarAlarm::ApplyDuration(paf::rtc::DateTime &inOutDt,
				  const struct icaldurationtype &dur, bool convertToLocal)
{
	paf::rtc::DateTime workDt = inOutDt;
	paf::rtc::Tick tick;

	if (convertToLocal)
		CalDateTimeConvertTz(inOutDt, 122, -1, workDt, -1);

	paf::rtc::ConvertDateTimeToTick(&workDt, &tick);

	int sign = (dur.is_neg != 0) ? -1 : 1;
	if (dur.weeks != 0)
		paf::rtc::TickAddWeeks(&tick, &tick, (int)dur.weeks * sign);
	if (dur.days != 0)
		paf::rtc::TickAddDays(&tick, &tick, (int)dur.days * sign);
	if (dur.hours != 0)
		paf::rtc::TickAddHours(&tick, &tick, (int)dur.hours * sign);
	if (dur.minutes != 0)
		paf::rtc::TickAddMinutes(&tick, &tick, (int64_t)dur.minutes * (int64_t)sign);
	if (dur.seconds != 0)
		paf::rtc::TickAddSeconds(&tick, &tick, (int64_t)dur.seconds * (int64_t)sign);

	paf::rtc::ConvertTickToDateTime(&tick, &inOutDt, NULL);
	return true;
}

bool CalendarAlarm::CalcTriggerDateTime(paf::rtc::DateTime &inOutDt, bool convertToLocal) const
{
	struct icaldurationtype dur = m_trigger.duration;
	return ApplyDuration(inOutDt, dur, convertToLocal);
}

CalendarAlarmList::CalendarAlarmList()
	: m_list()
{
}

CalendarAlarmList::~CalendarAlarmList()
{
}

#ifndef CALENDAR_BG_BUILD
int CalendarAlarmList::GetCount() const
{
	return (int)m_list.size();
}
#endif

bool CalendarAlarmList::GetAt(int index, CalendarAlarm &outAlarm) const
{
	if (index < 0 || (size_t)index >= m_list.size())
		return false;
	outAlarm = m_list[index];
	return true;
}

int CalendarAlarmList::Add(const CalendarAlarm &alarm)
{
	m_list.push_back(alarm);
	return (int)m_list.size();
}

void CalendarAlarmList::Clear()
{
	m_list.clear();
}

int CalendarAlarmList::FindByTrigger(const paf::string &triggerStr) const
{
	paf::string curStr;
	for (size_t i = 0; i < m_list.size(); ++i) {
		if (m_list.at(i).GetTriggerString(curStr) && triggerStr == curStr)
			return (int)i;
	}
	return -1;
}

template paf::_vector_iterator<CalendarAlarm, paf::allocator<CalendarAlarm> >::~_vector_iterator();

CalendarStringList::CalendarStringList()
	: m_list()
{
}

CalendarStringList::~CalendarStringList()
{
}

int CalendarStringList::GetCount() const
{
	return (int)m_list.size();
}

int CalendarStringList::Add(const paf::string &str)
{
	m_list.push_back(str);
	return (int)m_list.size();
}

void CalendarStringList::Clear()
{
	m_list.clear();
}
