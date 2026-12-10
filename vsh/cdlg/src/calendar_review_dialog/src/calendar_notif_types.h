/*
 * Sony CalendarCore Wave 4B notification manager, core, SQLite DAO, and
 * trigger-event types reconstructed from vs0:sys/external/libcdlg_calendar_review.suprx
 * (0x81059d04..0x810622d4, 0x810b3d86..0x810b42e4).
 */
#ifndef CALENDAR_REVIEW_CALENDAR_NOTIF_TYPES_H
#define CALENDAR_REVIEW_CALENDAR_NOTIF_TYPES_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <datetime/datetime.h>
#include <rtc/rtc.h>
#include <rtc.h>

#include "calendar_core_types.h"
#include "calendar_db_types.h"

/* ============================================================================
 * SceTriggerUtil one-time event imports (NIDs 0x04218D35, 0xAF73E0A8, 0x912434E0)
 * ============================================================================ */

struct SceTriggerUtilEventParamOneTime {
	uint32_t ver;			/* +0x00: 0x03100000 */
	uint32_t headerPad;		/* +0x04 */
	uint64_t triggerTime;		/* +0x08: SceRtcTick */
	uint8_t wakeupFlag;		/* +0x10: 1 */
	uint8_t flagPad;		/* +0x11 */
	uint8_t repeatFlag;		/* +0x12: 0 */
	uint8_t activeFlag;		/* +0x13: 1 */
	uint8_t reserved[0x44];		/* +0x14..+0x57 */
};

extern "C" {
int sceTriggerUtilRegisterTimeOfDayTimer(const char *titleId,
					 const SceTriggerUtilEventParamOneTime *param,
					 uint32_t eventId, void *callback, void *userArg);
int sceTriggerUtilUnregisterTimeOfDayTimer(uint32_t eventId, void *callback, void *userArg);
int sceTriggerUtilGetTimeOfDayTimerTime(uint32_t eventId, paf::rtc::Tick *outTime,
					bool *outFlag, void *callback, void *userArg);
}

/* ============================================================================
 * Notification data models
 * ============================================================================ */

/* Single reminder time entry (28 bytes) */
struct CalendarNotificationTime {
	paf::rtc::DateTime time;	/* +0x00 (16B) */
	paf::string timeOffset;		/* +0x10 (12B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarNotificationTime, paf::allocator<CalendarNotificationTime>)

/* Notification record for tbl_calendar_notification (56 bytes = 0x38) */
struct CalendarNotificationRecord {
	CalendarNotificationRecord()
		: calendarId(0), recurrence(false)
	{
	}

	paf::string scheduleUid;			/* +0x00 (12B) */
	paf::string recurrenceId;			/* +0x0C (12B) */
	int64_t calendarId;				/* +0x18 (8B, 8-byte aligned) */
	paf::vector<CalendarNotificationTime> times;	/* +0x20 (16B) */
	bool recurrence;				/* +0x30 (1B, padded to 56B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarNotificationRecord, paf::allocator<CalendarNotificationRecord>)

/* Notification display summary returned when an alarm fires (36 bytes = 0x24) */
struct CalendarNotificationSummary {
	paf::string scheduleUid;	/* +0x00 (12B) */
	paf::string summary;		/* +0x0C (12B) */
	paf::string startTime;		/* +0x18 (12B) */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarNotificationSummary, paf::allocator<CalendarNotificationSummary>)

/* ============================================================================
 * Notification DAO (vtable 0x8112B68C / 0x8112B6D0)
 * ============================================================================ */

class INotificationDao {
public:
	virtual ~INotificationDao() {}
	virtual int Initialize() = 0;
	virtual int Terminate() = 0;
	virtual int InsertNotification(const CalendarNotificationRecord &record) = 0;
	virtual int DeleteBySchedule(const paf::string &scheduleUid,
				     const paf::string &recurrenceId) = 0;
	virtual int DeleteByCalendarId(int64_t calendarId) = 0;
	virtual int DeleteExpired() = 0;
	virtual int UpdateReminderTime(const paf::string &scheduleUid,
				       const paf::string &recurrenceId,
				       const paf::string &timeOffset,
				       const paf::rtc::DateTime &reminderTime) = 0;
	virtual int SetCalendarAvailable(int64_t calendarId, bool available) = 0;
	virtual int GetUpcomingTimes(const paf::rtc::DateTime &baseTime,
				     paf::vector<paf::rtc::DateTime> &outTimes,
				     uint16_t maxCount) = 0;
	virtual int FindByReminderTime(const paf::rtc::DateTime &reminderTime,
				       CalendarNotificationRecord &outRecord) = 0;
	virtual int HasExpiredRecurrence(bool &outExists) = 0;
	virtual int FindExpiredRecurrences(paf::vector<CalendarNotificationRecord> &outRecords) = 0;
	virtual int CountByReminderTime(const paf::rtc::DateTime &reminderTime) = 0;
};

class NotificationDaoImpl : public INotificationDao {
public:
	NotificationDaoImpl();
	virtual ~NotificationDaoImpl();

