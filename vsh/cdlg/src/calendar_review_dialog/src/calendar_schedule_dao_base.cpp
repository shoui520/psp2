/*
 * Sony CalendarCore ScheduleDaoBase default virtual implementations
 * (0x81078930..0x8107951a).
 */
#include "calendar_schedule_dao.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

/* 0x81078930 / 0x81078992 */
ScheduleDaoBase::ScheduleDaoBase(const ScheduleSyncState &state)
	: m_syncState()
{
	m_syncState.m_providerType = state.m_providerType;
	m_syncState.m_accountName = state.m_accountName;
	m_syncState.m_serverUrl = state.m_serverUrl;
	m_syncState.m_collectionHref = state.m_collectionHref;
	m_syncState.m_syncToken = state.m_syncToken;
	m_syncState.m_ctag = state.m_ctag;
	m_syncState.m_status = state.m_status;
}

/* 0x8107899a / 0x810789c2 / 0x810789ee */
ScheduleDaoBase::~ScheduleDaoBase()
{
}

/* 0x810f211c */
ScheduleSyncState ScheduleDaoBase::GetSyncState() const
{
	return m_syncState;
}

/* 0x810f2198 */
int ScheduleDaoBase::PrepareQuery(CalendarScheduleQuery * /*query*/, void * /*outResult*/)
{
	return 0;
}

/* 0x810f219c */
int ScheduleDaoBase::QueryByDate(const CalendarDateCalcItem * /*dateItem*/,
				 CalendarScheduleVec * /*outSchedules*/,
				 CalendarScheduleQuery * /*query*/)
{
	return 0;
}

/* 0x810f21a0 */
int ScheduleDaoBase::QueryByFilter(void * /*param*/)
{
	return 0;
}

/* 0x810f21a4 */
bool ScheduleDaoBase::QueryHasSchedule(void * /*param*/)
{
	return false;
}

/* 0x810f21a8 */
int ScheduleDaoBase::QueryRecurringCount()
{
	return 0;
}

/* 0x810f21ac */
int ScheduleDaoBase::QueryCount(void * /*param*/)
{
	return 0;
}

/* 0x810f21b0 */
int ScheduleDaoBase::QueryTotalCount(bool /*flag*/)
{
	return 0;
}

/* 0x810f3fc8 */
int ScheduleDaoBase::SyncSchedules(uint16_t /*calendarId*/, void * /*outResult*/)
{
	return 0;
}

/* 0x810f4bc8 */
int ScheduleDaoBase::InsertSchedule(const CalendarAccount * /*account*/,
				    const paf::string * /*collectionHref*/,
				    CalendarSchedule * /*schedule*/, void * /*outParam*/)
{
	return 0;
}

/* 0x810f4bcc */
int ScheduleDaoBase::UpdateSchedule(const CalendarAccount * /*account*/,
				    const paf::string * /*collectionHref*/,
				    CalendarScheduleVec * /*schedules*/, void * /*outParam*/)
{
	return 0;
}

/* 0x810f4bd0 */
int ScheduleDaoBase::DeleteSchedule(const CalendarAccount * /*account*/,
				    const paf::string * /*collectionHref*/,
				    const CalendarSchedule * /*schedule*/)
{
	return 0;
}

/* 0x810f4bd4 */
int ScheduleDaoBase::DeleteByCalendarId(uint16_t /*calendarId*/)
{
	return 0;
}

/* 0x810f4bd8 */
int ScheduleDaoBase::DeleteByUidList(uint16_t /*calendarId*/, void * /*uidList*/,
				     void * /*param*/)
{
	return 0;
}

/* 0x810f21b4 */
int ScheduleDaoBase::GetCountByMode(int /*mode*/)
{
	return 0;
}

/* 0x810f21b8 */
int ScheduleDaoBase::GetCalendarIdList(void * /*filterSpec*/, void * /*querySpec*/)
{
	return 0;
}

/* 0x810f21bc */
int ScheduleDaoBase::ResetQueryState(const paf::string * /*cutoffCompact*/)
{
	return 0;
}

/* 0x810f21c0 */
int ScheduleDaoBase::GetFavoriteSchedules(void * /*queryParam*/, void * /*outSchedules*/,
					  void * /*outInfo*/)
{
	return 0;
}

/* 0x810f21c4 */
int ScheduleDaoBase::GetNewSchedules(void * /*queryParam*/, void * /*outSchedules*/,
				     void * /*outInfo*/)
{
	return 0;
}

/* 0x810f21c8 */
int ScheduleDaoBase::GetNextRecurrenceTime(const paf::string * /*uid*/,
					   const paf::string * /*recurrenceId*/,
					   paf::datetime::DateTime * /*outNextTime*/,
					   const paf::datetime::DateTime * /*baseTime*/,
					   void * /*extra*/)
{
	return 0;
}

/* 0x810f21cc */
int ScheduleDaoBase::InsertRecurrenceException(CalendarSchedule * /*schedule*/,
					       void * /*param*/, bool /*flag*/)
{
	return 0;
}

/* 0x810f21d0 */
int ScheduleDaoBase::DeleteRecurrenceByCalendar(uint16_t /*calendarId*/, void * /*param*/)
{
	return 0;
}

/* 0x810f21d4 */
int ScheduleDaoBase::DeleteRecurrenceByUid(const paf::string * /*uid*/)
{
	return 0;
}

/* 0x810f21d8 */
int ScheduleDaoBase::SyncCalendarBatch(uint16_t /*calendarId*/, void * /*insertList*/,
				       void * /*updateList*/, void * /*deleteList*/,
				       void * /*syncResult*/, bool /*fullSync*/)
{
	return 0;
}

/* 0x810f21dc */
int ScheduleDaoBase::UpdateScheduleBatch(void * /*schedules*/)
{
	return 0;
}

/* 0x810f21e0 */
int ScheduleDaoBase::SyncScheduleChanges(void * /*schedules*/, void * /*outCount*/)
{
	return 0;
}

/* 0x810f21e4 */
int ScheduleDaoBase::MergeScheduleBatch(void * /*schedules*/, void * /*outProcessed*/,
					void * /*outFailed*/)
{
	return 0;
}

/* 0x810f21e8 */
bool ScheduleDaoBase::CheckScheduleExists(void * /*param*/)
{
	return false;
}

/* 0x810f21ec */
int ScheduleDaoBase::UpdateScheduleFavorite(void * /*param*/)
{
	return 0;
}

/* 0x810f21f0 */
int ScheduleDaoBase::VacuumSchedules()
{
	return 0;
}
