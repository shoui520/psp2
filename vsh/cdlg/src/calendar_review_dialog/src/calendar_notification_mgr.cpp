/*
 * Sony CalendarCore CalendarNotificationLocator, NotificationServiceProxy,
 * NotificationManagerImpl, NotificationBgNotifier, and CalendarNotificationCore
 * (0x81059d04..0x8105bbb8).
 */
#include "calendar_notif_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_core_const.h"
#include <appmgr/appmgr.h>

static const int kCalErrNotifFailed = static_cast<int>(0x80108601u);

CalendarNotificationLocator *CalendarNotificationLocator::s_instance = NULL;

static inline int MapNotifCoreResult(int coreRet)
{
	if (coreRet >= 0 && coreRet <= 2)
		return 0;
	return kCalErrNotifFailed;
}

/* 0x81059d04 */
INotificationService *CalendarNotificationLocator::GetService()
{
	if (s_instance == NULL)
		s_instance = new CalendarNotificationLocator();
	if (s_instance->m_service == NULL)
		s_instance->m_service = new NotificationServiceProxy();
	return s_instance->m_service;
}

/* 0x81059d62 */
INotificationManager *CalendarNotificationLocator::GetManager()
{
	if (s_instance == NULL)
		s_instance = new CalendarNotificationLocator();
	if (s_instance->m_manager == NULL)
		s_instance->m_manager = new NotificationManagerImpl();
	return s_instance->m_manager;
}

/* 0x81059dc0 */
bool CalendarNotificationLocator::DestroyInstance()
{
	if (s_instance != NULL) {
		if (s_instance->m_manager != NULL) {
			delete s_instance->m_manager;
			s_instance->m_manager = NULL;
		}
		if (s_instance->m_service != NULL) {
			delete s_instance->m_service;
			s_instance->m_service = NULL;
		}
		if (s_instance != NULL)
			delete s_instance;
		s_instance = NULL;
	}
	return true;
}

/* 0x81059e24 / 0x81059e32 */
CalendarNotificationLocator::~CalendarNotificationLocator()
{
}

/* 0x81059e48 */
__attribute__((noinline)) NotificationServiceProxy::NotificationServiceProxy()
	: m_manager(CalendarNotificationLocator::GetManager())
{
}

/* 0x81059e64 / 0x81059e72 */
NotificationServiceProxy::~NotificationServiceProxy()
{
}

/* 0x81059e88 */
int NotificationServiceProxy::Initialize(bool notifyBg)
{
	if (m_manager != NULL)
		return m_manager->Initialize(notifyBg);
	return 0;
}

/* 0x81059e9e */
int NotificationServiceProxy::Terminate()
{
	if (m_manager != NULL)
		return m_manager->Terminate();
	return 0;
}

/* 0x81059eb2 */
int NotificationServiceProxy::RegisterNotification(const CalendarNotificationRecord &record)
{
	if (m_manager != NULL)
		return m_manager->RegisterNotification(record);
	return 0;
}

/* 0x81059ec6 */
int NotificationServiceProxy::DeleteBySchedule(const paf::string &scheduleUid,
					       const paf::string &recurrenceId)
{
	if (m_manager != NULL)
		return m_manager->DeleteBySchedule(scheduleUid, recurrenceId);
	return 0;
}

/* 0x81059eda */
int NotificationServiceProxy::UpdateNotification(const CalendarNotificationRecord &record)
{
	if (m_manager != NULL)
		return m_manager->UpdateNotification(record);
	return 0;
}

/* 0x81059eee */
int NotificationServiceProxy::OnTriggerEvent(
	uint8_t eventId, paf::vector<CalendarNotificationSummary> &outSummaries)
{
	if (m_manager != NULL)
		return m_manager->OnTriggerEvent(eventId, outSummaries);
	return 0;
}

/* 0x81059f04 */
int NotificationServiceProxy::RefreshTimers()
{
	if (m_manager != NULL)
		return m_manager->RefreshTimers();
	return 0;
}

/* 0x81059f18 */
int NotificationServiceProxy::DeleteByCalendarId(int64_t calendarId)
{
	if (m_manager != NULL)
		return m_manager->DeleteByCalendarId(calendarId);
	return 0;
}

/* 0x81059f2c */
int NotificationServiceProxy::SetCalendarAvailable(int64_t calendarId, bool available)
{
	if (m_manager != NULL)
		return m_manager->SetCalendarAvailable(calendarId, available);
	return 0;
}

/* 0x81059f54 */
__attribute__((noinline)) NotificationManagerImpl::NotificationManagerImpl()
	: m_bgNotifier(),
	  m_core(NULL)
{
}

/* 0x81059f74 / 0x81059f9c */
NotificationManagerImpl::~NotificationManagerImpl()
{
}

/* 0x81059fc8 */
void NotificationBgNotifier::LaunchUpdateTimerBg()
{
	paf::string param("");
	param += "calendar_bg:type=";
	param += "update_timer";

	paf::string titleId("NPXS10092");
	sceAppMgrLaunchAppByName(0x10000, titleId.c_str(), param.c_str());
}

