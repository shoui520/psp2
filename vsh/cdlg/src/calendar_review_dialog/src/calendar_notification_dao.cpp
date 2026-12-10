/*
 * Sony CalendarCore NotificationDaoImpl (tbl_calendar_notification) and
 * NotificationScheduleProvider (0x8105bbb8..0x810622d4).
 */
#include "calendar_notif_types.h"
#include "calendar_schedule_dao.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_core_const.h"
#include <std/stdlib.h>
#include <string.h>

/* 0x8105bbb8 */
NotificationDaoImpl::NotificationDaoImpl()
{
}

/* 0x8105bbc8 / 0x8105bbd6 */
NotificationDaoImpl::~NotificationDaoImpl()
{
}

/* 0x8105bbec */
int NotificationDaoImpl::EnsureTable(const paf::string &tableName)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);

	paf::string sql("");
	sql += "CREATE TABLE IF NOT EXISTS ";
	sql.append(tableName);
	sql += " (";
	sql += "reminder_id";
	sql += " INTEGER PRIMARY KEY AUTOINCREMENT, ";
	sql += "schedule_uid";
	sql += " TEXT, ";
	sql += "recurrence_id";
	sql += " TEXT, ";
	sql += "calendar_id";
	sql += " INTEGER, ";
	sql += "reminder_time";
	sql += " INTEGER, ";
	sql += "time_offset";
	sql += " TEXT, ";
	sql += "recurrence";
	sql += " INTEGER, ";
	sql += "available";
	sql += " INTEGER) ";

	if (handle->Execute(sql, 0, NULL, NULL, NULL, NULL) != 0)
		return 5;
	return 0;
}

/* 0x8105c3e2 */
int NotificationDaoImpl::Initialize()
{
	paf::string tableName("tbl_calendar_notification");
	return EnsureTable(tableName);
}

/* 0x8105c450 */
int NotificationDaoImpl::Terminate()
{
	return 0;
}

/* 0x8105c454 */
int NotificationDaoImpl::InsertNotificationImpl(const CalendarNotificationRecord &record)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	handle->Begin(1);

	paf::string sql("");
	sql += "INSERT INTO ";
	sql += "tbl_calendar_notification";
	sql += " (";
	sql += "schedule_uid";
	sql += ", ";
	sql += "recurrence_id";
	sql += ", ";
	sql += "calendar_id";
	sql += ", ";
	sql += "reminder_time";
	sql += ", ";
	sql += "time_offset";
	sql += ", ";
	sql += "recurrence";
	sql += ", ";
	sql += "available";
	sql += ") VALUES (?,?,?,?,?,?,?)";

	dbutil::Value values[7];
	values[0].type = SQLITE_TEXT;
	values[0].size = static_cast<int>(record.scheduleUid.size());
	values[0].data.text = record.scheduleUid.c_str();
	values[1].type = SQLITE_TEXT;
	values[1].size = static_cast<int>(record.recurrenceId.size());
	values[1].data.text = record.recurrenceId.c_str();
	values[2].type = SQLITE_INTEGER;
	values[2].data.integer = record.calendarId;
	values[5].type = SQLITE_INTEGER;
	values[5].data.integer = record.recurrence ? 1 : 0;
	values[6].type = SQLITE_INTEGER;
	values[6].data.integer = 1;

	int ret = 0;
	for (unsigned int i = 0; i < record.times.size(); ++i) {
		paf::rtc::Tick tick;
		paf::rtc::ConvertDateTimeToTick(&record.times[i].time, &tick);
		values[3].type = SQLITE_INTEGER;
		values[3].data.integer = static_cast<SceInt64>(tick);
		values[4].type = SQLITE_TEXT;
		values[4].size = static_cast<int>(record.times[i].timeOffset.size());
		values[4].data.text = record.times[i].timeOffset.c_str();

		if (handle->Execute(sql, 7, values, NULL, NULL, NULL) != 0)
			ret = 5;
	}

	handle->Commit();
	return ret;
}

/* 0x8105cd52 */
int NotificationDaoImpl::InsertNotification(const CalendarNotificationRecord &record)
{
	return InsertNotificationImpl(record);
}

