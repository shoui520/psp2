/*
 * Sony CalendarCore CalendarStorageProxy (0x8103ac40..0x8103af6c, -O2).
 */
#include "calendar_storage_types.h"
#include "cal_tz_const.h"
#include "cal_core_const.h"

CalendarStorageProxy::CalendarStorageProxy()
{
	m_impl = CalendarUtilityFactory::Instance()->GetStorageImpl();
}

CalendarStorageProxy::~CalendarStorageProxy()
{
}

int CalendarStorageProxy::Initialize(const CalendarStorageInitParam &param)
{
	return m_impl->Initialize(param);
}

int CalendarStorageProxy::Terminate()
{
	int ret = 0;
	if (m_impl != NULL)
		ret = m_impl->Terminate();
	return ret;
}

int CalendarStorageProxy::ResetStorage()
{
	int ret = CAL_ERR_INTERNAL;
	if (m_impl != NULL)
		ret = m_impl->ResetStorage();
	return ret;
}

int CalendarStorageProxy::SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param)
{
	return m_impl->SyncAccountSchedules(accountId, param);
}

int CalendarStorageProxy::SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param)
{
	return m_impl->SyncCollectionSchedules(calendarId, param);
}

int CalendarStorageProxy::InsertSchedules(CalendarScheduleVec *schedules)
{
	return m_impl->InsertSchedules(schedules);
}

int CalendarStorageProxy::UpdateSchedules(CalendarScheduleVec *schedules)
{
	return m_impl->UpdateSchedules(schedules);
}

int CalendarStorageProxy::ReplaceSchedules(CalendarScheduleVec *schedules)
{
	return m_impl->ReplaceSchedules(schedules);
}

int CalendarStorageProxy::DeleteSchedule(CalendarSchedule *schedule, bool deleteSeries)
{
	return m_impl->DeleteSchedule(schedule, deleteSeries);
}

int CalendarStorageProxy::DeleteSchedulesByCalendar(uint16_t calendarId)
{
	return m_impl->DeleteSchedulesByCalendar(calendarId);
}

int CalendarStorageProxy::DeleteSchedulesByAccount(int64_t accountId)
{
	return m_impl->DeleteSchedulesByAccount(accountId);
}

int CalendarStorageProxy::PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult)
{
	return m_impl->PrepareScheduleQuery(query, outResult);
}

int CalendarStorageProxy::QuerySchedules(const CalendarDateCalcItem *dateItem,
					 CalendarScheduleVec *outSchedules,
					 CalendarScheduleQuery *query)
{
	return m_impl->QuerySchedules(dateItem, outSchedules, query);
}

int CalendarStorageProxy::QuerySchedulesDefault(CalendarScheduleVec *outSchedules)
{
	return m_impl->QuerySchedulesDefault(outSchedules);
}

int CalendarStorageProxy::QueryRecurringCount()
{
	return m_impl->QueryRecurringCount();
}

int CalendarStorageProxy::GetCalendarIdList(void *filterSpec, void *querySpec)
{
	return m_impl->GetCalendarIdList(filterSpec, querySpec);
}

int CalendarStorageProxy::AuthenticateAccount(ICalendarAccountInit *init,
					      EventDispatcher *observer)
{
	return m_impl->AuthenticateAccount(init, observer);
}

int CalendarStorageProxy::GetAccountById(int64_t accountId, CalendarAccount *outAccount)
{
	return m_impl->GetAccountById(accountId, outAccount);
}

int CalendarStorageProxy::GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount)
{
	return m_impl->GetAccountByCalendarId(calendarId, outAccount);
}

int CalendarStorageProxy::CopyAccounts(paf::vector<CalendarAccount> *outAccounts)
{
	return m_impl->CopyAccounts(outAccounts);
}

int CalendarStorageProxy::GetAccountList(CalendarAccountList *outList)
{
	return m_impl->GetAccountList(outList);
}

int CalendarStorageProxy::RefreshAccountById(int64_t accountId, const paf::string &password)
{
	return m_impl->RefreshAccountById(accountId, password);
}

int CalendarStorageProxy::DeleteAccount(int64_t accountId)
{
	return m_impl->DeleteAccount(accountId);
}

