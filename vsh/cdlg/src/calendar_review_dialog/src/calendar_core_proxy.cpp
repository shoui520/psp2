/*
 * Sony CalendarCore CalendarCoreProxy (0x8103154c..0x8103190a, -O2).
 */
#include "calendar_storage_types.h"
#include "cal_core_const.h"
#include "cal_tz_const.h"

/* 0x8103154c */
CalendarCoreProxy::CalendarCoreProxy()
{
	m_impl = CalendarCoreManager::GetCoreImpl();
}

/* 0x81031568 / 0x81031576 */
CalendarCoreProxy::~CalendarCoreProxy()
{
}

/* 0x8103158c */
int CalendarCoreProxy::Initialize(const CalendarCoreInitParam &param)
{
	return m_impl->Initialize(param);
}

/* 0x81031598 */
int CalendarCoreProxy::Terminate()
{
	int ret = 0;
	if (m_impl != NULL)
		ret = m_impl->Terminate();
	return ret;
}

/* 0x810315ac */
int CalendarCoreProxy::ResetStorage()
{
	int ret = 0;
	if (m_impl != NULL)
		ret = m_impl->ResetStorage();
	return ret;
}

/* 0x810315c0 */
int CalendarCoreProxy::SyncAllAccounts(paf::vector<int64_t> *outFailedAccountIds,
				       CollectionSyncResult *syncResult)
{
	return m_impl->SyncAllAccounts(outFailedAccountIds, syncResult);
}

/* 0x810315cc */
int CalendarCoreProxy::SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param)
{
	return m_impl->SyncAccountSchedules(accountId, param);
}

/* 0x810315e0 */
int CalendarCoreProxy::SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param)
{
	return m_impl->SyncCollectionSchedules(calendarId, param);
}

/* 0x810315ee */
int CalendarCoreProxy::AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer)
{
	return m_impl->AuthenticateAccount(init, observer);
}

/* 0x810315fa */
int CalendarCoreProxy::GetAccountById(int64_t accountId, CalendarAccount *outAccount)
{
	return m_impl->GetAccountById(accountId, outAccount);
}

/* 0x8103160e */
int CalendarCoreProxy::GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount)
{
	return m_impl->GetAccountByCalendarId(calendarId, outAccount);
}

/* 0x8103161c */
int CalendarCoreProxy::CopyAccounts(paf::vector<CalendarAccount> *outAccounts)
{
	return m_impl->CopyAccounts(outAccounts);
}

/* 0x81031628 */
int CalendarCoreProxy::GetAccountList(CalendarAccountList *outList)
{
	return m_impl->GetAccountList(outList);
}

/* 0x81031634 */
int CalendarCoreProxy::RefreshAccountById(int64_t accountId, const paf::string &password)
{
	return m_impl->RefreshAccountById(accountId, password);
}

/* 0x81031648 */
int CalendarCoreProxy::DeleteAccount(int64_t accountId)
{
	return m_impl->DeleteAccount(accountId);
}

/* 0x81031654 */
int CalendarCoreProxy::GetIsOperatingRecommended(bool *outVal)
{
	return m_impl->GetIsOperatingRecommended(outVal);
}

/* 0x81031660 */
int CalendarCoreProxy::GetIsNotifiedRecommended(bool *outVal)
{
	return m_impl->GetIsNotifiedRecommended(outVal);
}

/* 0x8103166c */
int CalendarCoreProxy::SetIsNotifiedRecommended(bool val)
{
	return m_impl->SetIsNotifiedRecommended(val);
}

/* 0x8103167a */
int CalendarCoreProxy::GetExistUnseenRecommended(bool *outVal)
{
	return m_impl->GetExistUnseenRecommended(outVal);
}

/* 0x81031686 */
int CalendarCoreProxy::SetExistUnseenRecommended(const bool *val)
{
	return m_impl->SetExistUnseenRecommended(val);
}

/* 0x81031692 */
bool CalendarCoreProxy::HasCollections()
{
	return m_impl->HasCollections();
}

/* 0x8103169e */
int CalendarCoreProxy::AddCollection(const CalendarCollectionInitParam *param)
{
	return m_impl->AddCollection(param);
}

/* 0x810316aa */
int CalendarCoreProxy::DeleteCollectionById(uint16_t calendarId)
{
	return m_impl->DeleteCollectionById(calendarId);
}

/* 0x810316b8 */
int CalendarCoreProxy::GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				      CollectionSyncResult *syncResult)
{
	return m_impl->GetCollections(outCols, mode, syncResult);
}

/* 0x810316c4 */
int CalendarCoreProxy::GetCollectionList(CalendarList *outList, int32_t mode,
					 CollectionSyncResult *syncResult)
{
	return m_impl->GetCollectionList(outList, mode, syncResult);
}

/* 0x810316d0 */
int CalendarCoreProxy::GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter)
{
	return m_impl->GetCollectionListByFilter(outList, filter);
}

/* 0x810316dc */
int CalendarCoreProxy::GetCollectionById(uint16_t calendarId, CalendarCollection *outCol)
{
	return m_impl->GetCollectionById(calendarId, outCol);
}

/* 0x810316ea */
int CalendarCoreProxy::UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
					 int32_t updateKind)
{
	return m_impl->UpdateCollections(params, updateKind);
}

/* 0x810316f6 */
int CalendarCoreProxy::SyncAccountCollections(int64_t accountId)
{
	return m_impl->SyncAccountCollections(accountId);
}

/* 0x81031702 */
int CalendarCoreProxy::UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
						int32_t updateKind)
{
	return m_impl->UpdateChangedCollections(cols, updateKind);
}

