/*
 * Sony CalendarCore CalendarFriend and CalendarSchedule data models
 * (0x810217da..0x81022458).
 */
#include <std/string.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>

#include "calendar_core_types.h"
#include "cal_tz_const.h"

CalendarFriend::CalendarFriend()
	: m_friendId(0)
	, m_onlineId("")
{
}

CalendarFriend::~CalendarFriend()
{
}

CalendarSchedule::CalendarSchedule(paf::memory::HeapAllocator *heap)
	: m_dtStart()
	, m_dtEnd()
	, m_summary(heap)
	, m_uid(heap)
	, m_description(heap)
	, m_calendarId(1)
	, m_location(heap)
	, m_eventId(0)
	, m_resourceName(heap)
	, m_sequence(0)
	, m_etag(heap)
	, m_url(heap)
	, m_alarms()
	, m_titleId(heap)
	, m_productId(heap)
	, m_categoryId(heap)
	, m_contentId(heap)
	, m_favorite(false)
	, m_allDay(false)
	, m_dtStamp("")
	, m_daySpan(1)
	, m_hourSpan(0)
	, m_rrule(heap)
	, m_recurrenceId()
	, m_friends()
	, m_images()
	, m_exdates()
{
	m_alarms.Clear();
	m_exdates.Clear();
	m_friends.clear();
	m_images.clear();
	m_uid.Set("");
	m_rrule.Set("");
}

void CalendarSchedule::GetStartDateTime(paf::rtc::DateTime &outDt) const
{
	m_dtStart.GetDateTime(outDt);
}

void CalendarSchedule::GetEndDateTime(paf::rtc::DateTime &outDt) const
{
#ifdef CALENDAR_BG_BUILD
	CalParseCompactDateTime(m_dtEnd.m_str, outDt);
#else
	m_dtEnd.GetDateTime(outDt);
#endif
}

void CalendarSchedule::SetStartDateTime(const paf::string &str, int16_t tzIndex,
					int32_t tzOffset, int32_t summerOffset)
{
	m_dtStart.m_str = str;
	m_dtStart.m_tzIndex = tzIndex;
	int32_t resolvedOffset = tzOffset;
	if (tzOffset == -1) {
		int32_t offset = -1;
		paf::rtc::DateTime dt;
		m_dtStart.GetDateTime(dt);
		CalGetTzOffsetForDate(tzIndex, dt, &offset);
		resolvedOffset = offset;
	}
	m_dtStart.m_tzOffset = resolvedOffset;
	m_dtStart.m_summerOffset = summerOffset;
}

void CalendarSchedule::SetEndDateTime(const paf::string &str, int16_t tzIndex,
				      int32_t tzOffset, int32_t summerOffset)
{
	m_dtEnd.m_str = str;
	m_dtEnd.m_tzIndex = tzIndex;
	int32_t resolvedOffset = tzOffset;
	if (tzOffset == -1) {
		int32_t offset = -1;
		paf::rtc::DateTime dt;
		m_dtEnd.GetDateTime(dt);
		CalGetTzOffsetForDate(tzIndex, dt, &offset);
		resolvedOffset = offset;
	}
	m_dtEnd.m_tzOffset = resolvedOffset;
	m_dtEnd.m_summerOffset = summerOffset;
}

CalendarDateTime *CalendarSchedule::GetRecurrenceId()
{
	return &m_recurrenceId;
}

void CalendarSchedule::SetRecurrenceId(const paf::string &str, int16_t tzIndex,
				       int32_t tzOffset, int32_t summerOffset)
{
	m_recurrenceId.m_str = str;
	m_recurrenceId.m_tzIndex = tzIndex;
	int32_t resolvedOffset = tzOffset;
	if (tzOffset == -1) {
		int32_t offset = -1;
		paf::rtc::DateTime dt;
		m_recurrenceId.GetDateTime(dt);
		CalGetTzOffsetForDate(tzIndex, dt, &offset);
		resolvedOffset = offset;
	}
	m_recurrenceId.m_tzOffset = resolvedOffset;
	m_recurrenceId.m_summerOffset = summerOffset;
}

int32_t CalendarSchedule::GetStartTzOffset() const
{
	return m_dtStart.m_tzOffset;
}

bool CalendarSchedule::GetAlarm(int index, CalendarAlarm &outAlarm) const
{
	if (index < 0 || (unsigned int)index >= m_alarms.m_list.size())
		return false;
	outAlarm = m_alarms.m_list[index];
	return true;
}

int CalendarSchedule::GetAlarmCount() const
{
	return m_alarms.GetCount();
}

int CalendarSchedule::GetFriendCount() const
{
	return (int)m_friends.size();
}

bool CalendarSchedule::GetFriend(int index, CalendarFriend &outFriend) const
{
	if (index >= 0 && (size_t)index < m_friends.size()) {
		outFriend.m_friendId = m_friends[index].m_friendId;
		outFriend.m_onlineId = m_friends[index].m_onlineId;
		return true;
	}
	return false;
}