	virtual int Initialize();
	virtual int Terminate();
	virtual int InsertNotification(const CalendarNotificationRecord &record);
	virtual int DeleteBySchedule(const paf::string &scheduleUid,
				     const paf::string &recurrenceId);
	virtual int DeleteByCalendarId(int64_t calendarId);
	virtual int DeleteExpired();
	virtual int UpdateReminderTime(const paf::string &scheduleUid,
				       const paf::string &recurrenceId,
				       const paf::string &timeOffset,
				       const paf::rtc::DateTime &reminderTime);
	virtual int SetCalendarAvailable(int64_t calendarId, bool available);
	virtual int GetUpcomingTimes(const paf::rtc::DateTime &baseTime,
				     paf::vector<paf::rtc::DateTime> &outTimes,
				     uint16_t maxCount);
	virtual int FindByReminderTime(const paf::rtc::DateTime &reminderTime,
				       CalendarNotificationRecord &outRecord);
	virtual int HasExpiredRecurrence(bool &outExists);
	virtual int FindExpiredRecurrences(paf::vector<CalendarNotificationRecord> &outRecords);
	virtual int CountByReminderTime(const paf::rtc::DateTime &reminderTime);

private:
	int EnsureTable(const paf::string &tableName);
	int InsertNotificationImpl(const CalendarNotificationRecord &record);
	int DeleteByScheduleImpl(const paf::string &scheduleUid,
				 const paf::string &recurrenceId);
	int DeleteByCalendarIdImpl(int64_t calendarId);
	int DeleteExpiredImpl(const paf::rtc::DateTime &baseTime);
	int UpdateReminderTimeImpl(const paf::string &scheduleUid,
				   const paf::string &recurrenceId,
				   const paf::string &timeOffset,
				   const paf::rtc::DateTime &reminderTime);
	int ReadTextColumn(dbutil::RefPtr<dbutil::Record> &rec, const paf::string &colName,
			   paf::string &outStr);
	int FindByReminderTimeImpl(const paf::rtc::DateTime &reminderTime,
				   CalendarNotificationRecord &outRecord);
	int HasExpiredRecurrenceImpl(const paf::rtc::DateTime &baseTime, bool &outExists);
	int FindExpiredRecurrencesImpl(paf::vector<CalendarNotificationRecord> &outRecords);
	int GetUpcomingTimesImpl(const paf::rtc::DateTime &baseTime,
				 paf::vector<paf::rtc::DateTime> &outTimes,
				 uint16_t maxCount);
	int CountByReminderTimeImpl(const paf::rtc::DateTime &reminderTime);
	int SetCalendarAvailableImpl(int64_t calendarId, bool available);
};

/* ============================================================================
 * Notification schedule provider (vtable 0x8112B714 / 0x8112B734)
 * ============================================================================ */

class INotificationScheduleProvider {
public:
	virtual ~INotificationScheduleProvider() {}
	virtual int Initialize() = 0;
	virtual int Terminate() = 0;
	virtual int GetNotificationSummaries(const CalendarNotificationRecord &record,
					     paf::vector<CalendarNotificationSummary> &outSummaries) = 0;
	virtual int GetNextRecurrenceTime(const paf::string &scheduleUid,
					  const paf::string &recurrenceId,
					  const paf::datetime::DateTime &baseTime,
					  paf::datetime::DateTime &outNextTime) = 0;
};

class NotificationScheduleProvider : public INotificationScheduleProvider {
public:
	NotificationScheduleProvider();
	virtual ~NotificationScheduleProvider();