/* 0x8103170e */
int CalendarCoreProxy::UpdateRecommendedCollection(CalendarCollection *col)
{
	return m_impl->UpdateRecommendedCollection(col);
}

/* 0x8103171a */
int CalendarCoreProxy::InsertSchedules(CalendarScheduleVec *schedules)
{
	return m_impl->InsertSchedules(schedules);
}

/* 0x81031726 */
int CalendarCoreProxy::UpdateSchedules(CalendarScheduleVec *schedules)
{
	return m_impl->UpdateSchedules(schedules);
}

/* 0x81031734 */
int CalendarCoreProxy::ReplaceSchedules(CalendarScheduleVec *schedules)
{
	return m_impl->ReplaceSchedules(schedules);
}

/* 0x81031742 */
int CalendarCoreProxy::UpdateSingleSchedule(const CalendarSchedule &schedule)
{
	return m_impl->UpdateSingleSchedule(schedule);
}

/* 0x81031750 */
int CalendarCoreProxy::DeleteSchedule(CalendarSchedule *schedule)
{
	return m_impl->DeleteSchedule(schedule);
}

/* 0x8103175e */
int CalendarCoreProxy::DeleteSchedulesByCalendar(uint16_t calendarId)
{
	return m_impl->DeleteSchedulesByCalendar(calendarId);
}

/* 0x8103176e */
int CalendarCoreProxy::PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult)
{
	return m_impl->PrepareScheduleQuery(query, outResult);
}

/* 0x8103177c */
int CalendarCoreProxy::QuerySchedules(const CalendarDateCalcItem *dateItem,
				      CalendarScheduleVec *outSchedules,
				      CalendarScheduleQuery *query)
{
	return m_impl->QuerySchedules(dateItem, outSchedules, query);
}

/* 0x8103178a */
int CalendarCoreProxy::QuerySchedulesDefault(CalendarScheduleVec *outSchedules)
{
	return m_impl->QuerySchedulesDefault(outSchedules);
}

/* 0x81031798 */
int CalendarCoreProxy::QueryUpcomingSchedules(const paf::rtc::DateTime *baseDate,
					      int32_t accountFilter, void *outResult)
{
	return m_impl->QueryUpcomingSchedules(baseDate, accountFilter, outResult);
}

/* 0x810317a6 */
int CalendarCoreProxy::QueryRecurringCount()
{
	return m_impl->QueryRecurringCount();
}

/* 0x810317b4 */
int CalendarCoreProxy::GetCalendarIdList(void *filterSpec, void *querySpec)
{
	return m_impl->GetCalendarIdList(filterSpec, querySpec);
}

/* 0x810317c2 */
int CalendarCoreProxy::InsertIconImage(uint16_t calendarId, const void *data, SceSize size)
{
	return m_impl->InsertIconImage(calendarId, data, size);
}

/* 0x810317d2 */
int CalendarCoreProxy::FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize)
{
	return m_impl->FindIconImage(calendarId, outData, outSize);
}

/* 0x810317e2 */
int CalendarCoreProxy::DeleteIconImage(uint16_t calendarId)
{
	return m_impl->DeleteIconImage(calendarId);
}

/* 0x810317f2 */
int CalendarCoreProxy::GetCountByMode(int mode)
{
	return m_impl->GetCountByMode(mode);
}

/* 0x81031800 */
int CalendarCoreProxy::GetIsInitFinished(bool *outVal)
{
	return m_impl->GetIsInitFinished(outVal);
}

/* 0x8103180e */
int CalendarCoreProxy::MarkInitFinished()
{
	return m_impl->MarkInitFinished();
}

/* 0x8103181c */
int CalendarCoreProxy::InitDefaultAccountsAndCollections()
{
	return m_impl->InitDefaultAccountsAndCollections();
}

/* 0x8103182a */
int CalendarCoreProxy::ResetQueryState(const paf::string *cutoffCompact)
{
	return m_impl->ResetQueryState(cutoffCompact);
}

/* 0x81031838 */
int CalendarCoreProxy::GetFavoriteSchedules(void *queryParam, void *outSchedules,
					    CalendarScheduleQuery *query)
{
	return m_impl->GetFavoriteSchedules(queryParam, outSchedules, query);
}

/* 0x81031846 */
int CalendarCoreProxy::GetNewSchedules(void *queryParam, void *outSchedules,
				       CalendarScheduleQuery *query)
{
	return m_impl->GetNewSchedules(queryParam, outSchedules, query);
}

/* 0x81031854 */
int CalendarCoreProxy::GetNextRecurrenceTime(const paf::string &scheduleUid,
					     const paf::string &recurrenceId,
					     paf::datetime::DateTime &outNextTime,
					     const paf::datetime::DateTime &baseTime)
{
	return m_impl->GetNextRecurrenceTime(scheduleUid, recurrenceId, outNextTime, baseTime);
}

/* 0x8103186a */
int CalendarCoreProxy::CheckAppAuthInfo()
{
	return m_impl->CheckAppAuthInfo();
}

/* 0x81031878 */
void CalendarCoreProxy::SendScheduleEventLog(const CalendarSchedule *schedule,
					     const paf::string &titleId)
{
	m_impl->SendScheduleEventLog(schedule, titleId);
}

/* 0x81031886 */
bool CalendarCoreProxy::FlushPendingLogs()
{
	return m_impl->FlushPendingLogs();
}

/* 0x81031894 */
int CalendarCoreProxy::VacuumSchedules()
{
	return m_impl->VacuumSchedules();
}