void CalendarSchedule::SetStartTzOffset(const int32_t &offset)
{
	m_dtStart.m_tzOffset = offset;
}

void CalendarSchedule::SetEndTzOffset(const int32_t &offset)
{
	m_dtEnd.m_tzOffset = offset;
}

void CalendarSchedule::UpdateHourSpan()
{
	paf::string endStr(m_dtEnd.m_str);
	paf::rtc::DateTime startDt;
	paf::rtc::DateTime endDt;
	paf::rtc::Tick startTick;
	paf::rtc::Tick endTick;

	CalParseCompactDateTime(m_dtStart.m_str, startDt);
	CalParseCompactDateTime(endStr, endDt);
	paf::rtc::ConvertDateTimeToTick(&startDt, &startTick);
	paf::rtc::ConvertDateTimeToTick(&endDt, &endTick);
	uint64_t diffSec = (endTick - startTick) / 1000000ULL;
	m_hourSpan = (uint16_t)(diffSec / 3600ULL);
	m_dtEnd.m_str = endStr;
}

void CalendarSchedule::UpdateDaySpan()
{
	paf::rtc::DateTime startDt;
	paf::rtc::DateTime endDt;
	paf::rtc::DateTime startMidnight;
	paf::rtc::DateTime endMidnight;
	paf::rtc::Tick startTick;
	paf::rtc::Tick endTick;

	CalParseCompactDateTime(m_dtStart.m_str, startDt);
	CalParseCompactDateTime(m_dtEnd.m_str, endDt);

	startMidnight.year = startDt.year;
	startMidnight.month = startDt.month;
	startMidnight.day = startDt.day;
	startMidnight.hour = 0;
	startMidnight.minute = 0;
	startMidnight.second = 0;
	startMidnight.microsecond = 0;

	endMidnight.year = endDt.year;
	endMidnight.month = endDt.month;
	endMidnight.day = endDt.day;
	endMidnight.hour = 0;
	endMidnight.minute = 0;
	endMidnight.second = 0;
	endMidnight.microsecond = 0;

	paf::rtc::ConvertDateTimeToTick(&startMidnight, &startTick);
	paf::rtc::ConvertDateTimeToTick(&endMidnight, &endTick);
	uint64_t diffDays = ((endTick - startTick) / 1000000ULL) / 86400ULL;
	uint16_t span = (uint16_t)diffDays;
	if (endDt.hour != 0 || endDt.minute != 0)
		span = (uint16_t)(diffDays + 1);
	m_daySpan = span;
}

void CalendarSchedule::NormalizeTimeZone(int16_t targetTz)
{
	m_allDay = (m_dtStart.m_str.size() == 8);
	if (targetTz == 123) {
		if (m_dtStart.m_tzIndex == 124) {
			UpdateDaySpan();
			UpdateHourSpan();
			CalConvertCalendarDateTimeTz(m_dtStart, 123);
			CalConvertCalendarDateTimeTz(m_dtEnd, 123);
			if (m_recurrenceId.m_str.size() != 0 && m_recurrenceId.m_str.size() != 8)
				CalConvertCalendarDateTimeTz(m_recurrenceId, targetTz);
			return;
		}
		UpdateDaySpan();
		UpdateHourSpan();
		return;
	}
	if (targetTz == -1) {
		UpdateDaySpan();
		UpdateHourSpan();
		CalConvertCalendarDateTimeTz(m_dtStart, -1);
		CalConvertCalendarDateTimeTz(m_dtEnd, -1);
		if (m_recurrenceId.m_str.size() != 0 && m_recurrenceId.m_str.size() != 8)
			CalConvertCalendarDateTimeTz(m_recurrenceId, targetTz);
		return;
	}
	if (targetTz == 122) {
		CalConvertCalendarDateTimeTz(m_dtStart, 122);
		CalConvertCalendarDateTimeTz(m_dtEnd, 122);
		if (m_recurrenceId.m_str.size() != 0 && m_recurrenceId.m_str.size() != 8)
			CalConvertCalendarDateTimeTz(m_recurrenceId, 122);
	} else {
		CalConvertCalendarDateTimeTz(m_dtStart, targetTz);
		CalConvertCalendarDateTimeTz(m_dtEnd, targetTz);
		if (m_recurrenceId.m_str.size() != 0 && m_recurrenceId.m_str.size() != 8)
			CalConvertCalendarDateTimeTz(m_recurrenceId, targetTz);
	}
	UpdateDaySpan();
	UpdateHourSpan();
}