/* 0x8105cd5a */
int NotificationDaoImpl::DeleteByScheduleImpl(const paf::string &scheduleUid,
					      const paf::string &recurrenceId)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	handle->Begin(1);

	paf::string sql("");
	sql += "DELETE FROM ";
	sql += "tbl_calendar_notification";
	sql += " WHERE ";
	sql += "schedule_uid";
	sql += " = ?";
	sql += " AND ";
	sql += "recurrence_id";
	sql += " = ?";

	dbutil::Value values[2];
	values[0].type = SQLITE_TEXT;
	values[0].size = static_cast<int>(scheduleUid.size());
	values[0].data.text = scheduleUid.c_str();
	values[1].type = SQLITE_TEXT;
	values[1].size = static_cast<int>(recurrenceId.size());
	values[1].data.text = recurrenceId.c_str();

	int ret = 0;
	if (handle->Execute(sql, 2, values, NULL, NULL, NULL) != 0)
		ret = 5;

	handle->Commit();
	return ret;
}

/* 0x8105d17a */
int NotificationDaoImpl::DeleteBySchedule(const paf::string &scheduleUid,
					  const paf::string &recurrenceId)
{
	DeleteByScheduleImpl(scheduleUid, recurrenceId);
	return 0;
}

/* 0x8105d184 */
int NotificationDaoImpl::DeleteByCalendarIdImpl(int64_t calendarId)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	handle->Begin(1);

	paf::string sql("");
	sql += "DELETE FROM ";
	sql += "tbl_calendar_notification";
	sql += " WHERE ";
	sql += "calendar_id";
	sql += " = ?";

	dbutil::Value values[1];
	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = calendarId;

	int ret = 0;
	if (handle->Execute(sql, 1, values, NULL, NULL, NULL) != 0)
		ret = 5;

	handle->Commit();
	return ret;
}

/* 0x8105d46a */
int NotificationDaoImpl::DeleteByCalendarId(int64_t calendarId)
{
	DeleteByCalendarIdImpl(calendarId);
	return 0;
}

/* 0x8105d474 */
int NotificationDaoImpl::DeleteExpiredImpl(const paf::rtc::DateTime &baseTime)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	handle->Begin(1);

	paf::string sql("");
	sql += "DELETE FROM ";
	sql += "tbl_calendar_notification";
	sql += " WHERE ";
	sql += "reminder_time";
	sql += " <= ?";

	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&baseTime, &tick);

	dbutil::Value values[1];
	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = static_cast<SceInt64>(tick);

	int ret = 0;
	if (handle->Execute(sql, 1, values, NULL, NULL, NULL) != 0)
		ret = 5;

	handle->Commit();
	return ret;
}

/* 0x8105d76e */
int NotificationDaoImpl::DeleteExpired()
{
	paf::rtc::Tick nowTick;
	paf::rtc::DateTime nowDt;
	paf::rtc::GetCurrentTick(&nowTick);
	paf::rtc::ConvertTickToDateTime(&nowTick, &nowDt, NULL);
	return DeleteExpiredImpl(nowDt);
}

/* 0x8105d7ae */
int NotificationDaoImpl::UpdateReminderTimeImpl(const paf::string &scheduleUid,
						const paf::string &recurrenceId,
						const paf::string &timeOffset,
						const paf::rtc::DateTime &reminderTime)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	handle->Begin(1);

	paf::string sql("");
	sql += "UPDATE ";
	sql += "tbl_calendar_notification";
	sql += " SET ";
	sql += "reminder_time";
	sql += " = ?";
	sql += " WHERE ";
	sql += "schedule_uid";
	sql += " = ?";
	sql += " AND ";
	sql += "recurrence_id";
	sql += " = ?";
	sql += " AND ";
	sql += "time_offset";
	sql += " = ?";

	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&reminderTime, &tick);

	dbutil::Value values[4];
	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = static_cast<SceInt64>(tick);
	values[1].type = SQLITE_TEXT;
	values[1].size = static_cast<int>(scheduleUid.size());
	values[1].data.text = scheduleUid.c_str();
	values[2].type = SQLITE_TEXT;
	values[2].size = static_cast<int>(recurrenceId.size());
	values[2].data.text = recurrenceId.c_str();
	values[3].type = SQLITE_TEXT;
	values[3].size = static_cast<int>(timeOffset.size());
	values[3].data.text = timeOffset.c_str();

	int ret = 0;
	if (handle->Execute(sql, 4, values, NULL, NULL, NULL) != 0)
		ret = 5;

	handle->Commit();
	return ret;
}

