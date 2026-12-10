/*
 * Sony CalendarCore LocalScheduleDao (0x81058ce4..0x81059d04).
 */
#include "calendar_schedule_dao.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

static const int kCalErrScheduleDbFailed = static_cast<int>(0x80108630u);
static const int kCalErrScheduleInsertFailed = static_cast<int>(0x80108690u);
static const int kCalErrScheduleLimitExceeded = static_cast<int>(0x80108621u);

/* 0x81058ce4 */
LocalScheduleDao::LocalScheduleDao(const ScheduleSyncState &state)
	: ScheduleDaoBase(state)
{
	m_sqlDao = ScheduleDaoSqlLocator::GetDao();
}

/* 0x81058d04 / 0x81058d24 */
LocalScheduleDao::~LocalScheduleDao()
{
	ScheduleDaoSqlLocator::DestroyInstance();
}

/* 0x81058d48 */
int LocalScheduleDao::SyncSchedules(uint16_t calendarId, void *outResult)
{
	m_sqlDao->SyncSchedules(calendarId, outResult);
	return 0;
}

/* 0x81058d58 */
int LocalScheduleDao::PrepareQuery(CalendarScheduleQuery *query, void *outResult)
{
	if (m_sqlDao->PrepareQuery(query, outResult) != 0)
		return kCalErrScheduleDbFailed;
	return 0;
}

/* 0x81058d74 */
int LocalScheduleDao::QueryByDate(const CalendarDateCalcItem *dateItem,
				  CalendarScheduleVec *outSchedules,
				  CalendarScheduleQuery *query)
{
	if (m_sqlDao->QueryByDate(dateItem, outSchedules, query) != 0)
		return kCalErrScheduleDbFailed;
	return 0;
}

/* 0x81058d90 */
int LocalScheduleDao::QueryByFilter(void *param)
{
	if (m_sqlDao->QueryByFilter(param) != 0)
		return kCalErrScheduleDbFailed;
	return 0;
}

/* 0x81058dac */
bool LocalScheduleDao::QueryHasSchedule(void *param)
{
	return m_sqlDao->QueryHasSchedule(param);
}

/* 0x81058db8 */
int LocalScheduleDao::QueryRecurringCount()
{
	return m_sqlDao->QueryRecurringCount();
}

/* 0x81058dc4 */
int LocalScheduleDao::QueryCount(void *param)
{
	return m_sqlDao->QueryCount(param);
}

/* 0x81058dd0 */
int LocalScheduleDao::QueryTotalCount(bool flag)
{
	return m_sqlDao->QueryTotalCount(flag);
}

/* 0x81058dde */
int LocalScheduleDao::ResetQueryState(const paf::string *cutoffCompact)
{
	return m_sqlDao->ResetQueryState(cutoffCompact);
}

/* 0x81058dea */
int LocalScheduleDao::GetNextRecurrenceTime(const paf::string *uid,
					    const paf::string *recurrenceId,
					    paf::datetime::DateTime *outNextTime,
					    const paf::datetime::DateTime *baseTime,
					    void *extra)
{
	return m_sqlDao->GetNextRecurrenceTime(uid, recurrenceId, outNextTime, baseTime, extra);
}

/* 0x81058e02 */
int LocalScheduleDao::SyncCalendarBatch(uint16_t calendarId, void *insertList,
					void *updateList, void *deleteList,
					void *syncResult, bool fullSync)
{
	return m_sqlDao->SyncCalendarBatch(calendarId, insertList, updateList,
					   deleteList, syncResult, fullSync);
}

/* 0x81058e22 */
int LocalScheduleDao::UpdateScheduleBatch(void *schedules)
{
	return m_sqlDao->UpdateScheduleBatch(schedules);
}

/* 0x81058e2e */
int LocalScheduleDao::SyncScheduleChanges(void *schedules, void *outCount)
{
	return m_sqlDao->SyncScheduleChanges(schedules, outCount);
}