bool CalendarSchedule::IsSupportedRRuleType(const struct icalrecurrencetype &rrule)
{
	bool supported = false;
	if (rrule.week_start == ICAL_MONDAY_WEEKDAY &&
	    rrule.interval == 1 &&
	    rrule.count == 0 &&
	    rrule.by_second[0] == ICAL_RECURRENCE_ARRAY_MAX &&
	    rrule.by_minute[0] == ICAL_RECURRENCE_ARRAY_MAX &&
	    rrule.by_hour[0] == ICAL_RECURRENCE_ARRAY_MAX &&
	    rrule.by_year_day[0] == ICAL_RECURRENCE_ARRAY_MAX &&
	    rrule.by_week_no[0] == ICAL_RECURRENCE_ARRAY_MAX &&
	    rrule.by_set_pos[0] == ICAL_RECURRENCE_ARRAY_MAX) {
		switch (rrule.freq) {
		case ICAL_DAILY_RECURRENCE:
		case ICAL_NO_RECURRENCE:
			supported = true;
			break;
		case ICAL_WEEKLY_RECURRENCE:
			supported = (rrule.by_day[1] == ICAL_RECURRENCE_ARRAY_MAX);
			break;
		case ICAL_MONTHLY_RECURRENCE:
			if (rrule.by_month_day[1] == ICAL_RECURRENCE_ARRAY_MAX)
				supported = (rrule.by_day[0] == ICAL_RECURRENCE_ARRAY_MAX);
			break;
		case ICAL_YEARLY_RECURRENCE:
			if (rrule.by_month[1] == ICAL_RECURRENCE_ARRAY_MAX)
				supported = (rrule.by_month_day[1] == ICAL_RECURRENCE_ARRAY_MAX);
			break;
		default:
			return supported;
		}
	}
	return supported;
}

bool CalendarSchedule::IsSupportedRecurrence() const
{
	bool supported = true;
	if (!m_rrule.IsEmpty()) {
		struct icalrecurrencetype rrule = icalrecurrencetype_from_string(m_rrule.Get());
		supported = IsSupportedRRuleType(rrule);
	}
	return supported;
}

bool CalendarSchedule::IsWithinTenDays() const
{
	paf::string dtStampCopy(m_dtStamp);
	paf::rtc::DateTime utcDt;
	paf::rtc::DateTime localDt;

	CalParseCompactDateTime(dtStampCopy, utcDt);
	CalDateTimeConvertTz(utcDt, -1, 122, localDt, -1);

	paf::datetime::DateTime nowDt = paf::datetime::DateTime::Now();

	paf::datetime::DateTime todayDate(nowDt.m_year, nowDt.m_month, nowDt.m_day, 0, 0, 0, 0);
	paf::datetime::DateTime stampDate(localDt.year, localDt.month, localDt.day, 0, 0, 0, 0);
	paf::datetime::DateTime tenDays(0, 0, 10, 0, 0, 0, 0);

	return todayDate < (stampDate + tenDays);
}

int CalendarSchedule::UpdateDtStamp()
{
	paf::string nowStr;
	int ret = CalGetCurrentUtcString(nowStr);
	if (ret == 0)
		m_dtStamp = nowStr;
	return ret;
}

bool CalendarSchedule::HasRecurrence() const
{
	bool hasRec = false;
	if (!m_rrule.IsEmpty()) {
		struct icalrecurrencetype rrule = icalrecurrencetype_from_string(m_rrule.Get());
		hasRec = (rrule.freq != ICAL_NO_RECURRENCE);
	}
	return hasRec;
}

bool CalendarSchedule::HasRecurrenceId() const
{
	return !m_recurrenceId.m_str.empty();
}

bool CalendarSchedule::IsMultiDay() const
{
	paf::rtc::DateTime startDt;
	paf::rtc::DateTime endDt;
	paf::rtc::DateTime startMidnight;
	paf::rtc::DateTime endMidnight;
	paf::rtc::Tick startTick;
	paf::rtc::Tick endTick;

	CalParseCompactDateTime(m_dtStart.m_str, startDt);
	CalParseCompactDateTime(m_dtEnd.m_str, endDt);

	startMidnight.year = startDt.year;
	startMidnight.month = startDt.month;
	startMidnight.day = startDt.day;
	startMidnight.hour = 0;
	startMidnight.minute = 0;
	startMidnight.second = 0;
	startMidnight.microsecond = 0;

	endMidnight.year = endDt.year;
	endMidnight.month = endDt.month;
	endMidnight.day = endDt.day;
	endMidnight.hour = 0;
	endMidnight.minute = 0;
	endMidnight.second = 0;
	endMidnight.microsecond = 0;

	paf::rtc::ConvertDateTimeToTick(&startMidnight, &startTick);
	paf::rtc::ConvertDateTimeToTick(&endMidnight, &endTick);
	uint64_t diffDays = ((endTick - startTick) / 1000000ULL) / 86400ULL;
	uint64_t span = (endDt.hour != 0 || endDt.minute != 0) ? (diffDays + 1) : diffDays;
	return span > 1;
}

int CalendarSchedule::GetRecurrenceFreq() const
{
	int freq = ICAL_NO_RECURRENCE;
	if (!m_rrule.IsEmpty()) {
		struct icalrecurrencetype rrule = icalrecurrencetype_from_string(m_rrule.Get());
		freq = rrule.freq;
	}
	return freq;
}