/* 0x8105a128 */
int NotificationManagerImpl::Initialize(bool notifyBg)
{
	m_core = CalendarNotificationCore::Create();
	if (m_core == NULL)
		return kCalErrNotifFailed;

	int ret = m_core->Initialize();
	if (notifyBg)
		m_bgNotifier.LaunchUpdateTimerBg();
	return ret;
}

/* 0x8105a15a */
int NotificationManagerImpl::Terminate()
{
	if (m_core != NULL) {
		m_core->Terminate();
		delete m_core;
		m_core = NULL;
	}
	return 0;
}

/* 0x8105a17a */
int NotificationManagerImpl::RegisterNotification(const CalendarNotificationRecord &record)
{
	if (m_core == NULL)
		return kCalErrNotifFailed;

	int ret = MapNotifCoreResult(m_core->RegisterNotification(record));
	m_bgNotifier.LaunchUpdateTimerBg();
	return ret;
}

/* 0x8105a1b6 */
int NotificationManagerImpl::DeleteBySchedule(const paf::string &scheduleUid,
					      const paf::string &recurrenceId)
{
	if (m_core == NULL)
		return kCalErrNotifFailed;

	int ret = MapNotifCoreResult(m_core->DeleteBySchedule(scheduleUid, recurrenceId));
	m_bgNotifier.LaunchUpdateTimerBg();
	return ret;
}

/* 0x8105a1f2 */
int NotificationManagerImpl::UpdateNotification(const CalendarNotificationRecord &record)
{
	if (m_core == NULL)
		return kCalErrNotifFailed;

	int ret = MapNotifCoreResult(m_core->UpdateNotification(record));
	m_bgNotifier.LaunchUpdateTimerBg();
	return ret;
}

/* 0x8105a22e */
int NotificationManagerImpl::OnTriggerEvent(
	uint8_t eventId, paf::vector<CalendarNotificationSummary> &outSummaries)
{
	if (m_core == NULL)
		return kCalErrNotifFailed;

	return MapNotifCoreResult(m_core->OnTriggerEvent(eventId, outSummaries));
}

/* 0x8105a262 */
int NotificationManagerImpl::RefreshTimers()
{
	if (m_core == NULL)
		return kCalErrNotifFailed;

	return MapNotifCoreResult(m_core->RefreshTimers(0));
}

/* 0x8105a296 */
int NotificationManagerImpl::DeleteByCalendarId(int64_t calendarId)
{
	if (m_core == NULL)
		return kCalErrNotifFailed;

	int ret = MapNotifCoreResult(m_core->DeleteByCalendarId(calendarId));
	m_bgNotifier.LaunchUpdateTimerBg();
	return ret;
}

/* 0x8105a2d2 */
int NotificationManagerImpl::SetCalendarAvailable(int64_t calendarId, bool available)
{
	if (m_core == NULL)
		return kCalErrNotifFailed;

	int ret = MapNotifCoreResult(m_core->SetCalendarAvailable(calendarId, available));
	m_bgNotifier.LaunchUpdateTimerBg();
	return ret;
}

/* 0x8105a318 */
__attribute__((noinline)) NotificationBgNotifier::NotificationBgNotifier()
{
}

/* 0x8105a328 / 0x8105a336 */
NotificationBgNotifier::~NotificationBgNotifier()
{
}

/* 0x8105a34c */
__attribute__((noinline)) NotificationCoreBase *CalendarNotificationCore::Create()
{
	return new CalendarNotificationCore();
}

/* 0x8105a364 */
__attribute__((noinline)) CalendarNotificationCore::CalendarNotificationCore()
{
}

/* 0x8105a37c / 0x8105a398 */
CalendarNotificationCore::~CalendarNotificationCore()
{
}

/* 0x8105a3b8 */
int CalendarNotificationCore::Initialize()
{
	m_provider = new NotificationScheduleProvider();
	if (m_provider != NULL)
		m_provider->Initialize();

	m_dao = new NotificationDaoImpl();
	if (m_dao != NULL)
		m_dao->Initialize();

	return 0;
}

/* 0x8105a3fe */
int CalendarNotificationCore::Terminate()
{
	return NotificationCoreBase::Terminate();
}

/* 0x8105a406 */
int CalendarNotificationCore::DoInsert(const CalendarNotificationRecord &record)
{
	if (m_dao != NULL) {
		if (IsFutureTime(record.times[0].time))
			return m_dao->InsertNotification(record);
	}
	return 0;
}

/* 0x8105a438 */
int CalendarNotificationCore::DoDeleteBySchedule(const paf::string &scheduleUid,
						 const paf::string &recurrenceId)
{
	if (m_dao != NULL)
		return m_dao->DeleteBySchedule(scheduleUid, recurrenceId);
	return 0;
}

/* 0x8105a44c */
int CalendarNotificationCore::DoDeleteByCalendarId(int64_t calendarId)
{
	if (m_dao != NULL)
		return m_dao->DeleteByCalendarId(calendarId);
	return 0;
}