/* 0x8105de6a */
int NotificationDaoImpl::UpdateReminderTime(const paf::string &scheduleUid,
					    const paf::string &recurrenceId,
					    const paf::string &timeOffset,
					    const paf::rtc::DateTime &reminderTime)
{
	return UpdateReminderTimeImpl(scheduleUid, recurrenceId, timeOffset, reminderTime);
}

/* 0x8105de7a */
int NotificationDaoImpl::SetCalendarAvailableImpl(int64_t calendarId, bool available)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(1);
	handle->Begin(1);

	paf::string sql("");
	sql += "UPDATE ";
	sql += "tbl_calendar_notification";
	sql += " SET ";
	sql += "available";
	sql += " = ?";
	sql += " WHERE ";
	sql += "calendar_id";
	sql += " = ?";

	dbutil::Value values[2];
	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = available ? 1 : 0;
	values[1].type = SQLITE_INTEGER;
	values[1].data.integer = calendarId;

	int ret = 0;
	if (handle->Execute(sql, 2, values, NULL, NULL, NULL) != 0)
		ret = 5;

	handle->Commit();
	return ret;
}

/* 0x8105e2c8 */
int NotificationDaoImpl::SetCalendarAvailable(int64_t calendarId, bool available)
{
	return SetCalendarAvailableImpl(calendarId, available);
}

/* 0x8105e2dc */
int NotificationDaoImpl::ReadTextColumn(dbutil::RefPtr<dbutil::Record> &rec,
					const paf::string &colName, paf::string &outStr)
{
	if (rec.Get() == NULL)
		return 5;

	dbutil::Value val;
	if (rec->GetValue(colName, &val) != 0)
		return 5;

	SceSize maxLen;
	if (colName == "schedule_uid" || colName == "recurrence_id")
		maxLen = 1024;
	else if (colName == "time_offset")
		maxLen = 64;
	else
		return 5;

	const char *text = val.data.text;
	if (sce_paf_strlen(text) > maxLen) {
		outStr = "";
		return 6;
	}
	outStr = (text != NULL) ? text : "";
	return 0;
}

/* 0x8105e3d0 */
int NotificationDaoImpl::FindByReminderTimeImpl(const paf::rtc::DateTime &reminderTime,
						CalendarNotificationRecord &outRecord)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);

	paf::string sql("");
	sql += "SELECT ";
	sql += "reminder_id";
	sql += ", ";
	sql += "schedule_uid";
	sql += ", ";
	sql += "recurrence_id";
	sql += ", ";
	sql += "time_offset";
	sql += ", ";
	sql += "recurrence";
	sql += " FROM ";
	sql += "tbl_calendar_notification";
	sql += " WHERE ";
	sql += "reminder_time";
	sql += " = ?";
	sql += " AND ";
	sql += "available";
	sql += " = ?";

	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&reminderTime, &tick);

	dbutil::Value values[2];
	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = static_cast<SceInt64>(tick);
	values[1].type = SQLITE_INTEGER;
	values[1].data.integer = 1;

	dbutil::RowidResult result;
	if (handle->Execute(sql, 2, values, &result, NULL, NULL) != 0)
		return 5;

	if (static_cast<int>(result.m_rowids.size()) <= 0)
		return 1;

	static const char *const kNotifCols[4] = {
		"schedule_uid", "recurrence_id", "time_offset", "recurrence"
	};

	dbutil::RefPtr<dbutil::Record> rec;
	SceInt64 rowid = result.GetRowid(0);
	CalendarNotificationTime entry;
	int ret = 0;

	for (int i = 0; i < 4; ++i) {
		paf::string colName(kNotifCols[i]);
		if (result.OpenRecord(rowid, colName, &rec) != 0)
			return 5;

		if (colName == "schedule_uid") {
			dbutil::RefPtr<dbutil::Record> r = rec;
			ret = ReadTextColumn(r, colName, outRecord.scheduleUid);
		} else if (colName == "recurrence_id") {
			dbutil::RefPtr<dbutil::Record> r = rec;
			ret = ReadTextColumn(r, colName, outRecord.recurrenceId);
		} else if (colName == "time_offset") {
			dbutil::RefPtr<dbutil::Record> r = rec;
			ret = ReadTextColumn(r, colName, entry.timeOffset);
		} else if (colName == "recurrence") {
			dbutil::Value val;
			if (rec.Get() == NULL || rec->GetValue(colName, &val) != 0) {
				ret = 5;
			} else {
				ret = 0;
				outRecord.recurrence = (val.data.integer != 0);
			}
		}

		if (ret != 0)
			break;
	}

	if (ret == 0) {
		entry.time = reminderTime;
		outRecord.times.push_back(entry);
	}
	return ret;
}