	virtual int Initialize();
	virtual int Terminate();
	virtual int GetNotificationSummaries(const CalendarNotificationRecord &record,
					     paf::vector<CalendarNotificationSummary> &outSummaries);
	virtual int GetNextRecurrenceTime(const paf::string &scheduleUid,
					  const paf::string &recurrenceId,
					  const paf::datetime::DateTime &baseTime,
					  paf::datetime::DateTime &outNextTime);

private:
	int QuerySchedules(const CalendarNotificationRecord &record,
			   paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > &outSchedules);

	CalendarCore *m_core;		/* +0x04 (4B) */
};

/* ============================================================================
 * NotificationCoreBase (vtable 0x8112C1F4 / 0x8112C1C0, 27 slots, 12 bytes)
 * ============================================================================ */

class INotificationCore {
public:
	virtual ~INotificationCore() {}
	virtual int Initialize() = 0;
	virtual int Terminate() = 0;
	virtual int OnTriggerEvent(uint8_t eventId,
				   paf::vector<CalendarNotificationSummary> &outSummaries) = 0;
	virtual int RegisterNotification(const CalendarNotificationRecord &record) = 0;
	virtual int DeleteBySchedule(const paf::string &scheduleUid,
				     const paf::string &recurrenceId) = 0;
	virtual int UpdateNotification(const CalendarNotificationRecord &record) = 0;
	virtual int RefreshTimers(uint8_t flags) = 0;
	virtual int DeleteByCalendarId(int64_t calendarId) = 0;
	virtual int SetCalendarAvailable(int64_t calendarId, bool available) = 0;
};

class NotificationCoreBase : public INotificationCore {
public:
	NotificationCoreBase();
	virtual ~NotificationCoreBase();

	/* Slot 2 (+0x08) */
	virtual int Initialize();
	/* Slot 3 (+0x0C) */
	virtual int Terminate();
	/* Slot 4 (+0x10) */
	virtual int OnTriggerEvent(uint8_t eventId,
				   paf::vector<CalendarNotificationSummary> &outSummaries);
	/* Slot 5 (+0x14) */
	virtual int RegisterNotification(const CalendarNotificationRecord &record);
	/* Slot 6 (+0x18) */
	virtual int DeleteBySchedule(const paf::string &scheduleUid,
				     const paf::string &recurrenceId);
	/* Slot 7 (+0x1C) */
	virtual int UpdateNotification(const CalendarNotificationRecord &record);
	/* Slot 8 (+0x20) */
	virtual int RefreshTimers(uint8_t flags);
	/* Slot 9 (+0x24) */
	virtual int DeleteByCalendarId(int64_t calendarId);
	/* Slot 10 (+0x28) */
	virtual int SetCalendarAvailable(int64_t calendarId, bool available);
	/* Slot 11 (+0x2C) */
	virtual int DoInsert(const CalendarNotificationRecord &record);
	/* Slot 12 (+0x30) */
	virtual int DoDeleteBySchedule(const paf::string &scheduleUid,
				       const paf::string &recurrenceId);
	/* Slot 13 (+0x34) */
	virtual int DoDeleteByCalendarId(int64_t calendarId);
	/* Slot 14 (+0x38) */
	virtual int DoSetCalendarAvailable(int64_t calendarId, bool available);
	/* Slot 15 (+0x3C) */
	virtual int RegisterOneTimeTrigger(uint8_t eventId, const paf::rtc::DateTime &dt);
	/* Slot 16 (+0x40) */
	virtual int UnregisterOneTimeTrigger(uint8_t eventId);
	/* Slot 17 (+0x44) */
	virtual int CleanupExpired();
	/* Slot 18 (+0x48) */
	virtual int RegisterUpcomingTimers();
	/* Slot 19 (+0x4C) */
	virtual int ProcessTriggeredEvent(uint8_t eventId,
					  paf::vector<CalendarNotificationSummary> &outSummaries);
	/* Slot 20 (+0x50) */
	virtual int CountTriggeredEvents(const paf::rtc::DateTime &dt);
	/* Slot 21 (+0x54) */
	virtual int QueryUpcomingTimes(paf::vector<paf::rtc::DateTime> &outTimes,
				       uint16_t maxCount);
	/* Slot 22 (+0x58) */
	virtual int GetLatestTriggerTime(paf::rtc::DateTime &outDt);
	/* Slot 23 (+0x5C) */
	virtual int GetTriggerTime(uint8_t eventId, paf::rtc::DateTime &outDt);
	/* Slot 24 (+0x60) */
	virtual int FindEventIdByTime(const paf::rtc::DateTime &dt, uint8_t &outEventId);
	/* Slot 25 (+0x64) */
	virtual int GetCurrentDateTime(paf::rtc::DateTime &outDt);
	/* Slot 26 (+0x68) */
	virtual paf::string GetTitleId();

