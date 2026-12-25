/*
 * Sony CalendarCore CalendarCoreImpl (0x81032700..0x81033ff0, -O0).
 */
#include <std/stdio.h>
#include <std/stdlib.h>

#include "calendar_storage_types.h"
#include "cal_tz_const.h"
#include "cal_core_const.h"
#include "cal_ical_const.h"
#include "cal_nsx_const.h"

static const int kCalCoreErrInitFailed = static_cast<int>(0x80108601u);
static const int kCalCoreErrNotReady = static_cast<int>(0x80108613u);
static const int kCalCoreErrNetOffline = static_cast<int>(0x80431068u);
static const int kCalCoreErrNetUnavail = static_cast<int>(0x80436003u);
static const int kCalCoreErrNpNotSignedIn = static_cast<int>(0x80AF50B4u);

static paf::string FormatInt64Decimal(int64_t value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", value);
	return paf::string(buf);
}

/* 0x81032700 */
CalendarCoreImpl::CalendarCoreImpl()
	: ICalendarCoreImpl()
	, m_observers()
	, m_pendingSyncStates()
	, m_storage(NULL)
	, m_accountService(NULL)
{
	m_observers.clear();
	m_storage = CalendarUtilityFactory::Instance()->GetStorageProxy();
	m_accountService = CalendarAccountManager::Instance()->GetAccountService();
}

/* 0x810327ae / 0x8103287a */
CalendarCoreImpl::~CalendarCoreImpl()
{
	for (paf::vector<CalendarCoreObserver *>::iterator it = m_observers.begin();
	     it != m_observers.end(); it++) {
		CalendarCoreObserver *obs = *it;
		if (obs != NULL)
			delete obs;
	}
	m_observers.clear();
	CalendarUtilityFactory::DestroyInstance();
	CalendarLogSenderLocator::DestroyInstance();
}

/* 0x81032890 */
int CalendarCoreImpl::Initialize(const CalendarCoreInitParam &param)
{
	int ret = 0;
	if (m_storage != NULL) {
		CalendarStorageInitParam storageParam = param.ToStorageParam();
		CalendarCoreInitParam localParam(
			*static_cast<const CalendarCoreInitParam *>(
				static_cast<const void *>(&storageParam)));
		ret = m_storage->Initialize(localParam.m_storage);
	} else {
		ret = kCalCoreErrInitFailed;
	}
	if (m_accountService == NULL)
		m_accountService = CalendarAccountManager::Instance()->GetAccountService();
	return ret;
}

/* 0x81032918 */
int CalendarCoreImpl::Terminate()
{
	if (m_storage != NULL)
		m_storage->Terminate();
	CalendarAccountManager::DestroyInstance();
	if (m_accountService != NULL)
		m_accountService = NULL;
	return 0;
}

/* 0x81032950 */
int CalendarCoreImpl::ResetStorage()
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->ResetStorage();
	return ret;
}

/* 0x8103297c */
int CalendarCoreImpl::SyncAllAccounts(paf::vector<int64_t> *outFailedAccountIds,
				      CollectionSyncResult *syncResult)
{
	int lastErr = 0;
	paf::vector<CalendarAccount> accounts;
	int ret = m_storage->CopyAccounts(&accounts);
	if (ret == 0) {
		for (paf::vector<CalendarAccount>::iterator it = accounts.begin();
		     it != accounts.end(); it++) {
			int err = m_storage->SyncAccountCollections(it->GetAccountId(), syncResult);
			if (IsNetworkFatalError(err)) {
				lastErr = err;
				break;
			}
			if (err == 0) {
				CalendarSyncParam syncParam(0);
				err = m_storage->SyncAccountSchedules(it->GetAccountId(),
								      &syncParam);
			}
			if (err != 0) {
				if (it->GetProviderType() != 2 || err != kCalCoreErrNpNotSignedIn) {
					lastErr = err;
					int64_t failedId = it->GetAccountId();
					outFailedAccountIds->push_back(failedId);
				}
			}
		}
	}
	return lastErr;
}

/* 0x81032af6 */
int CalendarCoreImpl::SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param)
{
	int ret = 0;
	ret = m_storage->SyncAccountSchedules(accountId, param);
	return ret;
}

/* 0x81032b2c */
int CalendarCoreImpl::SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param)
{
	int ret = 0;
	ret = m_storage->SyncCollectionSchedules(calendarId, param);
	return ret;
}