/* 0x8105ee9c */
int NotificationDaoImpl::FindByReminderTime(const paf::rtc::DateTime &reminderTime,
					    CalendarNotificationRecord &outRecord)
{
	return FindByReminderTimeImpl(reminderTime, outRecord);
}

/* 0x8105eea4 */
int NotificationDaoImpl::HasExpiredRecurrenceImpl(const paf::rtc::DateTime &baseTime,
						  bool &outExists)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);

	paf::string sql("");
	sql += "SELECT count(*) FROM ";
	sql += "tbl_calendar_notification";
	sql += " WHERE ";
	sql += "reminder_time";
	sql += " <= ?";
	sql += " AND ";
	sql += "recurrence";
	sql += " = 1 ";

	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&baseTime, &tick);

	dbutil::Value values[1];
	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = static_cast<SceInt64>(tick);

	dbutil::RowidResult result;
	if (handle->Execute(sql, 1, values, &result, NULL, NULL) != 0) {
		outExists = false;
		return 5;
	}

	outExists = (result.GetRowid(0) > 0);
	return 0;
}

/* 0x8105f2ee */
int NotificationDaoImpl::HasExpiredRecurrence(bool &outExists)
{
	paf::rtc::Tick nowTick;
	paf::rtc::DateTime nowDt;
	paf::rtc::GetCurrentTick(&nowTick);
	paf::rtc::ConvertTickToDateTime(&nowTick, &nowDt, NULL);
	return HasExpiredRecurrenceImpl(nowDt, outExists);
}

/* 0x8105f33a */
int NotificationDaoImpl::FindExpiredRecurrencesImpl(
	paf::vector<CalendarNotificationRecord> &outRecords)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);

	paf::string sql("");
	sql += "SELECT ";
	sql += "reminder_id";
	sql += ", ";
	sql += "schedule_uid";
	sql += ", ";
	sql += "recurrence_id";
	sql += ", ";
	sql += "time_offset";
	sql += ", ";
	sql += "recurrence";
	sql += " FROM ";
	sql += "tbl_calendar_notification";
	sql += " WHERE ";
	sql += "recurrence";
	sql += " = 1 ";

	dbutil::RowidResult result;
	if (handle->Execute(sql, 0, NULL, &result, NULL, NULL) != 0)
		return 5;

	int rowCount = static_cast<int>(result.m_rowids.size());
	if (rowCount < 0)
		return 2;

	int ret = 0;
	static const char *const kNotifCols[4] = {
		"schedule_uid", "recurrence_id", "time_offset", "recurrence"
	};
	for (int row = 0; row < rowCount; ++row) {
		dbutil::RefPtr<dbutil::Record> rec;
		SceInt64 rowid = result.GetRowid(row);
		CalendarNotificationRecord record;
		CalendarNotificationTime entry;

		for (int i = 0; i < 4; ++i) {
			paf::string colName(kNotifCols[i]);
			if (result.OpenRecord(rowid, colName, &rec) != 0)
				return 5;

			if (colName == "schedule_uid") {
				dbutil::RefPtr<dbutil::Record> r = rec;
				ret = ReadTextColumn(r, colName, record.scheduleUid);
			} else if (colName == "recurrence_id") {
				dbutil::RefPtr<dbutil::Record> r = rec;
				ret = ReadTextColumn(r, colName, record.recurrenceId);
			} else if (colName == "time_offset") {
				dbutil::RefPtr<dbutil::Record> r = rec;
				ret = ReadTextColumn(r, colName, entry.timeOffset);
			} else if (colName == "recurrence") {
				dbutil::Value val;
				if (rec.Get() == NULL || rec->GetValue(colName, &val) != 0) {
					ret = 5;
				} else {
					ret = 0;
					record.recurrence = (val.data.integer != 0);
				}
			}

			if (ret != 0)
				break;
		}

		if (ret == 0) {
			record.times.push_back(entry);
			outRecords.push_back(record);
		}
	}
	return ret;
}

