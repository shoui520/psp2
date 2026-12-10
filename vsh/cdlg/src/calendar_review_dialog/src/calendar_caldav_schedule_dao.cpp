/*
 * Sony CalendarCore ScheduleSyncState and CalDavScheduleDao
 * (0x81057924..0x81058ce4).
 */
#include "calendar_schedule_dao.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

/* 0x81057924 */
ScheduleSyncState::ScheduleSyncState()
	: m_providerType(0),
	  m_accountName(),
	  m_serverUrl(" "),
	  m_collectionHref(" "),
	  m_syncToken(" "),
	  m_ctag("0"),
	  m_status(-1)
{
}

/* 0x810579bc / 0x81057a52 */
ScheduleSyncState::~ScheduleSyncState()
{
}

/* 0x81057a64 */
CalDavScheduleDao::CalDavScheduleDao(const ScheduleSyncState &state)
	: ScheduleDaoBase(state),
	  m_client(new CalDavClient())
{
}

/* 0x81057a90 / 0x81057abc */
CalDavScheduleDao::~CalDavScheduleDao()
{
	if (m_client != NULL)
		delete m_client;
}

/* 0x81057aec */
int CalDavScheduleDao::InsertSchedule(const CalendarAccount *account,
				      const paf::string *collectionHref,
				      CalendarSchedule *schedule, void * /*outParam*/)
{
	CalDavRequestContext ctx = CalBuildCalDavRequestContextWithOrigin(
		account, *collectionHref, paf::string(""));

	CalendarScheduleVec schedules;
	schedules.push_back(*schedule);

	paf::string outIcs("");
	return m_client->PutSchedules(&ctx, &schedules, true, &outIcs);
}

/* 0x81057cda */
int CalDavScheduleDao::UpdateSchedule(const CalendarAccount *account,
				      const paf::string *collectionHref,
				      CalendarScheduleVec *schedules, void * /*outParam*/)
{
	paf::string outIcs("");
	CalDavRequestContext ctx = CalBuildCalDavRequestContextWithOrigin(
		account, *collectionHref, paf::string(""));

	CalDavResourceRef ref;
	ref.etag = "";
	ref.href = "";

	paf::string resourceEtag((*schedules)[0].m_etag.Get());
	ref.href = (*collectionHref) + resourceEtag;

	int ret = m_client->FetchEvent(&ctx, &ref, &outIcs);
	if (ret == 0)
		ret = m_client->PutSchedules(&ctx, schedules, false, &outIcs);
	return ret;
}

/* 0x81058026 */
int CalDavScheduleDao::DeleteSchedule(const CalendarAccount *account,
				      const paf::string *collectionHref,
				      const CalendarSchedule *schedule)
{
	CalDavRequestContext ctx = CalBuildCalDavRequestContextWithOrigin(
		account, *collectionHref, paf::string(""));
	return m_client->DeleteSchedule(&ctx, schedule);
}

/* 0x810581b4 */
int CalDavScheduleDao::DeleteByCalendarId(uint16_t /*calendarId*/)
{
	return 0;
}

/* 0x810581b8 */
int CalDavScheduleDao::DeleteByUidList(uint16_t /*calendarId*/, void * /*uidList*/,
				       void * /*param*/)
{
	return 0;
}