/* 0x81032b5e */
int CalendarCoreImpl::AuthenticateAccount(ICalendarAccountInit *init, EventDispatcher *observer)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->AuthenticateAccount(init, observer);
	return ret;
}

/* 0x81032b92 */
int CalendarCoreImpl::GetAccountById(int64_t accountId, CalendarAccount *outAccount)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->GetAccountById(accountId, outAccount);
	return ret;
}

/* 0x81032bd2 */
int CalendarCoreImpl::GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->GetAccountByCalendarId(calendarId, outAccount);
	return ret;
}

/* 0x81032c0e */
int CalendarCoreImpl::CopyAccounts(paf::vector<CalendarAccount> *outAccounts)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->CopyAccounts(outAccounts);
	return ret;
}

/* 0x81032c3e */
int CalendarCoreImpl::GetAccountList(CalendarAccountList *outList)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->GetAccountList(outList);
	return ret;
}

/* 0x81032c6e */
int CalendarCoreImpl::RefreshAccountById(int64_t accountId, const paf::string &password)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->RefreshAccountById(accountId, password);
	return ret;
}

/* 0x81032cae */
int CalendarCoreImpl::DeleteAccount(int64_t accountId)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL) {
		ret = m_storage->DeleteSchedulesByAccount(accountId);
		if (ret == 0) {
			ret = m_storage->DeleteCollectionsByAccount(accountId);
			if (ret == 0)
				ret = m_storage->DeleteAccount(accountId);
		}
	}
	return ret;
}

/* 0x81032d14 */
int CalendarCoreImpl::GetIsOperatingRecommended(bool *outVal)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->GetIsOperatingRecommended(outVal);
	return ret;
}

/* 0x81032d42 */
int CalendarCoreImpl::GetIsNotifiedRecommended(bool *outVal)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->GetIsNotifiedRecommended(outVal);
	return ret;
}

/* 0x81032d70 */
int CalendarCoreImpl::SetIsNotifiedRecommended(bool val)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->SetIsNotifiedRecommended(&val);
	return ret;
}

/* 0x81032dc6 */
int CalendarCoreImpl::GetExistUnseenRecommended(bool *outVal)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->GetExistUnseenRecommended(outVal);
	return ret;
}

/* 0x81032df4 */
int CalendarCoreImpl::SetExistUnseenRecommended(const bool *val)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->SetExistUnseenRecommended(val);
	return ret;
}

/* 0x81032e22 */
bool CalendarCoreImpl::HasCollections()
{
	bool hasAny = false;
	CalendarList list;
	CalendarFilter filter(true);
	if (GetCollectionListByFilter(&list, &filter) == 0) {
		if (list.GetCount() > 0)
			hasAny = true;
	}
	return hasAny;
}

/* 0x81032ea4 */
int CalendarCoreImpl::AddCollection(const CalendarCollectionInitParam *param)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->AddCollection(param);
	return ret;
}

/* 0x81032ed4 */
int CalendarCoreImpl::DeleteCollectionById(uint16_t calendarId)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL) {
		ret = m_storage->DeleteSchedulesByCalendar(calendarId);
		if (ret == 0)
			ret = m_storage->DeleteCollectionById(calendarId);
	}
	return ret;
}

/* 0x81032f24 */
int CalendarCoreImpl::GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
				     CollectionSyncResult *syncResult)
{
	int ret = kCalCoreErrNotReady;
	switch (mode) {
	case 0:
		if (m_storage != NULL)
			ret = m_storage->GetCollections(outCols, mode, syncResult);
		break;
	case 1:
		if (m_storage != NULL) {
			int authRet = 0;
			SceRtcTick tick;
			if (!CalGetAdNetworkTick(&tick))
				authRet = CalendarNpAuthHelper::RunAuth();
			if (authRet == 0) {
				ret = m_storage->GetCollections(outCols, mode, syncResult);
			} else if (authRet < 0) {
				ret = authRet;
			}
			if (ret != 0) {
				syncResult->Clear();
				CalendarFilter filter(true);
				filter.SetFlags(mode);
				CalendarList list;
				ret = GetCollectionListByFilter(&list, &filter);
				for (int i = 0; i < list.GetCount(); ++i)
					outCols->push_back(*list.GetAt(i));
			}
		}
		break;
	default:
		break;
	}
	return ret;
}