/* 0x8105a460 */
int CalendarNotificationCore::CalcNextRecurrenceDateTime(const paf::string &scheduleUid,
							 const paf::string &timeOffset,
							 paf::rtc::DateTime &outDt)
{
	if (m_provider == NULL)
		return 7;

	paf::datetime::DateTime nextDt(0, 0, 0, 0, 0, 0, 0);
	paf::datetime::DateTime nowUtc = paf::datetime::DateTime::UTC();
	int ret = m_provider->GetNextRecurrenceTime(scheduleUid, timeOffset, nowUtc, nextDt);
	if (ret == 0) {
		outDt.year = nextDt.m_year;
		outDt.month = nextDt.m_month;
		outDt.day = nextDt.m_day;
		outDt.hour = nextDt.m_hour;
		outDt.minute = nextDt.m_minute;
		outDt.second = nextDt.m_second;
		outDt.microsecond = 0;
	}
	return ret;
}

/* 0x8105a50c */
int CalendarNotificationCore::UpdateRecurrenceReminder(const paf::string &scheduleUid,
						       const paf::string &timeOffset)
{
	if (m_dao == NULL)
		return 7;

	paf::rtc::DateTime nextDt;
	int ret = CalcNextRecurrenceDateTime(scheduleUid, timeOffset, nextDt);
	if (ret == 0 && IsFutureTime(nextDt)) {
		paf::string emptyRecId("");
		ret = m_dao->UpdateReminderTime(scheduleUid, emptyRecId, timeOffset, nextDt);
	}
	return ret;
}

/* 0x8105a5b0 */
int CalendarNotificationCore::UpdateAllRecurrences()
{
	if (m_dao == NULL)
		return 7;

	paf::vector<CalendarNotificationRecord> records;
	int ret = m_dao->FindExpiredRecurrences(records);
	if (ret == 0) {
		for (paf::vector<CalendarNotificationRecord>::iterator it = records.begin();
		     it != records.end(); ++it) {
			for (paf::vector<CalendarNotificationTime>::iterator tit = it->times.begin();
			     tit != it->times.end(); ++tit) {
				ret = UpdateRecurrenceReminder(it->scheduleUid, tit->timeOffset);
			}
		}
	}
	return ret;
}

/* 0x8105a674 */
int CalendarNotificationCore::CleanupExpired()
{
	if (m_dao == NULL)
		return 0;

	bool hasExpired = false;
	m_dao->HasExpiredRecurrence(hasExpired);
	if (hasExpired)
		UpdateAllRecurrences();
	return m_dao->DeleteExpired();
}

/* 0x8105a6c2 */
int CalendarNotificationCore::DoSetCalendarAvailable(int64_t calendarId, bool available)
{
	if (m_dao != NULL)
		return m_dao->SetCalendarAvailable(calendarId, available);
	return 0;
}

/* 0x8105a6e8 */
int CalendarNotificationCore::ProcessTriggeredEvent(
	uint8_t eventId, paf::vector<CalendarNotificationSummary> &outSummaries)
{
	if (m_dao == NULL)
		return 7;

	paf::rtc::DateTime triggerDt;
	int ret = GetTriggerTime(eventId, triggerDt);
	if (IsTimePastGraceWindow(triggerDt)) {
		if (m_dao == NULL)
			return 7;
		bool hasExpired = false;
		ret = m_dao->HasExpiredRecurrence(hasExpired);
		if (hasExpired)
			ret = UpdateAllRecurrences();
		return ret;
	}

	if (ret != 0)
		return ret;

	int count = CountTriggeredEvents(triggerDt);
	if (count == 1) {
		CalendarNotificationRecord record;
		ret = m_dao->FindByReminderTime(triggerDt, record);
		if (ret != 0)
			return ret;

		ret = m_provider->GetNotificationSummaries(record, outSummaries);
		if (ret == 0 && record.recurrence)
			ret = UpdateRecurrenceReminder(record.scheduleUid,
						       record.times[0].timeOffset);
		return ret;
	}

	if (count > 1) {
		CalendarNotificationSummary emptySummary;
		outSummaries.push_back(emptySummary);
		outSummaries.push_back(emptySummary);
		if (m_dao == NULL)
			return 7;
		bool hasExpired = false;
		ret = m_dao->HasExpiredRecurrence(hasExpired);
		if (hasExpired)
			ret = UpdateAllRecurrences();
	}
	return ret;
}

/* 0x8105a970 */
int CalendarNotificationCore::CountTriggeredEvents(const paf::rtc::DateTime &dt)
{
	if (m_dao != NULL)
		return m_dao->CountByReminderTime(dt);
	return 0;
}

/* 0x8105a984 */
int CalendarNotificationCore::QueryUpcomingTimes(paf::vector<paf::rtc::DateTime> &outTimes,
						 uint16_t maxCount)
{
	paf::rtc::DateTime nowDt;
	GetCurrentDateTime(nowDt);
	if (m_dao != NULL)
		return m_dao->GetUpcomingTimes(nowDt, outTimes, maxCount);
	return 0;
}

/* 0x8105a9d4 */
paf::string CalendarNotificationCore::GetTitleId()
{
	return paf::string("NPXS10092");
}