/* 0x81058e3a */
int LocalScheduleDao::MergeScheduleBatch(void *schedules, void *outProcessed,
					 void *outFailed)
{
	return m_sqlDao->MergeScheduleBatch(schedules, outProcessed, outFailed);
}

/* 0x81058e46 */
int LocalScheduleDao::InsertSchedule(const CalendarAccount * /*account*/,
				     const paf::string * /*collectionHref*/,
				     CalendarSchedule *schedule, void * /*outParam*/)
{
	int ret = m_sqlDao->InsertSchedule(schedule);
	if (ret != 0) {
		if (ret == kCalErrScheduleLimitExceeded)
			return kCalErrScheduleLimitExceeded;
		return kCalErrScheduleInsertFailed;
	}
	return 0;
}

/* 0x81058e72 */
int LocalScheduleDao::UpdateSchedule(const CalendarAccount * /*account*/,
				     const paf::string * /*collectionHref*/,
				     CalendarScheduleVec *schedules, void *outParam)
{
	return m_sqlDao->UpdateSchedule(&(*schedules)[0], outParam);
}

/* 0x81058e92 */
int LocalScheduleDao::DeleteSchedule(const CalendarAccount * /*account*/,
				     const paf::string * /*collectionHref*/,
				     const CalendarSchedule *schedule)
{
	if (m_sqlDao->DeleteSchedule(*schedule) != 0)
		return kCalErrScheduleDbFailed;
	return 0;
}

/* 0x8105914a */
int LocalScheduleDao::DeleteByCalendarId(uint16_t calendarId)
{
	if (m_sqlDao->DeleteByCalendarId(calendarId) != 0)
		return kCalErrScheduleDbFailed;
	return 0;
}

/* 0x81059168 */
int LocalScheduleDao::DeleteByUidList(uint16_t calendarId, void *uidList, void *param)
{
	if (m_sqlDao->DeleteByUidList(calendarId, uidList, param) != 0)
		return kCalErrScheduleDbFailed;
	return 0;
}

/* 0x81059186 */
int LocalScheduleDao::GetCountByMode(int mode)
{
	return m_sqlDao->GetCountByMode(mode);
}

/* 0x81059192 */
int LocalScheduleDao::GetFavoriteSchedules(void *queryParam, void *outSchedules,
					   void *outInfo)
{
	return m_sqlDao->GetFavoriteSchedules(queryParam, outSchedules, outInfo);
}

/* 0x8105919e */
int LocalScheduleDao::GetNewSchedules(void *queryParam, void *outSchedules,
				      void *outInfo)
{
	return m_sqlDao->GetNewSchedules(queryParam, outSchedules, outInfo);
}

/* 0x810591aa */
int LocalScheduleDao::GetCalendarIdList(void *filterSpec, void *querySpec)
{
	return m_sqlDao->GetCalendarIdList(filterSpec, querySpec);
}

/* 0x810591b6 */
int LocalScheduleDao::InsertRecurrenceException(CalendarSchedule *schedule, void *param,
						bool flag)
{
	return m_sqlDao->InsertRecurrenceException(schedule, param, flag);
}

/* 0x810591c4 */
int LocalScheduleDao::DeleteRecurrenceByCalendar(uint16_t calendarId, void *param)
{
	return m_sqlDao->DeleteRecurrenceByCalendar(calendarId, param);
}

/* 0x810591d2 */
int LocalScheduleDao::DeleteRecurrenceByUid(const paf::string *uid)
{
	return m_sqlDao->DeleteRecurrenceByUid(uid);
}

/* 0x810591de */
bool LocalScheduleDao::CheckScheduleExists(void *param)
{
	return m_sqlDao->CheckScheduleExists(param);
}

/* 0x810591ea */
int LocalScheduleDao::UpdateScheduleFavorite(void *param)
{
	return m_sqlDao->UpdateScheduleFavorite(param);
}

/* 0x810591f6 */
int LocalScheduleDao::VacuumSchedules()
{
	return m_sqlDao->VacuumSchedules();
}