/* 0x81033058 */
int CalendarCoreImpl::GetCollectionList(CalendarList *outList, int32_t mode,
					CollectionSyncResult *syncResult)
{
	int ret = kCalCoreErrNotReady;
	switch (mode) {
	case 0:
		if (m_storage != NULL)
			ret = m_storage->GetCollectionList(outList, mode, syncResult);
		break;
	case 1:
		if (m_storage != NULL) {
			int authRet = 0;
			SceRtcTick tick;
			if (!CalGetAdNetworkTick(&tick))
				authRet = CalendarNpAuthHelper::RunAuth();
			if (authRet == 0) {
				ret = m_storage->GetCollectionList(outList, mode, syncResult);
			} else {
				ret = authRet;
			}
			if (ret != 0) {
				syncResult->Clear();
				CalendarFilter filter(true);
				filter.SetFlags(mode);
				CalendarList list;
				ret = GetCollectionListByFilter(&list, &filter);
				for (int i = 0; i < list.GetCount(); ++i)
					outList->Add(list.GetAt(i));
			}
		}
		break;
	default:
		break;
	}
	return ret;
}

/* 0x81033186 */
int CalendarCoreImpl::GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter)
{
	return m_storage->GetCollectionListByFilter(outList, filter);
}

/* 0x810331aa */
int CalendarCoreImpl::GetCollectionById(uint16_t calendarId, CalendarCollection *outCol)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->GetCollectionById(calendarId, outCol);
	return ret;
}

/* 0x810331e6 */
int CalendarCoreImpl::UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
					int32_t updateKind)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->UpdateCollections(params, updateKind);
	return ret;
}

/* 0x8103321c */
int CalendarCoreImpl::SyncAccountCollections(int64_t accountId)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL) {
		CollectionSyncResult syncResult;
		ret = m_storage->SyncAccountCollections(accountId, &syncResult);
	}
	return ret;
}

/* 0x81033288 */
int CalendarCoreImpl::UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
					       int32_t updateKind)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->UpdateChangedCollections(cols, updateKind);
	return ret;
}

/* 0x810332be */
int CalendarCoreImpl::UpdateRecommendedCollection(CalendarCollection *col)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL) {
		col->SetLastSyncTime(paf::string(""));
		col->SetVisible(true);
		paf::vector<CalendarCollection> cols;
		cols.push_back(*col);
		ret = m_storage->UpdateChangedCollections(&cols, 1);
		if (ret == 0) {
			uint16_t calId = col->GetCalendarId();
			if (col->IsReadOnly()) {
				CalendarSyncParam syncParam(1);
				ret = m_storage->SyncCollectionSchedules(calId, &syncParam);
			} else {
				ret = m_storage->DeleteSchedulesByCalendar(calId);
			}
			SendCollectionVisibilityLog(col);
		}
	}
	return ret;
}

/* 0x810333d8 */
int CalendarCoreImpl::InsertSchedules(CalendarScheduleVec *schedules)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->InsertSchedules(schedules);
	return ret;
}

/* 0x81033404 */
int CalendarCoreImpl::UpdateSchedules(CalendarScheduleVec *schedules)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->UpdateSchedules(schedules);
	return ret;
}

/* 0x81033430 */
int CalendarCoreImpl::ReplaceSchedules(CalendarScheduleVec *schedules)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->ReplaceSchedules(schedules);
	return ret;
}

/* 0x8103345c */
int CalendarCoreImpl::UpdateSingleSchedule(const CalendarSchedule &schedule)
{
	int ret = 0;
	if (m_storage != NULL) {
		CalendarScheduleVec schedules;
		schedules.push_back(schedule);
		ret = m_storage->UpdateSchedules(&schedules);
	}
	return ret;
}

/* 0x810334ce */
int CalendarCoreImpl::DeleteSchedule(CalendarSchedule *schedule)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->DeleteSchedule(schedule, true);
	return ret;
}

/* 0x810334fe */
int CalendarCoreImpl::DeleteSchedulesByCalendar(uint16_t calendarId)
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->DeleteSchedulesByCalendar(calendarId);
	return ret;
}

/* 0x81033532 */
int CalendarCoreImpl::PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL) {
		PopulateVisibleCalendarIds(query);
		if (!query->onlyVisibleCalendars || query->calendarIds.size() != 0)
			ret = m_storage->PrepareScheduleQuery(query, outResult);
		else
			ret = 0;
	}
	return ret;
}

