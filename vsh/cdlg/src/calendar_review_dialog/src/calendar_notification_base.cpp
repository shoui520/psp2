/*
 * Sony CalendarCore NotificationCoreBase (0x810b3d86..0x810b42e4).
 */
#include "calendar_notif_types.h"
#include <kernel/libkernel.h>
#include <std/stdlib.h>

static const int kTriggerErrEventNotFound = static_cast<int>(0x80103620u);

/* 0x810b3d86 */
NotificationCoreBase::NotificationCoreBase()
{
}

/* 0x810b3d94 / 0x810b3da2 / 0x810b3db6 */
NotificationCoreBase::~NotificationCoreBase()
{
}

/* 0x810b3dc4 */
int NotificationCoreBase::Initialize()
{
	return 0;
}

/* 0x810b3dc8 */
int NotificationCoreBase::Terminate()
{
	if (m_provider != NULL) {
		m_provider->Terminate();
		delete m_provider;
		m_provider = NULL;
	}
	if (m_dao != NULL) {
		m_dao->Terminate();
		delete m_dao;
		m_dao = NULL;
	}
	return 0;
}

/* 0x810b3e00 */
int NotificationCoreBase::OnTriggerEvent(uint8_t eventId,
					 paf::vector<CalendarNotificationSummary> &outSummaries)
{
	int ret = ProcessTriggeredEvent(eventId, outSummaries);
	RefreshTimers(eventId);
	return ret;
}

/* 0x810b3e20 */
int NotificationCoreBase::RegisterNotification(const CalendarNotificationRecord &record)
{
	return DoInsert(record);
}

/* 0x810b3e2a */
int NotificationCoreBase::DeleteBySchedule(const paf::string &scheduleUid,
					   const paf::string &recurrenceId)
{
	return DoDeleteBySchedule(scheduleUid, recurrenceId);
}

/* 0x810b3e34 */
int NotificationCoreBase::UpdateNotification(const CalendarNotificationRecord &record)
{
	DoDeleteBySchedule(record.scheduleUid, record.recurrenceId);
	return DoInsert(record);
}

/* 0x810b3e52 */
int NotificationCoreBase::RefreshTimers(uint8_t /*flags*/)
{
	CleanupExpired();
	return RegisterUpcomingTimers();
}

/* 0x810b3e6c */
int NotificationCoreBase::DeleteByCalendarId(int64_t calendarId)
{
	return DoDeleteByCalendarId(calendarId);
}

/* 0x810b3e76 */
int NotificationCoreBase::SetCalendarAvailable(int64_t calendarId, bool available)
{
	return DoSetCalendarAvailable(calendarId, available);
}

/* 0x810b3e8a */
int NotificationCoreBase::DoInsert(const CalendarNotificationRecord & /*record*/)
{
	return 0;
}

/* 0x810b3e8e */
int NotificationCoreBase::DoDeleteBySchedule(const paf::string & /*scheduleUid*/,
					     const paf::string & /*recurrenceId*/)
{
	return 0;
}

/* 0x810b3e92 */
int NotificationCoreBase::DoDeleteByCalendarId(int64_t /*calendarId*/)
{
	return 0;
}

/* 0x810b3e96 */
int NotificationCoreBase::DoSetCalendarAvailable(int64_t /*calendarId*/, bool /*available*/)
{
	return 0;
}

/* 0x810b3e9a */
int NotificationCoreBase::RegisterOneTimeTrigger(uint8_t eventId,
						 const paf::rtc::DateTime &dt)
{
	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&dt, &tick);

	SceTriggerUtilEventParamOneTime param;
	sceClibMemset(&param, 0, sizeof(param));
	param.ver = 0x03100000u;

	paf::string titleId = GetTitleId();
	param.triggerTime = tick;
	param.wakeupFlag = 1;
	param.repeatFlag = 0;
	param.activeFlag = 1;

	int ret = 0;
	if (sceTriggerUtilRegisterTimeOfDayTimer(titleId.c_str(), &param, eventId, NULL, NULL) != 0) {
		sce_paf_printf_dummy();
		ret = 3;
	} else {
		sce_paf_printf_dummy();
	}
	return ret;
}

/* 0x810b3f36 */
int NotificationCoreBase::UnregisterOneTimeTrigger(uint8_t eventId)
{
	int err = sceTriggerUtilUnregisterTimeOfDayTimer(eventId, NULL, NULL);
	if (err != 0 && err != kTriggerErrEventNotFound) {
		sce_paf_printf_dummy();
		return 4;
	}
	sce_paf_printf_dummy();
	return 0;
}

