/*
 * Sony CalendarCore ScheduleDaoSqlBase (0x810c7e22..0x810c7ef0, vtable 0x8112C4AC).
 * Default-return base class for ScheduleDaoSql implementing IScheduleDaoSql
 * (0x8112C420) except QueryHasSchedule (slot 13, pure virtual).
 */
#include "calendar_schedule_dao.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_core_const.h"

/* 0x810c7e22 */
ScheduleDaoSqlBase::ScheduleDaoSqlBase()
{
}

/* 0x810c7e30 / 0x810c7e3e / 0x810c7e52 */
ScheduleDaoSqlBase::~ScheduleDaoSqlBase()
{
}

/* 0x810c7e60 */
void ScheduleDaoSqlBase::Lock()
{
}

/* 0x810c7e62 */
void ScheduleDaoSqlBase::Unlock()
{
}

/* 0x810c7e64 */
int ScheduleDaoSqlBase::SyncSchedules(uint16_t calendarId, void *outResult)
{
	(void)calendarId;
	(void)outResult;
	return 0;
}

/* 0x810c7e68 */
int ScheduleDaoSqlBase::InsertSchedule(CalendarSchedule *schedule)
{
	(void)schedule;
	return 0;
}

/* 0x810c7e6c */
int ScheduleDaoSqlBase::UpdateSchedule(CalendarSchedule *schedule, void *param)
{
	(void)schedule;
	(void)param;
	return 0;
}

/* 0x810c7e70 */
int ScheduleDaoSqlBase::DeleteSchedule(CalendarSchedule schedule)
{
	(void)schedule;
	return 0;
}

/* 0x810c7e74 */
int ScheduleDaoSqlBase::DeleteByCalendarId(uint16_t calendarId)
{
	(void)calendarId;
	return 0;
}

/* 0x810c7e78 */
int ScheduleDaoSqlBase::DeleteByUidList(uint16_t calendarId, void *uidList, void *param)
{
	(void)calendarId;
	(void)uidList;
	(void)param;
	return 0;
}

/* 0x810c7e7c */
int ScheduleDaoSqlBase::PrepareQuery(CalendarScheduleQuery *query, void *outResult)
{
	(void)query;
	(void)outResult;
	return 0;
}

/* 0x810c7e80 */
int ScheduleDaoSqlBase::QueryByDate(const CalendarDateCalcItem *dateItem,
				    CalendarScheduleVec *outSchedules,
				    CalendarScheduleQuery *query)
{
	(void)dateItem;
	(void)outSchedules;
	(void)query;
	return 0;
}

/* 0x810c7e84 */
int ScheduleDaoSqlBase::QueryByFilter(void *param)
{
	(void)param;
	return 0;
}

/* 0x810c7e88 */
int ScheduleDaoSqlBase::QueryRecurringCount()
{
	return 0;
}

/* 0x810c7e8c */
int ScheduleDaoSqlBase::QueryCount(void *param)
{
	(void)param;
	return 0;
}

/* 0x810c7e90 */
int ScheduleDaoSqlBase::QueryTotalCount(bool flag)
{
	(void)flag;
	return 0;
}

/* 0x810c7e94 */
int ScheduleDaoSqlBase::ResetQueryState(const paf::string *cutoffCompact)
{
	(void)cutoffCompact;
	return 0;
}

/* 0x810c7e98 */
int ScheduleDaoSqlBase::InsertRecurrenceException(CalendarSchedule *schedule, void *param,
						  bool flag)
{
	(void)schedule;
	(void)param;
	(void)flag;
	return 0;
}

/* 0x810c7e9c */
int ScheduleDaoSqlBase::DeleteRecurrenceByCalendar(uint16_t calendarId, void *param)
{
	(void)calendarId;
	(void)param;
	return 0;
}

/* 0x810c7ea0 */
int ScheduleDaoSqlBase::DeleteRecurrenceByUid(const paf::string *uid)
{
	(void)uid;
	return 0;
}

/* 0x810c7ea4 */
int ScheduleDaoSqlBase::GetNextRecurrenceTime(const paf::string *uid,
					      const paf::string *recurrenceId,
					      paf::datetime::DateTime *outNextTime,
					      const paf::datetime::DateTime *baseTime,
					      void *extra)
{
	(void)uid;
	(void)recurrenceId;
	(void)outNextTime;
	(void)baseTime;
	(void)extra;
	return 0;
}

/* 0x810c7ea8 */
int ScheduleDaoSqlBase::SyncCalendarBatch(uint16_t calendarId, void *insertList,
					  void *updateList, void *deleteList,
					  void *syncResult, bool fullSync)
{
	(void)calendarId;
	(void)insertList;
	(void)updateList;
	(void)deleteList;
	(void)syncResult;
	(void)fullSync;
	return 0;
}

/* 0x810c7eac */
int ScheduleDaoSqlBase::UpdateScheduleBatch(void *schedules)
{
	(void)schedules;
	return 0;
}

/* 0x810c7eb0 */
int ScheduleDaoSqlBase::SyncScheduleChanges(void *schedules, void *outCount)
{
	(void)schedules;
	(void)outCount;
	return 0;
}

/* 0x810c7eb4 */
int ScheduleDaoSqlBase::MergeScheduleBatch(void *schedules, void *outProcessed,
					   void *outFailed)
{
	(void)schedules;
	(void)outProcessed;
	(void)outFailed;
	return 0;
}

/* 0x810c7eb8 */
int ScheduleDaoSqlBase::GetCountByMode(int mode)
{
	(void)mode;
	return 0;
}

/* 0x810c7ebc */
int ScheduleDaoSqlBase::GetFavoriteSchedules(void *queryParam, void *outSchedules,
					     void *outInfo)
{
	(void)queryParam;
	(void)outSchedules;
	(void)outInfo;
	return 0;
}

/* 0x810c7ec0 */
int ScheduleDaoSqlBase::GetNewSchedules(void *queryParam, void *outSchedules,
					void *outInfo)
{
	(void)queryParam;
	(void)outSchedules;
	(void)outInfo;
	return 0;
}

/* 0x810c7ec4 */
int ScheduleDaoSqlBase::GetCalendarIdList(void *filterSpec, void *querySpec)
{
	(void)filterSpec;
	(void)querySpec;
	return 0;
}

/* 0x810c7ec8 */
bool ScheduleDaoSqlBase::CheckScheduleExists(void *param)
{
	(void)param;
	return false;
}

/* 0x810c7ecc */
int ScheduleDaoSqlBase::UpdateScheduleFavorite(void *param)
{
	(void)param;
	return 0;
}

/* 0x810c7ed0 */
int ScheduleDaoSqlBase::VacuumSchedules()
{
	return 0;
}