/* 0x8103358c */
int CalendarCoreImpl::QuerySchedules(const CalendarDateCalcItem *dateItem,
				     CalendarScheduleVec *outSchedules,
				     CalendarScheduleQuery *query)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL) {
		PopulateVisibleCalendarIds(query);
		if (!query->onlyVisibleCalendars || query->calendarIds.size() != 0)
			ret = m_storage->QuerySchedules(dateItem, outSchedules, query);
		else
			ret = 0;
	}
	return ret;
}

/* 0x810335ee */
int CalendarCoreImpl::QuerySchedulesDefault(CalendarScheduleVec *outSchedules)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->QuerySchedulesDefault(outSchedules);
	return ret;
}

/* 0x8103361e */
int CalendarCoreImpl::QueryUpcomingSchedules(const paf::rtc::DateTime *baseDate,
					     int32_t accountFilter, void *outResult)
{
	static const paf::rtc::DateTime kZeroDate = { 0, 0, 0, 0, 0, 0, 0 };
	static const paf::rtc::DateTime kMaxDate = { 2030, 12, 31, 0, 0, 0, 0 };

	int ret = kCalCoreErrNotReady;
	CalendarScheduleQuery query;
	PopulateVisibleCalendarIds(&query);
	if (query.calendarIds.size() == 0) {
		ret = 0;
	} else if (m_storage != NULL) {
		paf::rtc::DateTime startDate = kZeroDate;
		startDate.year = baseDate->year;
		startDate.month = baseDate->month;
		startDate.day = baseDate->day;
		query.queryMode = 7;
		query.sortOrder = 0;
		query.recurrenceMode = 0;
		query.subQueryStage = 0;
		query.startDateTime = startDate;
		query.endDateTime = kMaxDate;
		query.accountFilter = accountFilter;
		query.filterStrideAllDay = true;
		ret = m_storage->PrepareScheduleQuery(&query, outResult);
	}
	return ret;
}

/* 0x81033734 */
int CalendarCoreImpl::QueryRecurringCount()
{
	return m_storage->QueryRecurringCount();
}

/* 0x8103374c */
int CalendarCoreImpl::GetCalendarIdList(void *filterSpec, void *querySpec)
{
	int ret = kCalCoreErrNotReady;
	if (m_storage != NULL)
		ret = m_storage->GetCalendarIdList(filterSpec, querySpec);
	return ret;
}

/* 0x81033780 */
int CalendarCoreImpl::InsertIconImage(uint16_t calendarId, const void *data, SceSize size)
{
	return m_storage->InsertIconImage(calendarId, data, size);
}

/* 0x810337b4 */
int CalendarCoreImpl::FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize)
{
	return m_storage->FindIconImage(calendarId, outData, outSize);
}

/* 0x810337e8 */
int CalendarCoreImpl::DeleteIconImage(uint16_t calendarId)
{
	return m_storage->DeleteIconImage(calendarId);
}

/* 0x81033812 */
int CalendarCoreImpl::GetCountByMode(int mode)
{
	return m_storage->GetCountByMode(mode);
}

/* 0x81033830 */
int CalendarCoreImpl::GetIsInitFinished(bool *outVal)
{
	return m_storage->GetIsInitFinished(outVal);
}

/* 0x8103384e */
int CalendarCoreImpl::MarkInitFinished()
{
	return m_storage->MarkInitFinished();
}

/* 0x81033868 */
int CalendarCoreImpl::InitDefaultAccountsAndCollections()
{
	return m_storage->InitDefaultAccountsAndCollections();
}

/* 0x81033882 */
int CalendarCoreImpl::ResetQueryState(const paf::string *cutoffCompact)
{
	return m_storage->ResetQueryState(cutoffCompact);
}

/* 0x810338a0 */
int CalendarCoreImpl::GetFavoriteSchedules(void *queryParam, void *outSchedules,
					   CalendarScheduleQuery *query)
{
	PopulateVisibleCalendarIds(query);
	return m_storage->GetFavoriteSchedules(queryParam, outSchedules, query);
}

/* 0x810338d0 */
int CalendarCoreImpl::GetNewSchedules(void *queryParam, void *outSchedules,
				      CalendarScheduleQuery *query)
{
	PopulateVisibleCalendarIds(query);
	return m_storage->GetNewSchedules(queryParam, outSchedules, query);
}

/* 0x81033900 */
int CalendarCoreImpl::CheckAppAuthInfo()
{
	int ret = 0;
	if (m_accountService != NULL)
		ret = m_accountService->CheckAppAuthInfo();
	return ret;
}

