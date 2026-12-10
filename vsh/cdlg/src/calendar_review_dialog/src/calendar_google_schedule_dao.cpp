/*
 * Sony CalendarCore GoogleScheduleDao (0x81072228..0x81072d90).
 */
#include "calendar_collection_google_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

/* 0x81072228 */
GoogleScheduleDao::GoogleScheduleDao(const ScheduleSyncState &state)
	: ScheduleDaoBase(state)
{
}

/* 0x81072240 / 0x8107225c */
GoogleScheduleDao::~GoogleScheduleDao()
{
}

/* 0x8107227c */
int GoogleScheduleDao::InsertSchedule(const CalendarAccount * /*account*/,
				      const paf::string * /*collectionHref*/,
				      CalendarSchedule * /*schedule*/,
				      void * /*outParam*/)
{
	return 0;
}

/* 0x81072280 */
int GoogleScheduleDao::UpdateSchedule(const CalendarAccount * /*account*/,
				      const paf::string * /*collectionHref*/,
				      CalendarScheduleVec * /*schedules*/,
				      void * /*outParam*/)
{
	return 0;
}

/* 0x81072284 */
int GoogleScheduleDao::DeleteSchedule(const CalendarAccount * /*account*/,
				      const paf::string * /*collectionHref*/,
				      const CalendarSchedule * /*schedule*/)
{
	return 0;
}

/* 0x81072288 */
int GoogleScheduleDao::DeleteByCalendarId(uint16_t /*calendarId*/)
{
	return 0;
}

/* 0x8107228c */
int GoogleScheduleDao::DeleteByUidList(uint16_t /*calendarId*/, void * /*uidList*/,
				       void * /*param*/)
{
	return 0;
}