/* 0x8105fe70 */
int NotificationDaoImpl::FindExpiredRecurrences(
	paf::vector<CalendarNotificationRecord> &outRecords)
{
	return FindExpiredRecurrencesImpl(outRecords);
}

/* 0x8105fe78 */
int NotificationDaoImpl::GetUpcomingTimesImpl(const paf::rtc::DateTime & /*baseTime*/,
					      paf::vector<paf::rtc::DateTime> &outTimes,
					      uint16_t maxCount)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);

	paf::string sql("");
	sql += "SELECT ";
	sql += "reminder_id";
	sql += ", ";
	sql += "schedule_uid";
	sql += " FROM ";
	sql += "tbl_calendar_notification";
	sql += " WHERE ";
	sql += "available";
	sql += " = 1";
	sql += " ORDER BY ";
	sql += "reminder_time";
	sql += " ASC";

	dbutil::RowidResult result;
	if (handle->Execute(sql, 0, NULL, &result, NULL, NULL) != 0)
		return 5;

	int ret = 0;
	SceInt64 prevTick = 0;
	int rowCount = static_cast<int>(result.m_rowids.size());

	for (int row = 0; row < rowCount; ++row) {
		if (outTimes.size() >= maxCount)
			break;

		dbutil::RefPtr<dbutil::Record> rec;
		paf::string colName("reminder_time");
		SceInt64 rowid = result.GetRowid(row);
		result.OpenRecord(rowid, colName, &rec);
		if (rec.Get() == NULL) {
			ret = 5;
			continue;
		}

		dbutil::Value val;
		if (rec->GetValue(colName, &val) != 0) {
			ret = 5;
			continue;
		}

		SceInt64 tickVal = val.data.integer;
		if (tickVal != prevTick) {
			prevTick = tickVal;
			paf::rtc::Tick tick = static_cast<paf::rtc::Tick>(tickVal);
			paf::rtc::DateTime dt;
			paf::rtc::ConvertTickToDateTime(&tick, &dt, NULL);
			outTimes.push_back(dt);
		}
	}
	return ret;
}

/* 0x8106054e */
int NotificationDaoImpl::GetUpcomingTimes(const paf::rtc::DateTime &baseTime,
					  paf::vector<paf::rtc::DateTime> &outTimes,
					  uint16_t maxCount)
{
	return GetUpcomingTimesImpl(baseTime, outTimes, maxCount);
}

/* 0x81060558 */
int NotificationDaoImpl::CountByReminderTimeImpl(const paf::rtc::DateTime &reminderTime)
{
	paf::common::SharedPtr<CalendarDbHandle> handle =
		CalendarDbConnectionPool::Instance()->AcquireHandle(0);

	paf::string sql("");
	sql += "SELECT ";
	sql += "count(*)";
	sql += " FROM ";
	sql += "tbl_calendar_notification";
	sql += " WHERE ";
	sql += "reminder_time";
	sql += " = ?";
	sql += " AND ";
	sql += "available";
	sql += " = ?";

	paf::rtc::Tick tick;
	paf::rtc::ConvertDateTimeToTick(&reminderTime, &tick);

	dbutil::Value values[2];
	values[0].type = SQLITE_INTEGER;
	values[0].data.integer = static_cast<SceInt64>(tick);
	values[1].type = SQLITE_INTEGER;
	values[1].data.integer = 1;

	dbutil::RowidResult result;
	int count = -1;
	if (handle->Execute(sql, 2, values, &result, NULL, NULL) == 0)
		count = static_cast<int>(result.GetRowid(0));
	return count;
}

/* 0x81060a4c */
int NotificationDaoImpl::CountByReminderTime(const paf::rtc::DateTime &reminderTime)
{
	return CountByReminderTimeImpl(reminderTime);
}

/* 0x81060a54 */
NotificationScheduleProvider::NotificationScheduleProvider()
	: m_core(NULL)
{
}

/* 0x81060a68 / 0x81060a76 */
NotificationScheduleProvider::~NotificationScheduleProvider()
{
}