/* 0x81033928 */
void CalendarCoreImpl::SendScheduleEventLog(const CalendarSchedule *schedule,
					    const paf::string &titleId)
{
	CalendarLogSenderLocator *locator = CalendarLogSenderLocator::Instance();
	if (locator == NULL)
		return;
	ICalendarLogSender *sender = locator->GetSender();
	if (sender == NULL || m_storage == NULL)
		return;

	CalendarCollection col;
	m_storage->GetCollectionById(schedule->GetCalendarId(), &col);

	paf::common::SharedPtr<CalendarLogPayload> payload(
		new NsxCalendarEventUrl(FormatInt64Decimal(col.GetAccountId()),
					titleId, schedule->GetUid()));
	int32_t destType = 1;
	paf::common::SharedPtr<CalendarLogDest> dest(
		new CalendarLogDest(destType, NsxLogUrlBase::GetBaseUrl(), true));
	sender->SavePendingLog(payload, dest);
}

/* 0x81033aba */
bool CalendarCoreImpl::FlushPendingLogs()
{
	CalendarLogSenderLocator *locator = CalendarLogSenderLocator::Instance();
	if (locator != NULL) {
		ICalendarLogSender *sender = locator->GetSender();
		if (sender != NULL)
			return sender->FlushPendingLogs();
	}
	return false;
}

/* 0x81033ae4 */
int CalendarCoreImpl::VacuumSchedules()
{
	int ret = 0;
	if (m_storage != NULL)
		ret = m_storage->VacuumSchedules();
	return ret;
}

/* 0x81033b0e */
int CalendarCoreImpl::GetNextRecurrenceTime(const paf::string &scheduleUid,
					    const paf::string &recurrenceId,
					    paf::datetime::DateTime &outNextTime,
					    const paf::datetime::DateTime &baseTime)
{
	return m_storage->GetNextRecurrenceTime(&scheduleUid, &recurrenceId,
						&outNextTime, &baseTime);
}

/* 0x81033b42 */
void CalendarCoreImpl::PopulateVisibleCalendarIds(CalendarScheduleQuery *query)
{
	query->calendarIds.clear();
	paf::vector<CalendarCollection> cols;
	CollectionSyncResult syncResult;
	int ret = m_storage->GetCollections(&cols, 0, &syncResult);
	if (ret != 0)
		return;

	for (paf::vector<CalendarCollection>::iterator it = cols.begin();
	     it != cols.end(); ++it) {
		if (it->IsVisible()) {
			if (!ShouldExcludeCollection(query, &(*it))) {
				uint16_t calId = it->GetCalendarId();
				query->calendarIds.push_back(calId);
			}
		}
	}
}

/* 0x81033c50 */
bool CalendarCoreImpl::ShouldExcludeCollection(const CalendarScheduleQuery *query,
					       const CalendarCollection *col)
{
	CalendarAccount account;
	if (m_storage->GetAccountById(col->GetSyncVersion(), &account) != 0)
		return false;

	if (account.GetProviderType() == 2 && !col->IsReadOnly())
		return true;

	if (query->pageOffset == 0)
		return false;
	if (query->pageOffset == 1) {
		if (account.GetProviderType() != 2)
			return true;
	} else if (query->pageOffset == 2) {
		if (account.GetProviderType() == 2)
			return true;
	}
	return false;
}

/* 0x81033d3c */
void CalendarCoreImpl::SendCollectionVisibilityLog(const CalendarCollection *col)
{
	CalendarLogSenderLocator *locator = CalendarLogSenderLocator::Instance();
	if (locator == NULL)
		return;
	ICalendarLogSender *sender = locator->GetSender();
	if (sender == NULL)
		return;

	paf::common::SharedPtr<CalendarLogPayload> payload(
		new NsxLogEventUrl(FormatInt64Decimal(col->GetAccountId()), col->IsReadOnly()));
	int32_t destType = 1;
	paf::common::SharedPtr<CalendarLogDest> dest(
		new CalendarLogDest(destType, NsxLogUrlBase::GetBaseUrl(), true));
	sender->SendLog(payload, dest);
}

/* 0x81033e7e */
bool CalendarCoreImpl::IsNetworkFatalError(int err)
{
	switch (err) {
	case kCalCoreErrNetOffline:
	case kCalCoreErrNetUnavail:
		return true;
	default:
		return false;
	}
}