	bool IsTimePastGraceWindow(const paf::rtc::DateTime &dt);
	bool IsFutureTime(const paf::rtc::DateTime &dt);

protected:
	INotificationScheduleProvider *m_provider;	/* +0x04 (4B) */
	INotificationDao *m_dao;			/* +0x08 (4B) */
};

/* ============================================================================
 * CalendarNotificationCore, NotificationManagerImpl, NotificationServiceProxy,
 * CalendarNotificationLocator (calendar_notification_mgr.cpp)
 * ============================================================================ */

class CalendarNotificationCore : public NotificationCoreBase {
public:
	CalendarNotificationCore();
	virtual ~CalendarNotificationCore();

	static NotificationCoreBase *Create();

	virtual int Initialize();
	virtual int Terminate();
	virtual int DoInsert(const CalendarNotificationRecord &record);
	virtual int DoDeleteBySchedule(const paf::string &scheduleUid,
				       const paf::string &recurrenceId);
	virtual int DoDeleteByCalendarId(int64_t calendarId);
	virtual int DoSetCalendarAvailable(int64_t calendarId, bool available);
	virtual int CleanupExpired();
	virtual int ProcessTriggeredEvent(uint8_t eventId,
					  paf::vector<CalendarNotificationSummary> &outSummaries);
	virtual int CountTriggeredEvents(const paf::rtc::DateTime &dt);
	virtual int QueryUpcomingTimes(paf::vector<paf::rtc::DateTime> &outTimes,
				       uint16_t maxCount);
	virtual paf::string GetTitleId();

private:
	int CalcNextRecurrenceDateTime(const paf::string &scheduleUid,
				       const paf::string &timeOffset,
				       paf::rtc::DateTime &outDt);
	int UpdateRecurrenceReminder(const paf::string &scheduleUid,
				     const paf::string &timeOffset);
	int UpdateAllRecurrences();
};

class NotificationBgNotifier {
public:
	NotificationBgNotifier();
	virtual ~NotificationBgNotifier();

	void LaunchUpdateTimerBg();
};

class INotificationManager {
public:
	virtual ~INotificationManager() {}
	virtual int Initialize(bool notifyBg) = 0;
	virtual int Terminate() = 0;
	virtual int RegisterNotification(const CalendarNotificationRecord &record) = 0;
	virtual int DeleteBySchedule(const paf::string &scheduleUid,
				     const paf::string &recurrenceId) = 0;
	virtual int UpdateNotification(const CalendarNotificationRecord &record) = 0;
	virtual int OnTriggerEvent(uint8_t eventId,
				   paf::vector<CalendarNotificationSummary> &outSummaries) = 0;
	virtual int RefreshTimers() = 0;
	virtual int DeleteByCalendarId(int64_t calendarId) = 0;
	virtual int SetCalendarAvailable(int64_t calendarId, bool available) = 0;
};

class NotificationManagerImpl : public INotificationManager {
public:
	NotificationManagerImpl();
	virtual ~NotificationManagerImpl();