int CalendarStorageProxy::AddCollection(const CalendarCollectionInitParam *param)
{
	return m_impl->AddCollection(param);
}

int CalendarStorageProxy::GetCollectionById(uint16_t calendarId, CalendarCollection *outCol)
{
	return m_impl->GetCollectionById(calendarId, outCol);
}

int CalendarStorageProxy::GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
					 CollectionSyncResult *syncResult)
{
	return m_impl->GetCollections(outCols, mode, syncResult);
}

int CalendarStorageProxy::GetCollectionList(CalendarList *outList, int32_t mode,
					    CollectionSyncResult *syncResult)
{
	return m_impl->GetCollectionList(outList, mode, syncResult);
}

int CalendarStorageProxy::GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter)
{
	return m_impl->GetCollectionListByFilter(outList, filter);
}

int CalendarStorageProxy::UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
					    int32_t updateKind)
{
	return m_impl->UpdateCollections(params, updateKind);
}

int CalendarStorageProxy::SyncAccountCollections(int64_t accountId,
						 CollectionSyncResult *syncResult)
{
	return m_impl->SyncAccountCollections(accountId, syncResult);
}

int CalendarStorageProxy::UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
						   int32_t updateKind)
{
	return m_impl->UpdateChangedCollections(cols, updateKind);
}

int CalendarStorageProxy::DeleteCollectionsByAccount(int64_t accountId)
{
	return m_impl->DeleteCollectionsByAccount(accountId);
}

int CalendarStorageProxy::DeleteCollectionById(uint16_t calendarId)
{
	return m_impl->DeleteCollectionById(calendarId);
}

int CalendarStorageProxy::InsertIconImage(uint16_t calendarId, const void *data, SceSize size)
{
	return m_impl->InsertIconImage(calendarId, data, size);
}

bool CalendarStorageProxy::FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize)
{
	return static_cast<bool>(m_impl->FindIconImage(calendarId, outData, outSize));
}

int CalendarStorageProxy::DeleteIconImage(uint16_t calendarId)
{
	return m_impl->DeleteIconImage(calendarId);
}

int CalendarStorageProxy::GetIsOperatingRecommended(bool *outVal)
{
	*outVal = m_impl->IsOperatingRecommended();
	return 0;
}

int CalendarStorageProxy::GetIsNotifiedRecommended(bool *outVal)
{
	*outVal = m_impl->IsNotifiedRecommended();
	return 0;
}

int CalendarStorageProxy::SetIsNotifiedRecommended(const bool *val)
{
	return m_impl->SetIsNotifiedRecommended(val);
}

int CalendarStorageProxy::GetExistUnseenRecommended(bool *outVal)
{
	*outVal = m_impl->ExistUnseenRecommended();
	return 0;
}

int CalendarStorageProxy::SetExistUnseenRecommended(const bool *val)
{
	return m_impl->SetExistUnseenRecommended(val);
}

int CalendarStorageProxy::GetCountByMode(int mode)
{
	return m_impl->GetCountByMode(mode);
}

int CalendarStorageProxy::GetIsInitFinished(bool *outVal)
{
	return m_impl->GetIsInitFinished(outVal);
}

int CalendarStorageProxy::MarkInitFinished()
{
	return m_impl->MarkInitFinished();
}

int CalendarStorageProxy::InitDefaultAccountsAndCollections()
{
	return m_impl->InitDefaultAccountsAndCollections();
}

int CalendarStorageProxy::ResetQueryState(const paf::string *cutoffCompact)
{
	return m_impl->ResetQueryState(cutoffCompact);
}

int CalendarStorageProxy::GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo)
{
	return m_impl->GetFavoriteSchedules(queryParam, outSchedules, outInfo);
}

int CalendarStorageProxy::GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo)
{
	return m_impl->GetNewSchedules(queryParam, outSchedules, outInfo);
}

int CalendarStorageProxy::GetNextRecurrenceTime(const paf::string *uid,
						const paf::string *recurrenceId,
						paf::datetime::DateTime *outNextTime,
						const paf::datetime::DateTime *baseTime)
{
	return m_impl->GetNextRecurrenceTime(uid, recurrenceId, outNextTime, baseTime, 0);
}

int CalendarStorageProxy::VacuumSchedules()
{
	return m_impl->VacuumSchedules();
}