/* 0x810b3f64 */
int NotificationCoreBase::CleanupExpired()
{
	return 0;
}

/* 0x810b3f68 */
int NotificationCoreBase::RegisterUpcomingTimers()
{
	paf::vector<paf::rtc::DateTime> times;
	times.reserve(4);
	int ret = QueryUpcomingTimes(times, 4);
	if (ret == 0) {
		for (uint8_t i = 0; i < 4; ++i) {
			if (i < times.size())
				ret = RegisterOneTimeTrigger(i, times[i]);
			else
				ret = UnregisterOneTimeTrigger(i);
		}
	}
	return ret;
}

/* 0x810b3ff0 */
int NotificationCoreBase::ProcessTriggeredEvent(
	uint8_t /*eventId*/, paf::vector<CalendarNotificationSummary> & /*outSummaries*/)
{
	return 0;
}

/* 0x810b3ff4 */
int NotificationCoreBase::CountTriggeredEvents(const paf::rtc::DateTime & /*dt*/)
{
	return 0;
}

/* 0x810b3ff8 */
int NotificationCoreBase::QueryUpcomingTimes(paf::vector<paf::rtc::DateTime> & /*outTimes*/,
					     uint16_t /*maxCount*/)
{
	return 0;
}

/* 0x810b3ffc */
int NotificationCoreBase::GetLatestTriggerTime(paf::rtc::DateTime &outDt)
{
	paf::rtc::Tick latestTick = 0;
	paf::rtc::Tick triggerTick = 0;
	bool flag = false;

	for (uint32_t i = 0; i <= 0; ++i) {
		if (sceTriggerUtilGetTimeOfDayTimerTime(i, &triggerTick, &flag, NULL, NULL) == 0 &&
		    latestTick < triggerTick) {
			latestTick = triggerTick;
		}
	}

	if (latestTick != 0) {
		paf::rtc::ConvertTickToDateTime(&latestTick, &outDt, NULL);
		return 0;
	}
	return 2;
}

/* 0x810b4082 */
int NotificationCoreBase::GetTriggerTime(uint8_t eventId, paf::rtc::DateTime &outDt)
{
	paf::rtc::Tick triggerTick = 0;
	bool flag = false;

	if (sceTriggerUtilGetTimeOfDayTimerTime(eventId, &triggerTick, &flag, NULL, NULL) != 0)
		return 2;

	paf::rtc::Tick tick = triggerTick;
	if (paf::rtc::ConvertTickToDateTime(&tick, &outDt, NULL) != 0)
		return 7;
	return 0;
}

/* 0x810b40e6 */
int NotificationCoreBase::FindEventIdByTime(const paf::rtc::DateTime &dt, uint8_t &outEventId)
{
	paf::rtc::Tick targetTick;
	paf::rtc::Tick triggerTick;
	bool flag = false;

	paf::rtc::ConvertDateTimeToTick(&dt, &targetTick);
	for (uint32_t i = 0; i <= 0; ++i) {
		if (sceTriggerUtilGetTimeOfDayTimerTime(i, &triggerTick, &flag, NULL, NULL) == 0 &&
		    targetTick == triggerTick) {
			outEventId = static_cast<uint8_t>(i);
			return 0;
		}
	}
	return 2;
}

/* 0x810b4156 */
int NotificationCoreBase::GetCurrentDateTime(paf::rtc::DateTime &outDt)
{
	paf::rtc::Tick nowTick;
	paf::rtc::GetCurrentTick(&nowTick);
	paf::rtc::ConvertTickToDateTime(&nowTick, &outDt, NULL);
	return 0;
}

/* 0x810b418e */
bool NotificationCoreBase::IsTimePastGraceWindow(const paf::rtc::DateTime &dt)
{
	paf::datetime::DateTime now = paf::datetime::DateTime::UTC();
	paf::datetime::DateTime target(dt.year, dt.month, dt.day, dt.hour, dt.minute, 0, 0);
	paf::datetime::DateTime grace(0, 0, 0, 0, 2, 0, 0);
	paf::datetime::DateTime deadline = target + grace;
	return deadline < now;
}

/* 0x810b423c */
bool NotificationCoreBase::IsFutureTime(const paf::rtc::DateTime &dt)
{
	paf::datetime::DateTime now = paf::datetime::DateTime::UTC();
	paf::datetime::DateTime target(dt.year, dt.month, dt.day, dt.hour, dt.minute, 0, 0);
	return now < target;
}

/* 0x810b42b6 */
paf::string NotificationCoreBase::GetTitleId()
{
	return paf::string("");
}