	virtual int Initialize(bool notifyBg);
	virtual int Terminate();
	virtual int RegisterNotification(const CalendarNotificationRecord &record);
	virtual int DeleteBySchedule(const paf::string &scheduleUid,
				     const paf::string &recurrenceId);
	virtual int UpdateNotification(const CalendarNotificationRecord &record);
	virtual int OnTriggerEvent(uint8_t eventId,
				   paf::vector<CalendarNotificationSummary> &outSummaries);
	virtual int RefreshTimers();
	virtual int DeleteByCalendarId(int64_t calendarId);
	virtual int SetCalendarAvailable(int64_t calendarId, bool available);

private:
	NotificationBgNotifier m_bgNotifier;	/* +0x04 (4B) */
	NotificationCoreBase *m_core;		/* +0x08 (4B) */
};

class INotificationService {
public:
	virtual ~INotificationService() {}
	virtual int Initialize(bool notifyBg) = 0;
	virtual int Terminate() = 0;
	virtual int RegisterNotification(const CalendarNotificationRecord &record) = 0;
	virtual int DeleteBySchedule(const paf::string &scheduleUid,
				     const paf::string &recurrenceId) = 0;
	virtual int UpdateNotification(const CalendarNotificationRecord &record) = 0;
	virtual int OnTriggerEvent(uint8_t eventId,
				   paf::vector<CalendarNotificationSummary> &outSummaries) = 0;
	virtual int RefreshTimers() = 0;
	virtual int DeleteByCalendarId(int64_t calendarId) = 0;
	virtual int SetCalendarAvailable(int64_t calendarId, bool available) = 0;
};

class NotificationServiceProxy : public INotificationService {
public:
	NotificationServiceProxy();
	virtual ~NotificationServiceProxy();

	virtual int Initialize(bool notifyBg);
	virtual int Terminate();
	virtual int RegisterNotification(const CalendarNotificationRecord &record);
	virtual int DeleteBySchedule(const paf::string &scheduleUid,
				     const paf::string &recurrenceId);
	virtual int UpdateNotification(const CalendarNotificationRecord &record);
	virtual int OnTriggerEvent(uint8_t eventId,
				   paf::vector<CalendarNotificationSummary> &outSummaries);
	virtual int RefreshTimers();
	virtual int DeleteByCalendarId(int64_t calendarId);
	virtual int SetCalendarAvailable(int64_t calendarId, bool available);

private:
	INotificationManager *m_manager;	/* +0x04 (4B) */
};

class CalendarNotificationLocator {
public:
	CalendarNotificationLocator()
		: m_service(NULL), m_manager(NULL)
	{
	}
	virtual ~CalendarNotificationLocator();

	static INotificationService *GetService();
	static INotificationManager *GetManager();
	static bool DestroyInstance();

	INotificationService *m_service;	/* +0x04 (4B) */
	INotificationManager *m_manager;	/* +0x08 (4B) */

private:
	static CalendarNotificationLocator *s_instance;
};

/* Layout checks against Sony's 3.650.011-CEX binary */
typedef char TriggerParamOneTimeSizeCheck[sizeof(SceTriggerUtilEventParamOneTime) == 0x58 ? 1 : -1];
typedef char NotificationTimeSizeCheck[sizeof(CalendarNotificationTime) == 28 ? 1 : -1];
typedef char NotificationRecordSizeCheck[sizeof(CalendarNotificationRecord) == 56 ? 1 : -1];
typedef char NotificationSummarySizeCheck[sizeof(CalendarNotificationSummary) == 36 ? 1 : -1];
typedef char NotificationCoreBaseSizeCheck[sizeof(NotificationCoreBase) == 12 ? 1 : -1];
typedef char NotificationManagerImplSizeCheck[sizeof(NotificationManagerImpl) == 12 ? 1 : -1];
typedef char NotificationServiceProxySizeCheck[sizeof(NotificationServiceProxy) == 8 ? 1 : -1];
typedef char NotificationLocatorSizeCheck[sizeof(CalendarNotificationLocator) == 12 ? 1 : -1];
typedef char NotificationDaoImplSizeCheck[sizeof(NotificationDaoImpl) == 4 ? 1 : -1];
typedef char NotificationScheduleProviderSizeCheck[sizeof(NotificationScheduleProvider) == 8 ? 1 : -1];

#endif /* CALENDAR_REVIEW_CALENDAR_NOTIF_TYPES_H */