/* 0x81060a8c */
int NotificationScheduleProvider::Initialize()
{
	m_core = CalendarCoreManager::GetCore();
	return 0;
}

/* 0x81060a9a */
int NotificationScheduleProvider::Terminate()
{
	m_core = NULL;
	return 0;
}

/* 0x81060aa2 */
int NotificationScheduleProvider::QuerySchedules(
	const CalendarNotificationRecord &record, CalendarScheduleVec &outSchedules)
{
	CalendarScheduleQuery query;
	query.queryMode = 2;
	query.sortOrder = 1;
	query.recurrenceMode = 0;
	query.subQueryStage = 0;
	query.searchKeyword = "";
	query.accountFilter = 0;
	query.onlyVisibleCalendars = true;
	query.includeRecurrenceMaster = false;
	CalDateTimeInitZero(query.startDateTime);
	CalDateTimeInitZero(query.endDateTime);
	query.filterSchedules.clear();
	query.calendarIds.clear();
	query.dateTimes.Clear();
	query.pageOffset = 0;
	query.filterMode = 0;
	query.favoriteFilter = 0;
	query.searchFieldMask = 0;

	CalendarSchedule filterSched(NULL);
	filterSched.m_uid.Set(record.scheduleUid.c_str());
	filterSched.SetRecurrenceId(record.recurrenceId, -1, -1, 0);
	query.filterSchedules.push_back(filterSched);

	query.onlyVisibleCalendars = false;
	if (record.recurrence) {
		query.recurrenceMode = 1;
		query.recurrenceExpandMode = 1;
	} else {
		query.recurrenceMode = 0;
	}

	CalendarDateCalcItem dateItem;
	paf::rtc::DateTime dt = record.times[0].time;
	paf::rtc::Tick utcTick;
	paf::rtc::Tick localTick;
	paf::rtc::ConvertDateTimeToTick(&dt, &utcTick);
	paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	dateItem.m_dt = dt;
	query.startDateTime = dt;

	paf::rtc::Tick nextMonthTick;
	paf::rtc::TickAddMonths(&nextMonthTick, &utcTick, 1);
	paf::rtc::ConvertTickToDateTime(&nextMonthTick, &dt, NULL);
	query.endDateTime = dt;

	if (m_core == NULL)
		return 0;

	int ret = m_core->QuerySchedules(&dateItem, &outSchedules, &query);

	paf::rtc::DateTime checkDt = dt;
	paf::rtc::Tick checkTick;
	paf::rtc::Tick nextDayTick;
	paf::rtc::DateTime nextDayDt;
	paf::rtc::ConvertDateTimeToTick(&checkDt, &checkTick);
	paf::rtc::TickAddDays(&nextDayTick, &checkTick, 1);
	paf::rtc::ConvertTickToDateTime(&nextDayTick, &nextDayDt, NULL);

	if (nextDayDt.month != checkDt.month) {
		dateItem.m_dt = checkDt;
		query.startDateTime = checkDt;
		ret = m_core->QuerySchedules(&dateItem, &outSchedules, &query);
	}

	if (ret != 0) {
		sce_paf_printf_dummy();
		return 7;
	}
	return 0;
}

/* 0x81060f4c */
int NotificationScheduleProvider::GetNotificationSummaries(
	const CalendarNotificationRecord &record,
	paf::vector<CalendarNotificationSummary> &outSummaries)
{
	CalendarScheduleVec schedules;
	int ret = QuerySchedules(record, schedules);
	if (ret != 0)
		return ret;

	for (unsigned int i = 0; i < schedules.size(); ++i) {
		CalendarNotificationSummary item;
		item.scheduleUid = paf::string(schedules[i].m_uid.Get());
		item.summary = paf::string(schedules[i].m_summary.Get());
		item.startTime = schedules[i].m_dtStart.m_str;
		outSummaries.push_back(item);
	}
	return 0;
}

/* 0x810610fc */
int NotificationScheduleProvider::GetNextRecurrenceTime(
	const paf::string &scheduleUid, const paf::string &recurrenceId,
	const paf::datetime::DateTime &baseTime, paf::datetime::DateTime &outNextTime)
{
	if (m_core != NULL)
		m_core->GetNextRecurrenceTime(scheduleUid, recurrenceId, outNextTime, baseTime);
	return 0;
}
