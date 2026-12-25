/*
 * Sony CalendarCore CalendarStorageImpl (0x8103be14..0x8104248a, -O0).
 */
#include <std/stdlib.h>

#include "calendar_storage_types.h"
#include "cal_tz_const.h"
#include "cal_core_const.h"
#include "cal_ical_const.h"
#include "cal_ical_limits.h"

static const int kCalErrInvalidArg = static_cast<int>(0x80108602u);
static const int kCalErrNotInit = static_cast<int>(0x80108607u);
static const int kCalErrAuthExpired = static_cast<int>(0x80108671u);
static const int kCalErrLocalCalLimit = static_cast<int>(0x80108662u);
static const int kCalErrSyncCountLimit = static_cast<int>(0x80108680u);
static const int kCalErrScheduleLimit = static_cast<int>(0x80108685u);
static const int kCalErrCalNotFound = static_cast<int>(0x801086A1u);

static inline int CalGetCurrentUtcDateTime(paf::rtc::DateTime *outDt)
{
	paf::rtc::Tick tick;
	int ret = paf::rtc::GetCurrentTick(&tick);
	if (ret == 0)
		ret = paf::rtc::ConvertTickToDateTime(&tick, outDt, NULL);
	return ret;
}

/* 0x8103be14 */
CalendarStorageImpl::CalendarStorageImpl()
	: ICalendarStorageImpl()
	, EventDispatcher()
	, EventListener()
	, m_initParam()
	, m_accountAuth(NULL)
	, m_authObserver(NULL)
	, m_authDispatcher(NULL)
	, m_reservedSchedule(NULL)
	, m_lastQueryOutput(NULL)
	, m_collectionCache()
	, m_syncedFeedRefs()
{
	m_syncPolicy = NULL;
	m_notifService = NULL;
}

/* 0x8103bf08 / 0x8103bfa8 */
CalendarStorageImpl::~CalendarStorageImpl()
{
	m_collectionCache.Clear();
	m_authObserver = NULL;
	m_authDispatcher = NULL;
}

/* 0x8103bfbe */
int CalendarStorageImpl::Initialize(const CalendarStorageInitParam &param)
{
	int ret = 0;
	CalendarStorageInitParam localParam = param.Clone();
	m_initParam = localParam;
	bool recreate = (localParam.GetRecreateDb() != 0);
	CalendarDbPool::Instance()->Initialize(recreate);

	m_authDispatcher = new EventDispatcher();
	if (m_authDispatcher != NULL)
		m_authDispatcher->AddListener(this);

	if (m_syncPolicy == NULL)
		m_syncPolicy = new CalendarSyncPolicyHelper();
	m_syncPolicy->InitDefaultFlags();

	if (m_accountAuth == NULL) {
		m_accountAuth = CalendarAccountAuthLocator::Instance()->GetAuth();
		if (m_accountAuth != NULL)
			m_accountAuth->Initialize();
	}

	if (m_notifService == NULL) {
		m_notifService = CalendarNotificationLocator::GetService();
		ret = m_notifService->Initialize(recreate);
	}

	m_syncedFeedRefs.clear();
	return ret;
}

/* 0x8103c112 */
int CalendarStorageImpl::Terminate()
{
	CalendarDaoFactory::DestroyInstance();
	if (m_authDispatcher != NULL) {
		m_authDispatcher->RemoveListener(this);
		delete m_authDispatcher;
		m_authDispatcher = NULL;
	}
	if (m_syncPolicy != NULL) {
		delete m_syncPolicy;
		m_syncPolicy = NULL;
	}
	if (m_notifService != NULL) {
		CalendarNotificationLocator::DestroyInstance();
		m_notifService = NULL;
	}
	CalendarAccountAuthLocator::DestroyInstance();
	m_accountAuth = NULL;
	CalendarDbPool::Instance()->Terminate();
	CalendarDbPool::DestroyInstance();
	m_collectionCache.Clear();
	return 0;
}

/* 0x8103c1d0 */
int CalendarStorageImpl::ResetStorage()
{
	int ret = m_accountAuth->LoadAccounts();
	if (ret == 0)
		ret = ReloadCollectionCache();
	return ret;
}

/* 0x8103c202 */
int CalendarStorageImpl::SyncAccountSchedules(int64_t accountId, CalendarSyncParam *param)
{
	int ret = 0;
	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		if (accountId == (*it).GetSyncVersion()) {
			int syncRet = SyncCollectionSchedulesInternal(&(*it), param, true);
			if (syncRet != 0)
				ret = syncRet;
		}
	}
	return ret;
}

/* 0x8103c2d2 */
int CalendarStorageImpl::SyncCollectionSchedules(uint16_t calendarId, CalendarSyncParam *param)
{
	int ret = 0;
	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		if (calendarId == (*it).GetCalendarId())
			ret = SyncCollectionSchedulesInternal(&(*it), param, true);
	}
	return ret;
}

/* 0x8103c396 */
int CalendarStorageImpl::AuthenticateAccount(ICalendarAccountInit *init,
					     EventDispatcher *observer)
{
	int ret = 0;
	m_authObserver = observer;
	if (m_accountAuth != NULL)
		ret = m_accountAuth->AuthenticateAccount(init, m_authDispatcher);
	return ret;
}

/* 0x8103c3d8 */
int CalendarStorageImpl::GetAccountById(int64_t accountId, CalendarAccount *outAccount)
{
	int ret = 0;
	if (m_accountAuth != NULL)
		ret = m_accountAuth->GetAccountById(accountId, outAccount, true);
	return ret;
}

/* 0x8103c422 */
int CalendarStorageImpl::GetAccountByCalendarId(uint16_t calendarId, CalendarAccount *outAccount)
{
	int ret = 0;
	CalendarCollection col;
	if (GetCollectionById(calendarId, &col) == 0 && m_accountAuth != NULL)
		ret = m_accountAuth->GetAccountById(col.GetSyncVersion(), outAccount, true);
	return ret;
}

/* 0x8103c4c4 */
int CalendarStorageImpl::CopyAccounts(paf::vector<CalendarAccount> *outAccounts)
{
	int ret = 0;
	if (m_accountAuth != NULL)
		ret = m_accountAuth->CopyAccounts(outAccounts);
	return ret;
}

/* 0x8103c4f6 */
int CalendarStorageImpl::GetAccountList(CalendarAccountList *outList)
{
	int ret = 0;
	if (m_accountAuth != NULL)
		ret = m_accountAuth->GetAccountList(outList);
	return ret;
}

/* 0x8103c528 */
int CalendarStorageImpl::RefreshAccountById(int64_t accountId, const paf::string &password)
{
	int ret = 0;
	if (m_accountAuth != NULL)
		ret = m_accountAuth->RefreshAccountById(accountId, password);
	return ret;
}

/* 0x8103c56a */
int CalendarStorageImpl::DeleteAccount(int64_t accountId)
{
	int ret = 0;
	if (m_accountAuth != NULL)
		ret = m_accountAuth->DeleteAccount(accountId);
	return ret;
}

/* 0x8103c5a0 */
int CalendarStorageImpl::AddCollection(const CalendarCollectionInitParam *param)
{
	CalendarCollection col(*param);
	col.UpdateLastModifiedTime();
	return InsertCollectionInternal(&col);
}

/* 0x8103c5f8 */
int CalendarStorageImpl::DeleteCollectionsByAccount(int64_t accountId)
{
	int ret = 0;
	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	paf::vector<CalendarCollection>::iterator it = cols.end() + (-1);
	while (true) {
		if (it->GetSyncVersion() == accountId) {
			ret = DeleteCollectionInternal(it);
			if (ret != 0)
				break;
		}
		if (it == cols.begin())
			break;
		it--;
	}
	return ret;
}

/* 0x8103c6d0 */
int CalendarStorageImpl::DeleteCollectionById(uint16_t calendarId)
{
	int ret = 0;
	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		if (calendarId == (*it).GetCalendarId()) {
			ret = DeleteCollectionInternal(it);
			break;
		}
	}
	return ret;
}

/* 0x8103c78c */
int CalendarStorageImpl::GetCollectionById(uint16_t calendarId, CalendarCollection *outCol)
{
	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		if (calendarId == (*it).GetCalendarId()) {
			*outCol = *it;
			return 0;
		}
	}
	return CAL_ERR_NOT_FOUND;
}

/* 0x8103c860 */
int CalendarStorageImpl::GetCollections(paf::vector<CalendarCollection> *outCols, int32_t mode,
					CollectionSyncResult *syncResult)
{
	int ret = 0;
	switch (mode) {
	case 0:
		*outCols = m_collectionCache.CopyAll();
		break;
	case 1: {
		int64_t recAccountId = m_accountAuth->GetRecommendedAccountId();
		ret = SyncRemoteCollections(true, recAccountId, syncResult, true);
		if (ret == 0)
			CollectRecommendedCollections(outCols);
		break;
	}
	default:
		ret = kCalErrInvalidArg;
		break;
	}
	return ret;
}

/* 0x8103c924 */
int CalendarStorageImpl::GetCollectionList(CalendarList *outList, int32_t mode,
					   CollectionSyncResult *syncResult)
{
	paf::vector<CalendarCollection> cols;
	int ret = GetCollections(&cols, mode, syncResult);
	if (ret != 0)
		return ret;
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		CalendarCollection *copy = new CalendarCollection();
		*copy = *it;
		outList->Add(copy);
	}
	return 0;
}

/* 0x8103ca22 */
int CalendarStorageImpl::GetCollectionListByFilter(CalendarList *outList, CalendarFilter *filter)
{
	int ret = CAL_ERR_INTERNAL;
	paf::vector<CalendarCollection> cols;
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao != NULL)
		ret = dao->GetCollectionsByFilter(filter, &cols);
	if (ret != 0)
		return ret;
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		if (filter->GetFlags() != 1 ||
		    it->GetSyncVersion() == m_accountAuth->GetRecommendedAccountId()) {
			CalendarCollection *copy = new CalendarCollection();
			*copy = *it;
			outList->Add(copy);
		}
	}
	return 0;
}

/* 0x8103cb76 */
int CalendarStorageImpl::UpdateCollections(paf::vector<CalendarCollectionInitParam> *params,
					   int32_t updateKind)
{
	int ret = CAL_ERR_INTERNAL;
	for (paf::vector<CalendarCollectionInitParam>::iterator it = params->begin();
	     it != params->end(); ++it) {
		CalendarCollection col(*(it.operator->()));
		col.SetCalendarId(it->GetCalendarId());
		ret = UpdateCollectionCache(it->GetCalendarId(), &col, updateKind);
	}
	return ret;
}

/* 0x8103cc34 */
int CalendarStorageImpl::SyncAccountCollections(int64_t accountId,
						CollectionSyncResult *syncResult)
{
	return SyncRemoteCollections(true, accountId, syncResult, true);
}

/* 0x8103cc5e */
int CalendarStorageImpl::UpdateChangedCollections(paf::vector<CalendarCollection> *cols,
						  int32_t updateKind)
{
	int ret = 0;
	for (size_t i = 0; i < cols->size(); ++i) {
		if (HasCollectionInCache(&(*cols)[i]))
			ret = UpdateCollectionInternal(&(*cols)[i], updateKind);
	}
	return ret;
}

/* 0x8103ccbc */
int CalendarStorageImpl::InsertSchedules(CalendarScheduleVec *schedules)
{
	for (size_t i = 0; i < schedules->size(); ++i)
		(*schedules)[i].UpdateDtStamp();
	uint32_t inserted = 0;
	int ret = InsertSchedulesLocal(schedules, &inserted);
	for (size_t j = 0; j < inserted; ++j)
		SyncSingleScheduleRemote(&(*schedules)[j], true);
	return ret;
}

/* 0x8103cd62 */
int CalendarStorageImpl::UpdateSchedules(CalendarScheduleVec *schedules)
{
	CalendarCollection col;
	CalendarAccount acct;
	int ret = ResolveScheduleOwner(&(*schedules)[0], &col, &acct);
	if (ret != 0)
		return ret;

	for (size_t i = 0; i < schedules->size(); ++i) {
		(*schedules)[i].UpdateDtStamp();
		uint16_t seq = (*schedules)[i].GetSequence();
		(*schedules)[i].SetSequence(static_cast<uint16_t>(seq + 1));
	}

	ret = UpdateSchedulesLocal(schedules);
	if (ret == 0) {
		for (size_t j = 0; j < schedules->size(); ++j)
			SyncScheduleNotification(&(*schedules)[j], true);
	}

	if (col.IsDefault() && acct.GetProviderType() != 0) {
		paf::vector<uint32_t> failedIndices;
		SyncSchedulesRemote(schedules, &failedIndices, true);
		for (size_t k = 0; k < failedIndices.size(); ++k) {
			uint32_t idx = failedIndices[k];
			uint16_t seq = (*schedules)[idx].GetSequence();
			(*schedules)[idx].SetSequence(static_cast<uint16_t>(seq - 1));
		}
	}
	return ret;
}

/* 0x8103cf18 */
int CalendarStorageImpl::ReplaceSchedules(CalendarScheduleVec *schedules)
{
	if (schedules->size() == 0)
		return 0;

	for (size_t i = 0; i < schedules->size(); ++i) {
		(*schedules)[i].UpdateDtStamp();
		uint16_t seq = (*schedules)[i].GetSequence();
		(*schedules)[i].SetSequence(static_cast<uint16_t>(seq + 1));
		if ((*schedules)[i].GetEtag().empty()) {
			paf::string fname = CalMakeScheduleIcsFilename((*schedules)[i]);
			(*schedules)[i].SetEtag(fname);
		}
	}

	int ret = ReplaceSchedulesLocal(schedules);
	if (ret == 0) {
		for (size_t j = 0; j < schedules->size(); ++j)
			SyncScheduleNotification(&(*schedules)[j], true);
		ret = SyncReplacedSchedulesRemote(schedules);
	}
	return ret;
}

/* 0x8103d04c */
int CalendarStorageImpl::DeleteSchedule(CalendarSchedule *schedule, bool allowRetry)
{
	CalendarCollection col;
	CalendarAccount acct;
	int ret = ResolveScheduleOwner(schedule, &col, &acct);
	if (ret != 0)
		return ret;

	IScheduleDao *remoteDao = GetScheduleDaoForAccount(&acct);
	if (remoteDao == NULL)
		return CAL_ERR_INTERNAL;

	if (acct.GetProviderType() != 0) {
		ret = remoteDao->DeleteSchedule(&acct, &col.GetHref(), schedule);
		if (ret != 0) {
			IScheduleDao *localDao = GetLocalScheduleDao();
			int op = 2;
			localDao->InsertRecurrenceException(schedule, &op, false);
		} else {
			IScheduleDao *localDao = GetLocalScheduleDao();
			int op = 2;
			localDao->InsertRecurrenceException(schedule, &op, true);
		}
	}

	if (allowRetry && ret == kCalErrAuthExpired) {
		paf::string emptyStr("");
		int refreshRet = m_accountAuth->RefreshAccountById(acct.GetAccountId(), emptyStr);
		if (refreshRet == 0)
			ret = DeleteSchedule(schedule, false);
	}

	if (allowRetry) {
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->DeleteSchedule(&acct, &col.GetHref(), schedule);
		if (ret == 0 && schedule->GetAlarmCount() != 0) {
			paf::string uid = schedule->GetUid();
			DeleteScheduleNotification(uid, schedule->GetRecurrenceId()->m_str);
		}
	}
	return ret;
}

/* 0x8103d25a */
int CalendarStorageImpl::DeleteSchedulesByCalendar(uint16_t calendarId)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	int ret = localDao->DeleteByCalendarId(calendarId);
	if (ret == 0)
		DeleteCalendarNotifications(calendarId);
	return ret;
}

/* 0x8103d29a */
int CalendarStorageImpl::DeleteSchedulesByAccount(int64_t accountId)
{
	int ret = 0;
	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		if (it->GetSyncVersion() == accountId) {
			ret = DeleteSchedulesByCalendar(it->GetCalendarId());
			if (ret != 0)
				break;
		}
	}
	return ret;
}

/* 0x8103d36a */
int CalendarStorageImpl::PrepareScheduleQuery(CalendarScheduleQuery *query, void *outResult)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	int ret = localDao->PrepareQuery(query, outResult);
	query->filterSchedules.clear();
	return ret;
}

/* 0x8103d3a2 */
int CalendarStorageImpl::QuerySchedules(const CalendarDateCalcItem *dateItem,
					CalendarScheduleVec *outSchedules,
					CalendarScheduleQuery *query)
{
	int ret = 0;
	switch (query->queryMode) {
	case 0: {
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->QueryByDate(dateItem, outSchedules, query);
		if (ret == 0) {
			CalendarDateCalc *dc = CalendarUtilityFactory::Instance()->GetDateCalc();
			CalendarDateCalcItem startItem = dc->GetStartDate();
			CalendarDateCalcItem endItem = dc->GetEndDate();
			ret = QueryRangeSchedules(&startItem, &endItem, outSchedules, query, 1);
		}
		break;
	}
	case 1: {
		IScheduleDao *localDao = GetLocalScheduleDao();
		localDao->QueryByDate(dateItem, outSchedules, query);
		CalendarDateCalcItem nextItem;
		if (query->sortOrder == 1) {
			CalendarDateCalc *dc = CalendarUtilityFactory::Instance()->GetDateCalc();
			dc->AddDays(*dateItem, 1, nextItem);
			ret = QueryRangeSchedules(dateItem, &nextItem, outSchedules, query, 1);
		} else {
			paf::rtc::DateTime dt = dateItem->GetDateTime();
			if (dt.month == 12) {
				dt.year++;
				dt.month = 1;
			} else {
				dt.month++;
			}
			dt.day = 1;
			nextItem.SetDateTime(dt);
			ret = QueryRangeSchedules(dateItem, &nextItem, outSchedules, query, 1008);
		}
		break;
	}
	case 2: {
		CalendarScheduleVec nonRec;
		CalendarScheduleVec rec;
		SplitFilterSchedules(&query->filterSchedules, &nonRec, &rec);
		if (nonRec.size() != 0) {
			query->filterSchedules = nonRec;
			IScheduleDao *localDao = GetLocalScheduleDao();
			ret = localDao->QueryByDate(dateItem, outSchedules, query);
		}
		if (rec.size() != 0) {
			CalendarDateCalcItem nextItem;
			paf::rtc::DateTime dt = dateItem->GetDateTime();
			if (dt.month == 12) {
				dt.year++;
				dt.month = 1;
			} else {
				dt.month++;
			}
			dt.day = 1;
			nextItem.SetDateTime(dt);
			ret = QueryRangeSchedules(dateItem, &nextItem, outSchedules, query, 0);
		}
		break;
	}
	case 4: {
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->QueryByDate(dateItem, outSchedules, query);
		if (ret == 0) {
			CalendarDateCalc *dc = CalendarUtilityFactory::Instance()->GetDateCalc();
			CalendarDateCalcItem startItem = dc->GetStartDate();
			CalendarDateCalcItem endItem = dc->GetEndDate();
			ret = QueryRangeSchedules(&startItem, &endItem, outSchedules, query, 1);
		}
		break;
	}
	case 5: {
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->QueryByDate(dateItem, outSchedules, query);
		if (ret == 0) {
			CalendarDateCalc *dc = CalendarUtilityFactory::Instance()->GetDateCalc();
			CalendarDateCalcItem startItem = dc->GetStartDate();
			CalendarDateCalcItem endItem = dc->GetEndDate();
			ret = QueryRangeSchedules(&startItem, &endItem, outSchedules, query, 1);
		}
		break;
	}
	case 6: {
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->QueryByDate(dateItem, outSchedules, query);
		if (ret == 0) {
			CalendarDateCalc *dc = CalendarUtilityFactory::Instance()->GetDateCalc();
			CalendarDateCalcItem startItem = dc->GetStartDate();
			CalendarDateCalcItem endItem = dc->GetEndDate();
			ret = QueryRangeSchedules(&startItem, &endItem, outSchedules, query, 1);
		}
		break;
	}
	case 8: {
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->QueryByDate(dateItem, outSchedules, query);
		break;
	}
	default:
		break;
	}
	query->filterSchedules.clear();
	return ret;
}

/* 0x8103d7a6 */
int CalendarStorageImpl::QuerySchedulesDefault(CalendarScheduleVec *outSchedules)
{
	int ret = 0;
	CalendarScheduleQuery query(0, 1);
	CalendarDateCalc *dc = CalendarUtilityFactory::Instance()->GetDateCalc();
	if (dc != NULL) {
		CalendarDateCalcItem startItem = dc->GetStartDate();
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->QueryByDate(&startItem, outSchedules, &query);
		if (ret == 0) {
			CalendarDateCalcItem endItem = dc->GetEndDate();
			ret = QueryRangeSchedules(&startItem, &endItem, outSchedules, &query, 1);
		}
	}
	return ret;
}

/* 0x8103d866 */
int CalendarStorageImpl::QueryRecurringCount()
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->QueryRecurringCount();
}

/* 0x8103d882 */
int CalendarStorageImpl::GetCalendarIdList(void *filterSpec, void *querySpec)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->GetCalendarIdList(filterSpec, querySpec);
}

/* 0x8103d8a6 */
int CalendarStorageImpl::InsertIconImage(uint16_t calendarId, const void *data, SceSize size)
{
	IIconImageDao *dao = CalendarDaoFactory::Instance()->GetIconImageDao(0);
	return dao->InsertIcon(calendarId, data, size);
}

/* 0x8103d8e0 */
int CalendarStorageImpl::ReplaceIcon(uint16_t calendarId, const void *data, SceSize size)
{
	int ret = DeleteIconImage(calendarId);
	if (ret == 0)
		ret = InsertIconImage(calendarId, data, size);
	return ret;
}

/* 0x8103d926 */
int CalendarStorageImpl::FindIconImage(uint16_t calendarId, void **outData, SceSize *outSize)
{
	IIconImageDao *dao = CalendarDaoFactory::Instance()->GetIconImageDao(0);
	return dao->FindIcon(calendarId, outData, outSize);
}

/* 0x8103d960 */
int CalendarStorageImpl::DeleteIconImage(uint16_t calendarId)
{
	IIconImageDao *dao = CalendarDaoFactory::Instance()->GetIconImageDao(0);
	return dao->DeleteIcon(calendarId);
}

/* 0x8103d98e */
bool CalendarStorageImpl::IsOperatingRecommended()
{
	bool val = false;
	if (m_syncPolicy != NULL && !m_syncPolicy->GetIsOperatingRecommended(&val))
		val = false;
	return val;
}

/* 0x8103d9ec */
bool CalendarStorageImpl::IsNotifiedRecommended()
{
	bool val = false;
	if (m_syncPolicy != NULL && !m_syncPolicy->GetIsNotifiedRecommended(&val))
		val = false;
	return val;
}

/* 0x8103da4a */
bool CalendarStorageImpl::ExistUnseenRecommended()
{
	bool val = false;
	if (m_syncPolicy != NULL && !m_syncPolicy->GetExistUnseenRecommended(&val))
		val = false;
	return val;
}

/* 0x8103daa8 */
int CalendarStorageImpl::SetIsNotifiedRecommended(const bool *val)
{
	int ret = 0;
	if (m_syncPolicy != NULL)
		ret = m_syncPolicy->SetIsNotifiedRecommended(*val);
	return ret;
}

/* 0x8103dad4 */
int CalendarStorageImpl::SetIsOperatingRecommended(const bool *val)
{
	int ret = 0;
	if (m_syncPolicy != NULL)
		ret = m_syncPolicy->SetIsOperatingRecommended(*val);
	return ret;
}

/* 0x8103db00 */
int CalendarStorageImpl::SetExistUnseenRecommended(const bool *val)
{
	int ret = 0;
	if (m_syncPolicy != NULL)
		ret = m_syncPolicy->SetExistUnseenRecommended(*val);
	return ret;
}

/* 0x8103db2c */
int CalendarStorageImpl::GetCountByMode(int mode)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->GetCountByMode(mode);
}

/* 0x8103db4c */
int CalendarStorageImpl::GetIsInitFinished(bool *outVal)
{
	int ret = 0;
	if (m_syncPolicy != NULL) {
		if (!m_syncPolicy->GetIsInitFinished(outVal)) {
			*outVal = false;
			if (ret == kCalErrNotInit)
				ret = 0;
		}
	}
	return ret;
}

/* 0x8103db9c */
int CalendarStorageImpl::MarkInitFinished()
{
	SetInitFinishedFlag(true);
	return 0;
}

/* 0x8103dbb8 */
int CalendarStorageImpl::InitDefaultAccountsAndCollections()
{
	int ret = m_accountAuth->InitDefaultAccounts();
	if (ret == 0)
		ret = InitDefaultCollection();
	return ret;
}

/* 0x8103dbea */
int CalendarStorageImpl::ResetQueryState(const paf::string *cutoffCompact)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->ResetQueryState(cutoffCompact);
}

/* 0x8103dc0a */
int CalendarStorageImpl::GetFavoriteSchedules(void *queryParam, void *outSchedules, void *outInfo)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->GetFavoriteSchedules(queryParam, outSchedules, outInfo);
}

/* 0x8103dc36 */
int CalendarStorageImpl::GetNewSchedules(void *queryParam, void *outSchedules, void *outInfo)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->GetNewSchedules(queryParam, outSchedules, outInfo);
}

/* 0x8103dc62 */
int CalendarStorageImpl::GetNextRecurrenceTime(const paf::string *uid,
					       const paf::string *recurrenceId,
					       paf::datetime::DateTime *outNextTime,
					       const paf::datetime::DateTime *baseTime,
					       int isStartOnly)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->GetNextRecurrenceTime(uid, recurrenceId, outNextTime, baseTime,
					       reinterpret_cast<void *>(isStartOnly));
}

/* 0x8103dca4 */
int CalendarStorageImpl::OnGoogleIcsParsed(
	int status,
	const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
	GoogleIcsSyncContext *ctx)
{
	int ret = 0;
	if (status != 0) {
		ret = status;
	} else if (events->size() != 0) {
		uint16_t calId = ctx->calendarId;
		int32_t providerType = ctx->providerType;
		paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > inRange;
		paf::vector<CalDavResourceRef> outOfRangeRefs;
		FilterEventsBySyncWindow(&ctx->items, events, &inRange, &outOfRangeRefs);
		if (inRange.size() != 0) {
			bool isEmpty = IsCalendarEmpty(&calId);
			if (ApplySyncedEventsToLocal(&providerType, &calId, &inRange, isEmpty) ==
			    kCalErrScheduleLimit)
				ret = kCalErrScheduleLimit;
		}
		if (outOfRangeRefs.size() != 0) {
			int32_t mode = 0;
			DeleteSyncedSchedules(&providerType, &calId, &outOfRangeRefs, &mode);
		}
	}
	return ret;
}

/* 0x8103ddc6 */
int CalendarStorageImpl::OnIcsFeedParsed(
	int status,
	const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
	IcsSyncFeedContext *ctx)
{
	int ret = 0;
	if (status != 0) {
		ret = status;
	} else {
		paf::rtc::Tick nowTick;
		paf::rtc::Tick startTick;
		paf::rtc::Tick endTick;
		paf::rtc::GetCurrentTick(&nowTick);
		if (CalcSyncWindowTicks(nowTick, &startTick, &endTick) && events->size() != 0) {
			paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > inRange;
			paf::vector<CalDavResourceRef> outOfRangeRefs;
			for (size_t i = 0; i < events->size(); ++i) {
				if ((*events)[i].OverlapsTickRange(startTick, endTick)) {
					inRange.push_back((*events)[i]);
					paf::string fname = CalMakeEventIcsFilename((*events)[i]);
					if (!fname.empty()) {
						CalDavResourceRef ref;
#ifdef CALENDAR_BG_BUILD
						ref.href = "/" + fname;
#else
						ref.href = paf::string("/") + fname;
#endif
						m_syncedFeedRefs.push_back(ref);
					}
				} else {
					CalDavResourceRef ref;
					ref.etag = (*events)[i].GetUid();
					ref.href = (*events)[i].GetUid();
					ref.content = (*events)[i].GetRecurrenceId();
					outOfRangeRefs.push_back(ref);
				}
			}
			uint16_t calId = ctx->calendarId;
			int32_t providerType = ctx->providerType;
			if (inRange.size() != 0) {
				bool isEmpty = IsCalendarEmpty(&calId);
				if (ApplySyncedEventsToLocal(&providerType, &calId, &inRange,
							     isEmpty) == kCalErrScheduleLimit)
					ret = kCalErrScheduleLimit;
			}
			if (outOfRangeRefs.size() != 0) {
				int32_t mode = 0;
				DeleteSyncedSchedules(&providerType, &calId, &outOfRangeRefs,
						      &mode);
			}
		}
	}
	return ret;
}

/* 0x8103dff0 */
CalendarScheduleVec CalendarStorageImpl::CollectScheduleFamily(const CalendarSchedule *sched)
{
	CalendarScheduleVec result;
	if (sched->HasRecurrence()) {
		CalendarSchedule tmp(*sched);
		tmp.NormalizeTimeZone(-1);
		IScheduleDao *localDao = GetLocalScheduleDao();
		if (localDao->UpdateScheduleFavorite(&tmp) != 0)
			result.push_back(*sched);
		else
			QueryScheduleFamilyByUid(sched, &result);
	} else {
		result.push_back(*sched);
	}
	return result;
}

/* 0x8103e08e */
int CalendarStorageImpl::QueryScheduleFamilyByUid(const CalendarSchedule *sched,
						  CalendarScheduleVec *outSchedules)
{
	CalendarDateCalcItem item;
	CalendarScheduleQuery query(2, 1);
	query.recurrenceMode = 2;
	query.filterSchedules.push_back(*sched);
	query.onlyVisibleCalendars = false;
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->QueryByDate(&item, outSchedules, &query);
}

/* 0x8103e11e */
int CalendarStorageImpl::SetInitFinishedFlag(bool val)
{
	int ret = 0;
	if (m_syncPolicy != NULL)
		ret = m_syncPolicy->SetIsInitFinished(val);
	return ret;
}

/* 0x8103e150 */
int CalendarStorageImpl::ReloadCollectionCache()
{
	int ret = 0;
	m_collectionCache.Clear();
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao != NULL) {
		paf::vector<CalendarAccount> accounts;
		if (m_accountAuth->CopyAccounts(&accounts) == 0) {
			for (paf::vector<CalendarAccount>::iterator aIt = accounts.begin();
			     aIt != accounts.end(); aIt++) {
				paf::vector<CalendarCollection> cols;
				cols.clear();
				ret = dao->GetCollectionsByAccountId(&(*aIt), &cols);
				if (ret == 0) {
					for (paf::vector<CalendarCollection>::iterator cIt =
						     cols.begin();
					     cIt != cols.end(); cIt++) {
						m_collectionCache.Add(*cIt);
					}
				}
			}
		}
	}
	return ret;
}

/* 0x8103e2c2 */
int CalendarStorageImpl::InitDefaultCollection()
{
	int ret = 0;
	paf::string displayName = m_initParam.GetDefaultCollection().GetDisplayName();
	int64_t colorId = m_initParam.GetDefaultCollection().GetColorId();
	CalendarCollectionInitParam initParam(displayName, 1);
	CalendarCollection col(initParam);
	col.UpdateLastModifiedTime();
	col.SetColorId(colorId);
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao != NULL)
		ret = dao->InsertCollection(&col);
	return ret;
}

/* 0x8103e38a */
int CalendarStorageImpl::InsertSchedulesLocal(CalendarScheduleVec *schedules,
					      uint32_t *outInserted)
{
	CalendarSyncBatchLimit limit = BuildSyncBatchLimit(false);
	IScheduleDao *localDao = GetLocalScheduleDao();
	int ret = localDao->MergeScheduleBatch(schedules, outInserted, &limit);
	for (size_t i = 0; i < *outInserted; ++i)
		SyncScheduleNotification(&(*schedules)[i], false);
	return ret;
}

/* 0x8103e42e */
int CalendarStorageImpl::UpdateSchedulesLocal(CalendarScheduleVec *schedules)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	int ret = localDao->UpdateScheduleBatch(schedules);
	if (ret == 0) {
		for (size_t i = 0; i < schedules->size(); ++i) {
			CalendarNotificationRecord rec;
			if (BuildNotificationRecord(&schedules->at(i), &rec, true))
				UpdateScheduleNotification(rec);
		}
	}
	return ret;
}

/* 0x8103e4c6 */
int CalendarStorageImpl::ReplaceSchedulesLocal(CalendarScheduleVec *schedules)
{
	CalendarSyncBatchLimit limit = BuildSyncBatchLimit(false);
	IScheduleDao *localDao = GetLocalScheduleDao();
	int ret = localDao->SyncScheduleChanges(schedules, &limit);
	if (ret == 0) {
		for (size_t i = 0; i < schedules->size(); ++i) {
			CalendarNotificationRecord rec;
			if (BuildNotificationRecord(&schedules->at(i), &rec, true))
				UpdateScheduleNotification(rec);
		}
	}
	return ret;
}

/* 0x8103e576 */
int CalendarStorageImpl::SyncSingleScheduleRemote(CalendarSchedule *schedule, bool allowRetry)
{
	CalendarCollection col;
	CalendarAccount acct;
	int ret = ResolveScheduleOwner(schedule, &col, &acct);
	if (ret != 0)
		return ret;

	IScheduleDao *remoteDao = GetScheduleDaoForAccount(&acct);
	if (remoteDao == NULL)
		return CAL_ERR_INTERNAL;

	schedule->HasRecurrence();
	if (acct.GetProviderType() != 0) {
		if (remoteDao->InsertSchedule(&acct, &col.GetHref(), schedule, NULL) != 0) {
			IScheduleDao *localDao = GetLocalScheduleDao();
			int op = 0;
			ret = localDao->InsertRecurrenceException(schedule, &op, false);
		} else {
			IScheduleDao *localDao = GetLocalScheduleDao();
			int op = 0;
			ret = localDao->InsertRecurrenceException(schedule, &op, true);
		}
	}

	if (allowRetry && ret == kCalErrAuthExpired) {
		paf::string emptyStr("");
		int refreshRet = m_accountAuth->RefreshAccountById(acct.GetAccountId(), emptyStr);
		if (refreshRet == 0)
			ret = SyncSingleScheduleRemote(schedule, false);
	}
	return ret;
}

/* 0x8103e728 */
int CalendarStorageImpl::SyncSchedulesRemote(CalendarScheduleVec *schedules,
					     paf::vector<uint32_t> *outFailedIndices,
					     bool allowRetry)
{
	int ret = 0;
	CalendarCollection col;
	CalendarAccount acct;
	const CalendarScheduleVec *constScheds = schedules;
	for (size_t i = 0; i < schedules->size(); ++i) {
		ret = ResolveScheduleOwner(&(*constScheds)[i], &col, &acct);
		if (ret != 0)
			break;
		IScheduleDao *remoteDao = GetScheduleDaoForAccount(&acct);
		if (remoteDao == NULL)
			return CAL_ERR_INTERNAL;

		CalendarScheduleVec family = CollectScheduleFamily(&(*constScheds)[i]);
		CalendarScheduleUpdateParam updateParam;
		ret = remoteDao->UpdateSchedule(&acct, &col.GetHref(), &family, &updateParam);

		IScheduleDao *localDao = GetLocalScheduleDao();
		if (ret != 0) {
			int op = 1;
			localDao->InsertRecurrenceException(&(*schedules)[i], &op, false);
		} else {
			int op = 1;
			localDao->InsertRecurrenceException(&(*schedules)[i], &op, true);
		}

		if (ret == kCalErrAuthExpired) {
			if (allowRetry) {
				paf::string emptyStr("");
				int refreshRet = m_accountAuth->RefreshAccountById(
					acct.GetAccountId(), emptyStr);
				if (refreshRet == 0) {
					CalendarScheduleVec single;
					single.push_back((*constScheds)[i]);
					ret = SyncSchedulesRemote(&single, outFailedIndices, false);
				}
			} else {
				uint32_t idx = i;
				outFailedIndices->push_back(idx);
			}
		} else if (ret != 0) {
			uint32_t idx = i;
			outFailedIndices->push_back(idx);
		}
	}
	return ret;
}

/* 0x8103e988 */
int CalendarStorageImpl::SyncReplacedSchedulesRemote(CalendarScheduleVec *schedules)
{
	int ret = 0;
	paf::string href("");
	CalendarList colList;
	{
		CalendarFilter filter(false);
		int32_t cond = 0;
		filter.AddCondition(&cond);
		cond = 9;
		filter.AddCondition(&cond);
		cond = 7;
		filter.AddCondition(&cond);
		filter.SetMode(1);
		GetCollectionListByFilter(&colList, &filter);
	}

	uint16_t calId = (*schedules)[0].GetCalendarId();
	int64_t accountId = 0;
	bool found = false;
	for (int i = 0; i < colList.GetCount(); ++i) {
		CalendarCollection *c = colList.GetAt(i);
		if (calId == c->GetCalendarId()) {
			accountId = c->GetSyncVersion();
			href = c->GetHref();
			found = true;
			break;
		}
	}
	colList.Clear();
	if (!found)
		return kCalErrCalNotFound;

	if (m_accountAuth != NULL) {
		CalendarAccount acct;
		ret = m_accountAuth->GetAccountById(accountId, &acct, false);
		if (ret != 0)
			return ret;

		if (acct.GetProviderType() != 0) {
			IScheduleDao *remoteDao = GetScheduleDaoForAccount(&acct);
			if (remoteDao == NULL)
				return CAL_ERR_INTERNAL;

			m_accountAuth->RefreshAuth(&acct);
			for (size_t j = 0; j < schedules->size(); ++j) {
				int opRet;
				if (remoteDao->InsertSchedule(&acct, &href, &(*schedules)[j],
							      NULL) != 0) {
					IScheduleDao *localDao = GetLocalScheduleDao();
					int op = 3;
					opRet = localDao->InsertRecurrenceException(
						&(*schedules)[j], &op, false);
				} else {
					IScheduleDao *localDao = GetLocalScheduleDao();
					int op = 3;
					opRet = localDao->InsertRecurrenceException(
						&(*schedules)[j], &op, true);
				}
				if (opRet != 0)
					ret = opRet;
			}
		}
	}
	return ret;
}

/* 0x8103ec40 */
int CalendarStorageImpl::ApplySyncedEventsToLocal(
	const int32_t *providerType, const uint16_t *calendarId,
	const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
	bool fullSync)
{
	GetLocalScheduleDao();
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > nonRec;
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > rec;
	SplitEventsByRecurrence(
		const_cast<paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *>(events),
		&nonRec, &rec);

	CalendarScheduleUpdateParam param;
	if (*providerType == 2)
		param.SetFlags(2);
	else
		param.SetFlags(6);

	ApplyRecurringEventsToLocal(*calendarId, &rec, &param);
	return SyncNonRecurringEventsToLocal(*calendarId, &nonRec, &param, fullSync);
}

/* 0x8103ed2a */
int CalendarStorageImpl::DeleteSyncedSchedules(const int32_t *providerType,
					       const uint16_t *calendarId,
					       paf::vector<CalDavResourceRef> *refs,
					       const int32_t *mode)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	if (CalendarDaoFactory::Instance()->GetCollectionDao(*providerType) != NULL) {
		if (*mode == 0) {
			for (paf::vector<CalDavResourceRef>::iterator it = refs->begin();
			     it != refs->end(); it++) {
				paf::string uid(it->etag);
				paf::string recId(it->content);
				localDao->DeleteByUidList(*calendarId, &uid, &recId);
			}
		} else if (*mode == 1) {
			localDao->SyncSchedules(*calendarId, refs);
		}
	}
	return 0;
}

/* 0x8103ee3e */
int CalendarStorageImpl::SyncNonRecurringEventsToLocal(
	uint16_t calendarId,
	const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
	CalendarScheduleUpdateParam *updateParam, bool fullSync)
{
	IScheduleDao *localDao = GetLocalScheduleDao();
	paf::vector<CalendarSyncedScheduleEntry> synced;
	if (localDao != NULL) {
		bool isRec = IsRecommendedCalendar(calendarId);
		CalendarSyncBatchLimit limit = BuildSyncBatchLimit(isRec);
		int ret = localDao->SyncCalendarBatch(
			calendarId,
			const_cast<paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *>(
				events),
			&synced, updateParam, &limit, fullSync);
		if (ret != 0)
			return ret;

		for (paf::vector<CalendarSyncedScheduleEntry>::iterator it = synced.begin();
		     it != synced.end(); ++it) {
			SyncScheduleNotification(&it->schedule, it->syncAction != 0);
		}
	}
	return 0;
}

/* 0x8103ef72 */
int CalendarStorageImpl::SyncCollectionSchedulesInternal(CalendarCollection *col,
							 CalendarSyncParam *syncParam,
							 bool allowRetry)
{
	int ret = 0;
	if (!col->IsReadOnly())
		return ret;

	CalendarAccount acct;
	ret = GetAccountById(col->GetSyncVersion(), &acct);
	if (ret != 0)
		return ret;

	int32_t providerType = acct.GetProviderType();
	if (allowRetry && (providerType == 1 || providerType == 3))
		SyncPendingReplaceOperations(col);

	ICollectionDao *colDao = CalendarDaoFactory::Instance()->GetCollectionDao(providerType);
	paf::string ctag(col->GetCtag());
	paf::rtc::DateTime curDt;
	CalGetCurrentUtcDateTime(&curDt);
	if (colDao->HasCollectionChanged(&acct, col, &ctag) || NeedsSyncByDate(col, &curDt)) {
		GetSyncDateRange(syncParam);
		switch (providerType) {
		case 1:
		case 3: {
			paf::vector<CalDavResourceRef> refs;
			ret = colDao->FetchCalendarResources(&acct, col, syncParam, &refs);
			if (ret == 0) {
				ret = SyncCalDavBatch(&acct, col, syncParam, &refs);
				if (ret == 0 || ret == kCalErrSyncCountLimit ||
				    ret == kCalErrScheduleLimit) {
					if (colDao != NULL) {
						ctag = static_cast<CalDavCollectionDao *>(colDao)
							       ->GetCtag();
						col->SetCtag(ctag);
					}
					col->UpdateLastSyncTime();
					UpdateCollectionInternal(col, 2);
				}
			}
			break;
		}
		case 2: {
			paf::string nowStr;
			int utcRet = CalGetCurrentUtcString(nowStr);
			paf::common::SharedPtr<paf::HttpFile> httpFile;
			ret = FetchRemoteCollections(providerType, col, &httpFile);
			if (ret == 0 && httpFile) {
				if (httpFile->IsOpened()) {
					paf::vector<GoogleCalendarEventItem> googleItems;
					if (FetchRemoteUpdates(providerType, col, &googleItems) !=
					    0) {
						ret = SyncIcsFeedStream(&acct, col, httpFile);
					} else {
						ret = SyncGoogleFeedStream(&acct, col, httpFile,
									   &googleItems);
					}
					httpFile->Close();
					if (utcRet == 0) {
						col->SetLastSyncTime(nowStr);
						UpdateCollectionInternal(col, 2);
					}
				}
			}
			break;
		}
		default:
			break;
		}
	}

	if (providerType == 3 && allowRetry && ret == kCalErrAuthExpired) {
		paf::string emptyStr("");
		int refreshRet = m_accountAuth->RefreshAccountById(acct.GetAccountId(), emptyStr);
		if (refreshRet == 0)
			ret = SyncCollectionSchedulesInternal(col, syncParam, false);
	}

	if (allowRetry && (providerType == 1 || providerType == 3))
		SyncPendingOperations(col);

	return ret;
}

/* 0x8103f316 */
bool CalendarStorageImpl::NeedsSyncByDate(const CalendarCollection *col,
					  const paf::rtc::DateTime *curDate)
{
	paf::string lastSync(col->GetLastSyncTime());
	if (lastSync.empty())
		return true;
	paf::rtc::DateTime syncDt;
	CalParseCompactDateTime(lastSync, syncDt);
	return syncDt.year < curDate->year || syncDt.month < curDate->month ||
	       syncDt.day < curDate->day;
}

/* 0x8103f3ce */
int CalendarStorageImpl::SyncPendingOperations(const CalendarCollection *col)
{
	int ret = 0;
	IScheduleDao *localDao = GetLocalScheduleDao();
	if (localDao != NULL) {
		CalendarOperationList ops;
		ret = localDao->DeleteRecurrenceByCalendar(col->GetCalendarId(), &ops);
		if (ret == 0) {
			for (paf::vector<CalendarScheduleOperation>::iterator it = ops.Begin();
			     it != ops.End(); it++) {
				switch (it->GetOperation()) {
				case 0:
					ret = SyncPendingInsert(&(*it));
					break;
				case 1:
					ret = SyncPendingUpdate(col, &(*it));
					break;
				case 2:
					ret = SyncPendingDelete(col, &(*it));
					break;
				default:
					break;
				}
			}
		}
	}
	return ret;
}

/* 0x8103f4ec */
int CalendarStorageImpl::SyncPendingReplaceOperations(const CalendarCollection *col)
{
	int ret = 0;
	IScheduleDao *localDao = GetLocalScheduleDao();
	if (localDao != NULL) {
		CalendarOperationList ops;
		ret = localDao->DeleteRecurrenceByCalendar(col->GetCalendarId(), &ops);
		if (ret == 0) {
			for (paf::vector<CalendarScheduleOperation>::iterator it = ops.Begin();
			     it != ops.End(); it++) {
				if (it->GetOperation() == 3) {
					ret = SyncPendingInsert(&(*it));
					if (ret != 0)
						ret = SyncPendingUpdate(col, &(*it));
				}
			}
		}
	}
	return ret;
}

/* 0x8103f5de */
int CalendarStorageImpl::SyncPendingInsert(const CalendarScheduleOperation *op)
{
	CalendarScheduleVec schedules;
	int ret = QueryPendingOpSchedules(op, &schedules);
	if (schedules.size() != 0) {
		SyncSingleScheduleRemote(&schedules[0], true);
	} else {
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->DeleteRecurrenceByUid(
			reinterpret_cast<const paf::string *>(op));
	}
	return ret;
}

/* 0x8103f676 */
int CalendarStorageImpl::SyncPendingUpdate(const CalendarCollection * /*col*/,
					   const CalendarScheduleOperation *op)
{
	CalendarScheduleVec schedules;
	QueryPendingOpSchedules(op, &schedules);
	int ret;
	if (schedules.size() != 0) {
		paf::vector<uint32_t> failedIndices;
		ret = SyncSchedulesRemote(&schedules, &failedIndices, true);
	} else {
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->DeleteRecurrenceByUid(
			reinterpret_cast<const paf::string *>(op));
	}
	return ret;
}

/* 0x8103f722 */
int CalendarStorageImpl::SyncPendingDelete(const CalendarCollection *col,
					   const CalendarScheduleOperation *op)
{
	CalendarAccount acct;
	int ret = m_accountAuth->GetAccountById(col->GetSyncVersion(), &acct, true);
	if (ret == 0) {
		IScheduleDao *remoteDao = GetScheduleDaoForAccount(&acct);
		if (remoteDao != NULL) {
			CalendarSchedule sched(NULL);
			sched.SetUid(op->GetUid());
			ret = remoteDao->DeleteSchedule(&acct, &col->GetHref(), &sched);
			if (ret == 0) {
				IScheduleDao *localDao = GetLocalScheduleDao();
				ret = localDao->DeleteRecurrenceByUid(
					reinterpret_cast<const paf::string *>(op));
			}
		}
	}
	return ret;
}

/* 0x8103f810 */
int CalendarStorageImpl::QueryPendingOpSchedules(const CalendarScheduleOperation *op,
						 CalendarScheduleVec *outSchedules)
{
	CalendarDateCalcItem item;
	CalendarSchedule sched(NULL);
	sched.SetUid(op->GetUid());
	sched.SetRecurrenceId(op->GetRecurrenceId(), 122, -1, 0);

	CalendarScheduleQuery query(2, 1);
	query.onlyVisibleCalendars = false;
	query.recurrenceMode = 2;
	query.filterSchedules.push_back(sched);

	int ret;
	if (op->GetRecurrenceId().empty()) {
		query.queryMode = 2;
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->QueryByDate(&item, outSchedules, &query);
	} else {
		query.queryMode = 3;
		IScheduleDao *localDao = GetLocalScheduleDao();
		ret = localDao->QueryByDate(&item, outSchedules, &query);
	}
	return ret;
}

/* 0x8103f91a */
int CalendarStorageImpl::SyncCalDavBatch(const CalendarAccount *account,
					 const CalendarCollection *col,
					 const CalendarSyncParam *syncParam,
					 paf::vector<CalDavResourceRef> *refs)
{
	int ret = 0;
	int32_t providerType = account->GetProviderType();
	CalDavCollectionDao *colDao = static_cast<CalDavCollectionDao *>(
		CalendarDaoFactory::Instance()->GetCollectionDao(providerType));

	size_t offset = 0;
	bool done = false;
	bool hitLimit = false;
	paf::string origCtag(col->GetCtag());
	uint16_t calId = col->GetCalendarId();
	bool isEmpty = IsCalendarEmpty(&calId);

	while (true) {
		paf::vector<CalDavResourceRef> batch;
		size_t chunk = refs->size() - offset;
		if (chunk <= 300)
			done = true;
		else
			chunk = 300;
		size_t nextOffset = offset + chunk;
		if (nextOffset > 3000) {
			nextOffset = 3000;
			done = true;
			hitLimit = true;
		}
		batch.ensure_capacity(nextOffset - offset);
		for (size_t i = offset; i < nextOffset; ++i)
			batch.push_back((*refs)[i]);

		if (batch.size() != 0) {
			paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > events;
			paf::string minEtag(col->GetCtag());
			if (!colDao->FetchMultiGetEvents(account, col, &minEtag, syncParam, &batch,
							 &events))
				break;
			if (events.size() != 0) {
				uint16_t cid = col->GetCalendarId();
				ret = ApplySyncedEventsToLocal(&account->GetProviderType(), &cid,
							       &events, isEmpty);
				if (ret == kCalErrScheduleLimit)
					break;
			}
		}
		offset = nextOffset;
		if (done)
			break;
	}

	if (!isEmpty) {
		uint16_t cid = col->GetCalendarId();
		int32_t mode = 1;
		DeleteSyncedSchedules(&account->GetProviderType(), &cid, refs, &mode);
	}
	if (hitLimit)
		ret = kCalErrSyncCountLimit;
	return ret;
}

/* 0x8103fbaa */
int CalendarStorageImpl::SyncIcsFeedStream(const CalendarAccount *account,
					   const CalendarCollection *col,
					   paf::common::SharedPtr<paf::HttpFile> httpFile)
{
	CalendarIcsParser parser(NULL);
	IcsSyncFeedContext ctx;
	ctx.calendarId = col->GetCalendarId();
	ctx.providerType = account->GetProviderType();

	int ret = parser.ParseFile(httpFile.get(), this, &CalendarStorageImpl::OnIcsFeedParsed,
				   ctx);
	if (ret == 0) {
		uint16_t cid = col->GetCalendarId();
		int32_t mode = 1;
		DeleteSyncedSchedules(&account->GetProviderType(), &cid, &m_syncedFeedRefs, &mode);
		m_syncedFeedRefs.clear();
	}
	return ret;
}

/* 0x8103fc80 */
int CalendarStorageImpl::SyncGoogleFeedStream(
	const CalendarAccount *account, const CalendarCollection *col,
	paf::common::SharedPtr<paf::HttpFile> httpFile,
	const paf::vector<GoogleCalendarEventItem> *googleItems)
{
	GoogleIcsSyncContext ctx = { *googleItems, col->GetCalendarId(),
				     account->GetProviderType() };

	CalendarIcsParser parser(NULL);
	parser.ParseFile(httpFile.get(), this, &CalendarStorageImpl::OnGoogleIcsParsed, ctx);

	paf::vector<CalDavResourceRef> cancelRefs;
	BuildGoogleCancelRefs(const_cast<paf::vector<GoogleCalendarEventItem> *>(googleItems),
			      &cancelRefs);
	if (cancelRefs.size() != 0) {
		uint16_t cid = col->GetCalendarId();
		int32_t mode = 0;
		DeleteSyncedSchedules(&account->GetProviderType(), &cid, &cancelRefs, &mode);
	}
	return 0;
}

/* 0x8103fd94 */
void CalendarStorageImpl::FilterEventsBySyncWindow(
	const paf::vector<GoogleCalendarEventItem> *googleItems,
	const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *inRange,
	paf::vector<CalDavResourceRef> *outOfRangeRefs)
{
	paf::rtc::Tick nowTick;
	paf::rtc::Tick startTick;
	paf::rtc::Tick endTick;
	paf::rtc::GetCurrentTick(&nowTick);
	if (CalcSyncWindowTicks(nowTick, &startTick, &endTick))
		ClassifyEventsByRange(events, googleItems, startTick, endTick, inRange,
				      outOfRangeRefs);
}

/* 0x8103fe18 */
void CalendarStorageImpl::BuildGoogleCancelRefs(
	paf::vector<GoogleCalendarEventItem> *items,
	paf::vector<CalDavResourceRef> *outRefs)
{
	paf::string cancelled("cancelled");
	for (paf::vector<GoogleCalendarEventItem>::iterator it = items->begin();
	     it != items->end(); it++) {
		if (EndsWith(it->m_status, cancelled)) {
			CalDavResourceRef ref;
			ref.etag = it->m_iCalUid;
			ref.href = it->m_iCalUid;
			ref.content = it->m_recurrenceId;
			outRefs->push_back(ref);
		}
	}
}

/* 0x8103ff16 */
bool CalendarStorageImpl::EndsWith(const paf::string &str, const paf::string &suffix)
{
	bool matched = false;
	size_t suffixLen = suffix.size();
	if (str.size() >= suffixLen) {
		paf::string tail = str.substr(str.size() - suffixLen, suffixLen);
		if (tail == suffix)
			matched = true;
	}
	return matched;
}

/* 0x8103ffb8 */
void CalendarStorageImpl::ClassifyEventsByRange(
	const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
	const paf::vector<GoogleCalendarEventItem> *googleItems,
	const paf::rtc::Tick &startTick, const paf::rtc::Tick &endTick,
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *inRange,
	paf::vector<CalDavResourceRef> *outOfRangeRefs)
{
	for (size_t i = 0; i < events->size(); ++i) {
		IcsParsedEvent ev((*events)[i]);
		if (ev.OverlapsTickRange(startTick, endTick)) {
			if (MatchesGoogleUpdateItem(&ev, googleItems))
				inRange->push_back((*events)[i]);
		} else {
			CalDavResourceRef ref;
			ref.etag = ev.GetUid();
			ref.href = ev.GetUid();
			ref.content = ev.GetRecurrenceId();
			outOfRangeRefs->push_back(ref);
		}
	}
}

/* 0x810400a8 */
bool CalendarStorageImpl::MatchesGoogleUpdateItem(
	const IcsParsedEvent *ev,
	const paf::vector<GoogleCalendarEventItem> *items)
{
	bool matched = false;
	for (size_t i = 0; i < items->size(); ++i) {
		GoogleCalendarEventItem item(items->at(i));
		if (ev->GetUid().compare(item.m_iCalUid) == 0) {
			paf::string recId = FormatEventRecurrenceId(ev);
			if ((recId.compare(item.m_recurrenceId) == 0 &&
			     item.m_status.compare(paf::string("cancelled")) != 0) ||
			    (ev->GetRecurrenceId().empty() && !item.m_recurrenceId.empty() &&
			     item.m_status.compare(paf::string("cancelled")) == 0)) {
				matched = true;
				break;
			}
		}
	}
	return matched;
}

/* 0x8104025c */
paf::string CalendarStorageImpl::FormatEventRecurrenceId(const IcsParsedEvent *ev)
{
	paf::string out("");
	CalendarSchedule sched(NULL);
	uint16_t calId = 1;
	CalConvertIcsEventToSchedule(*ev, sched, &calId, -1);
	if (sched.GetRecurrenceId()->m_str.empty()) {
		out = "";
	} else if (sched.GetRecurrenceId()->m_str.size() <= 8) {
		out = CalFormatCompactToIcal(sched.GetRecurrenceId()->m_str, true);
	} else {
		out = CalFormatCompactToIcalUtc(sched.GetRecurrenceId()->m_str);
	}
	return out;
}

/* 0x81040346 */
int CalendarStorageImpl::ResolveScheduleOwner(const CalendarSchedule *schedule,
					      CalendarCollection *outCol,
					      CalendarAccount *outAccount)
{
	uint16_t calId = schedule->GetCalendarId();
	int ret = GetCollectionById(calId, outCol);
	if (ret == 0)
		ret = GetAccountById(outCol->GetSyncVersion(), outAccount);
	return ret;
}

/* 0x8104039e */
IScheduleDao *CalendarStorageImpl::GetScheduleDaoForAccount(const CalendarAccount *account)
{
	ScheduleSyncState state;
	state.SetProviderType(account->GetProviderType());
	return CalendarDaoFactory::Instance()->GetScheduleDao(state);
}

/* 0x810403fc */
int CalendarStorageImpl::UpdateCollectionCache(uint16_t /*calendarId*/,
					       const CalendarCollection *col, int32_t updateKind)
{
	int ret = CAL_ERR_INTERNAL;
	CalendarCollection cached;
	if (m_collectionCache.FindById(col->GetCalendarId(), &cached)) {
		switch (updateKind) {
		case 0:
			cached = *col;
			m_collectionCache.Update(cached);
			ret = 0;
			break;
		case 1:
			cached.SetReadOnly(col->IsReadOnly());
			cached.SetLastSyncTime(col->GetLastSyncTime());
			cached.SetVisible(col->IsVisible());
			m_collectionCache.Update(cached);
			ret = 0;
			break;
		case 2:
			cached.SetCtag(col->GetCtag());
			cached.SetLastSyncTime(col->GetLastSyncTime());
			m_collectionCache.Update(cached);
			ret = 0;
			break;
		case 3:
			cached.SetVisible(col->IsVisible());
			m_collectionCache.Update(cached);
			ret = 0;
			break;
		case 4:
			cached.SetAccountId(col->GetAccountId());
			cached.SetColor(col->GetColor());
			cached.SetColorId(col->GetColorId());
			cached.SetDisplayName(col->GetDisplayName());
			cached.SetAccountName(col->GetAccountName());
			cached.SetHref(col->GetHref());
			cached.SetEtag(col->GetEtag());
			cached.SetCreatedDate(col->GetCreatedDate());
			cached.SetModifiedDate(col->GetModifiedDate());
			cached.SetLastModifiedTime(col->GetLastModifiedTime());
			cached.SetDescription(col->GetDescription());
			cached.SetProviderType(col->GetProviderType());
			cached.SetSyncToken(col->GetSyncToken());
			m_collectionCache.Update(cached);
			ret = 0;
			break;
		default:
			break;
		}
	}
	return ret;
}

/* 0x81040628 */
bool CalendarStorageImpl::HasCollectionInCache(const CalendarCollection *col)
{
	bool found = false;
	if (col->GetCalendarId() != 0 && HasCollectionIdInCache(col->GetCalendarId()))
		return true;

	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		paf::string href(it->GetHref());
		if (href == col->GetHref()) {
			found = true;
			break;
		}
	}
	return found;
}

/* 0x8104073c */
bool CalendarStorageImpl::HasCollectionIdInCache(uint16_t calendarId)
{
	CalendarCollection col;
	return m_collectionCache.FindById(calendarId, &col);
}

/* 0x81040794 */
int CalendarStorageImpl::ApplyRecurringEventsToLocal(
	uint16_t calendarId,
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
	CalendarScheduleUpdateParam *updateParam)
{
	int ret = CAL_ERR_INTERNAL;
	IScheduleDao *localDao = GetLocalScheduleDao();
	for (paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> >::iterator it =
		     events->begin();
	     it != events->end(); ++it) {
		CalendarSchedule sched(NULL);
		CalConvertIcsEventToSchedule(*it, sched, &calendarId, 123);
		CalendarAccount acct;
		bool isUpdate = false;
		if (localDao->CheckScheduleExists(&sched)) {
			isUpdate = true;
			CalendarScheduleVec vec;
			vec.push_back(sched);
			paf::string emptyHref("");
			ret = localDao->UpdateSchedule(&acct, &emptyHref, &vec, updateParam);
		} else {
			paf::string emptyHref("");
			ret = localDao->InsertSchedule(&acct, &emptyHref, &sched, NULL);
			if (ret != 0)
				continue;
		}
		SyncScheduleNotification(&sched, isUpdate);
	}
	return ret;
}

/* 0x8104094c */
int CalendarStorageImpl::QueryRangeSchedules(const CalendarDateCalcItem *startItem,
					     const CalendarDateCalcItem *endItem,
					     CalendarScheduleVec *outSchedules,
					     CalendarScheduleQuery *query, int32_t expandMode)
{
	m_lastQueryOutput = outSchedules;
	CalendarScheduleVec scratch;
	query->recurrenceMode = 1;
	query->endDateTime = endItem->GetDateTime();
	query->recurrenceExpandMode = expandMode;
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->QueryByDate(startItem, outSchedules, query);
}

/* 0x81040a18 */
int CalendarStorageImpl::SplitFilterSchedules(CalendarScheduleVec *src,
					      CalendarScheduleVec *nonRecurring,
					      CalendarScheduleVec *recurring)
{
	for (CalendarScheduleVec::iterator it = src->begin(); it != src->end(); ++it) {
		if (it->HasRecurrence())
			recurring->push_back(*it);
		else
			nonRecurring->push_back(*it);
	}
	return 0;
}

/* 0x81040abe */
int CalendarStorageImpl::SplitEventsByRecurrence(
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *src,
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *nonRecurring,
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *recurring)
{
	for (paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> >::iterator it =
		     src->begin();
	     it != src->end(); ++it) {
		if (it->GetRRule().empty())
			nonRecurring->push_back(*it);
		else
			recurring->push_back(*it);
	}
	return 0;
}

/* 0x81040b68 */
int CalendarStorageImpl::SyncRemoteCollections(bool syncAllAccounts, int64_t accountId,
					       CollectionSyncResult *syncResult, bool allowRetry)
{
	int ret = 0;
	if (accountId == m_accountAuth->GetDefaultAccountId())
		return ret;

	CalendarAccount acct;
	ret = m_accountAuth->GetAccountById(accountId, &acct, true);
	if (ret != 0)
		return ret;

	ICollectionDao *colDao =
		CalendarDaoFactory::Instance()->GetCollectionDao(acct.GetProviderType());
	if (colDao == NULL)
		return CAL_ERR_INTERNAL;

	paf::vector<CalendarCollection> remoteCols;
	ret = colDao->GetCollectionsByAccountId(&acct, &remoteCols);
	if (ret != 0) {
		if (allowRetry && ret == kCalErrAuthExpired) {
			paf::string emptyStr("");
			int refreshRet =
				m_accountAuth->RefreshAccountById(acct.GetAccountId(), emptyStr);
			if (refreshRet == 0)
				ret = SyncRemoteCollections(false, accountId, syncResult, false);
		}
		return ret;
	}

	for (size_t i = 0; i < remoteCols.size(); ++i)
		remoteCols[i].SetSyncVersion(accountId);

	switch (acct.GetProviderType()) {
	case 2: {
		paf::vector<CalendarCollection> supportedCols;
		paf::vector<CalendarCollection> unsupportedCols;
		if (FilterBySwVersion(remoteCols, &supportedCols, &unsupportedCols)) {
			for (paf::vector<CalendarCollection>::iterator it = unsupportedCols.begin();
			     it != unsupportedCols.end(); it++) {
				paf::common::SharedPtr<CalendarCollection> sp(
					new CalendarCollection(*it));
				int32_t action = 1;
				syncResult->AddEntry(action, sp);
			}
			ret = ReconcileRemoteCollections(&supportedCols, syncResult);
			if (ret == 0)
				syncResult->SetExistUnseen(ExistUnseenRecommended());
		}
		break;
	}
	case 3:
		ret = ReconcileRemoteCollections(&remoteCols, syncResult);
		break;
	default:
		break;
	}
	return ret;
}

/* 0x81040e90 */
int CalendarStorageImpl::ReconcileRemoteCollections(paf::vector<CalendarCollection> *remoteCols,
						    CollectionSyncResult *syncResult)
{
	int ret = 0;
	paf::vector<CalendarCollection> localCols = m_collectionCache.CopyAll();
	if (localCols.size() == 0)
		return 0;

	paf::vector<CalendarCollection>::iterator it = localCols.end() + (-1);
	while (true) {
		int64_t matchIdx = 0;
		if (FindCollectionMatch(remoteCols, &(*it), &matchIdx) == 1) {
			if (it->GetSyncVersion() == m_accountAuth->GetRecommendedAccountId() &&
			    it->IsReadOnly()) {
				paf::common::SharedPtr<CalendarCollection> sp(
					new CalendarCollection(*it));
				int32_t action = 0;
				syncResult->AddEntry(action, sp);
			}
			uint16_t calId = it->GetCalendarId();
			ret = DeleteCollectionInternal(it);
			if (ret != 0)
				syncResult->PopBack();
			else
				ret = DeleteSchedulesByCalendar(calId);
		}
		if (it == localCols.begin())
			break;
		it--;
	}

	bool hasNewRecommended = false;
	for (size_t i = 0; i < remoteCols->size(); ++i) {
		int64_t matchIdx = 0;
		int matchKind = FindCollectionMatch(&localCols, &(*remoteCols)[i], &matchIdx);
		if (matchKind == 2) {
			(*remoteCols)[i].SetCalendarId(
				localCols[static_cast<size_t>(matchIdx)].GetCalendarId());
			if (localCols[static_cast<size_t>(matchIdx)].GetColorId() != -1) {
				(*remoteCols)[i].SetColorId(
					localCols[static_cast<size_t>(matchIdx)].GetColorId());
			}
			ret = UpdateCollectionInternal(&(*remoteCols)[i], 4);
		} else if (matchKind <= 1) {
			ret = InsertCollectionInternal(&(*remoteCols)[i]);
			if (ret == 0 &&
			    (*remoteCols)[i].GetSyncVersion() ==
				    m_accountAuth->GetRecommendedAccountId()) {
				hasNewRecommended = true;
			}
		}
	}

	if (hasNewRecommended) {
		bool flag = true;
		SetIsOperatingRecommended(&flag);
		flag = true;
		SetExistUnseenRecommended(&flag);
	}
	m_collectionCache.Sort();
	return ret;
}

/* 0x81041196 */
int CalendarStorageImpl::CollectRecommendedCollections(paf::vector<CalendarCollection> *outCols)
{
	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		if (it->GetSyncVersion() == m_accountAuth->GetRecommendedAccountId())
			outCols->push_back(*it);
	}
	return 0;
}

/* 0x81041264 */
int CalendarStorageImpl::UpdateCollectionInternal(CalendarCollection *col, int32_t updateKind)
{
	int ret = CAL_ERR_INTERNAL;
	uint16_t calId = col->GetCalendarId();
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao != NULL) {
		ret = dao->UpdateCollection(calId, col, updateKind);
		if (ret == 0) {
			CalendarAccount acct;
			m_accountAuth->GetAccountById(col->GetSyncVersion(), &acct, true);
			if (acct.GetProviderType() == 2) {
				bool needIcon = false;
				paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
				for (paf::vector<CalendarCollection>::iterator it = cols.begin();
				     it != cols.end(); it++) {
					if (it->GetCalendarId() == calId &&
					    col->GetLastModifiedTime() !=
						    it->GetLastModifiedTime()) {
						needIcon = true;
					}
				}
				if (needIcon) {
					paf::common::SharedPtr<CalendarHttpDownloadResult> iconRes =
						CalendarHttpDownloader::Instance()->DownloadIcon(
							calId, col->GetDescription());
					if (iconRes) {
						SceSize iconSize = 0;
						uint8_t *iconData = iconRes->GetBuffer(&iconSize);
						ReplaceIcon(calId, iconData, iconSize);
					}
				}
			}
			if (updateKind == 3)
				SetNotificationCalendarAvailable(calId, col->IsVisible());
			ret = UpdateCollectionCache(calId, col, updateKind);
		}
	}
	return ret;
}

/* 0x81041444 */
int CalendarStorageImpl::InsertCollectionInternal(CalendarCollection *col)
{
	int64_t defAccountId = m_accountAuth->GetDefaultAccountId();
	if (col->GetSyncVersion() == defAccountId) {
		uint32_t count = 0;
		paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
		for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end();
		     it++) {
			if (it->GetSyncVersion() == defAccountId)
				++count;
		}
		if (count >= 10)
			return kCalErrLocalCalLimit;
	}

	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao == NULL)
		return CAL_ERR_INTERNAL;

	int ret = dao->InsertCollection(col);
	if (ret == 0) {
		CalendarAccount acct;
		m_accountAuth->GetAccountById(col->GetSyncVersion(), &acct, true);
		if (acct.GetProviderType() == 2) {
			uint16_t calId = col->GetCalendarId();
			paf::common::SharedPtr<CalendarHttpDownloadResult> iconRes =
				CalendarHttpDownloader::Instance()->DownloadIcon(
					calId, col->GetDescription());
			if (iconRes) {
				SceSize iconSize = 0;
				uint8_t *iconData = iconRes->GetBuffer(&iconSize);
				ret = InsertIconImage(calId, iconData, iconSize);
			}
		}
		m_collectionCache.Add(*col);
	}
	return ret;
}

/* 0x8104161e */
int CalendarStorageImpl::DeleteCollectionInternal(
	const paf::vector<CalendarCollection>::iterator &it)
{
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(0);
	if (dao == NULL)
		return CAL_ERR_INTERNAL;

	int ret = dao->DeleteCollection(it->GetCalendarId());
	if (ret == 0) {
		if (it->GetSyncVersion() == m_accountAuth->GetRecommendedAccountId())
			ret = DeleteIconImage(it->GetCalendarId());
		m_collectionCache.RemoveById(it->GetCalendarId());
	}
	return ret;
}

/* 0x810416d6 */
int CalendarStorageImpl::FindCollectionMatch(paf::vector<CalendarCollection> *cols,
					     const CalendarCollection *target, int64_t *outIndex)
{
	int result = 0;
	if (target->GetSyncVersion() == m_accountAuth->GetDefaultAccountId())
		return 3;
	if (cols->size() == 0)
		return 1;

	int64_t idx = 0;
	for (paf::vector<CalendarCollection>::iterator it = cols->begin(); it != cols->end();
	     ++it, ++idx) {
		if (target->GetSyncVersion() == it->GetSyncVersion()) {
			paf::string href(target->GetHref());
			if (href == it->GetHref()) {
				*outIndex = idx;
				result = 2;
				break;
			}
			result = 1;
		}
	}
	return result;
}

/* 0x81041820 */
bool CalendarStorageImpl::IsRecommendedCalendar(uint16_t calendarId)
{
	bool isRec = false;
	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		if (it->GetCalendarId() == calendarId &&
		    it->GetSyncVersion() == m_accountAuth->GetRecommendedAccountId()) {
			isRec = true;
		}
	}
	return isRec;
}

/* 0x81041908 */
uint32_t CalendarStorageImpl::GetMaxScheduleLimit(bool isRecommended)
{
	if (isRecommended)
		return 3000;
	return 7000;
}

/* 0x81041934 */
paf::vector<uint16_t> CalendarStorageImpl::GetCalendarIdsByRecommended(bool isRecommended)
{
	paf::vector<uint16_t> ids;
	paf::vector<CalendarCollection> cols = m_collectionCache.CopyAll();
	for (paf::vector<CalendarCollection>::iterator it = cols.begin(); it != cols.end(); it++) {
		if (isRecommended) {
			if (it->GetSyncVersion() == m_accountAuth->GetRecommendedAccountId()) {
				uint16_t id = it->GetCalendarId();
				ids.push_back(id);
			}
		} else {
			if (it->GetSyncVersion() != m_accountAuth->GetRecommendedAccountId()) {
				uint16_t id = it->GetCalendarId();
				ids.push_back(id);
			}
		}
	}
	return ids;
}

/* 0x81041a6c */
CalendarSyncBatchLimit CalendarStorageImpl::BuildSyncBatchLimit(bool isRecommended)
{
	CalendarSyncBatchLimit limit;
	limit.maxScheduleCount = GetMaxScheduleLimit(isRecommended);
	limit.calendarIds = GetCalendarIdsByRecommended(isRecommended);
	return limit;
}

/* 0x81041ad6 */
int CalendarStorageImpl::VacuumSchedules()
{
	int ret = 0;
	IScheduleDao *localDao = GetLocalScheduleDao();
	if (localDao != NULL)
		ret = localDao->VacuumSchedules();
	return ret;
}

/* 0x81041b00 */
int CalendarStorageImpl::FetchRemoteCollections(int providerType, const CalendarCollection *col,
						paf::common::SharedPtr<paf::HttpFile> *outFile)
{
	int ret = CAL_ERR_INTERNAL;
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(providerType);
	if (dao != NULL)
		ret = dao->FetchRemoteCollections(col, outFile);
	return ret;
}

/* 0x81041b3c */
int CalendarStorageImpl::FetchRemoteUpdates(int providerType, const CalendarCollection *col,
					    paf::vector<GoogleCalendarEventItem> *outItems)
{
	int ret = CAL_ERR_INTERNAL;
	ICollectionDao *dao = CalendarDaoFactory::Instance()->GetCollectionDao(providerType);
	if (dao != NULL)
		ret = dao->FetchRemoteUpdates(col, outItems);
	return ret;
}

/* 0x81041b78 */
bool CalendarStorageImpl::CalcSyncWindowTicks(paf::rtc::Tick nowTick, paf::rtc::Tick *outStart,
					      paf::rtc::Tick *outEnd)
{
	bool ok = false;
	CalendarDateCalc *dc = CalendarUtilityFactory::Instance()->GetDateCalc();
	if (dc != NULL) {
		dc->CalcSyncDateRange(nowTick, outStart, outEnd);
		ok = true;
	}
	return ok;
}

/* 0x81041bc8 */
void CalendarStorageImpl::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == m_authDispatcher)
		HandleAuthEvent(event, arg);
}

/* 0x81041bf0 */
void CalendarStorageImpl::HandleAuthEvent(int32_t event, void *arg)
{
	CalendarAuthForwardEvent fwd;
	if (event == 0 && m_authObserver != NULL && arg != NULL) {
		CalendarAccountAuthEvent *src = static_cast<CalendarAccountAuthEvent *>(arg);
		fwd.accountId = src->accountIdLow;
		fwd.result = src->result;
		m_authObserver->Notify(0, &fwd);
	}
}

/* 0x81041c5c */
bool CalendarStorageImpl::BuildNotificationRecord(const CalendarSchedule *sched,
						  CalendarNotificationRecord *outRec,
						  bool convertToLocal)
{
	paf::rtc::DateTime startDt;
	sched->GetStartDateTime(startDt);
	paf::rtc::DateTime localDt;
	CalDateTimeConvertTz(startDt, sched->GetStartTzIndex(), 122, localDt, -1);

	bool hasRec = sched->HasRecurrence();
	paf::datetime::DateTime utcNow(0, 0, 0, 0, 0, 0, 0);
	if (hasRec)
		utcNow = paf::datetime::DateTime::UTC();

	CalendarAlarmList alarms = sched->GetAlarms();
	for (paf::vector<CalendarAlarm>::iterator it = alarms.Begin();
	     it != alarms.End(); ++it) {
		CalendarNotificationTime ntime;
		it->GetTriggerString(ntime.timeOffset);
		if (hasRec) {
			paf::datetime::DateTime nextDt(0, 0, 0, 0, 0, 0, 0);
			paf::string uid = sched->GetUid();
			GetNextRecurrenceTime(&uid, &ntime.timeOffset, &nextDt, &utcNow, 1);
			localDt.year = nextDt.m_year;
			localDt.month = nextDt.m_month;
			localDt.day = nextDt.m_day;
			localDt.hour = nextDt.m_hour;
			localDt.minute = nextDt.m_minute;
			localDt.second = nextDt.m_second;
			localDt.microsecond = 0;
		} else {
			it->CalcTriggerDateTime(localDt, convertToLocal);
		}
		ntime.time = localDt;
		outRec->times.push_back(ntime);
	}

	if (outRec->times.size() != 0) {
		outRec->scheduleUid = sched->GetUid();
		outRec->recurrenceId = const_cast<CalendarSchedule *>(sched)->GetRecurrenceId()->m_str;
		outRec->calendarId = sched->GetCalendarId();
		outRec->recurrence = sched->HasRecurrence();
		return true;
	}
	return false;
}

/* 0x81041ee8 */
int CalendarStorageImpl::RegisterScheduleNotification(const CalendarNotificationRecord &rec)
{
	int ret = 0;
	if (m_notifService != NULL)
		ret = m_notifService->RegisterNotification(rec);
	return ret;
}

/* 0x81041f10 */
int CalendarStorageImpl::DeleteScheduleNotification(const paf::string &uid,
						    const paf::string &recurrenceId)
{
	int ret = 0;
	if (m_notifService != NULL)
		ret = m_notifService->DeleteBySchedule(uid, recurrenceId);
	return ret;
}

/* 0x81041f3c */
int CalendarStorageImpl::DeleteCalendarNotifications(uint16_t calendarId)
{
	int ret = 0;
	if (m_notifService != NULL)
		ret = m_notifService->DeleteByCalendarId(calendarId);
	return ret;
}

/* 0x81041f7c */
int CalendarStorageImpl::UpdateScheduleNotification(const CalendarNotificationRecord &rec)
{
	int ret = 0;
	if (m_notifService != NULL)
		ret = m_notifService->UpdateNotification(rec);
	return ret;
}

/* 0x81041fa4 */
int CalendarStorageImpl::SetNotificationCalendarAvailable(uint16_t calendarId, bool visible)
{
	int ret = 0;
	if (m_notifService != NULL)
		ret = m_notifService->SetCalendarAvailable(calendarId, visible);
	return ret;
}

/* 0x81041ff4 */
void CalendarStorageImpl::SyncScheduleNotification(const CalendarSchedule *sched, bool isUpdate)
{
	CalendarNotificationRecord rec;
	bool hasAlarms = BuildNotificationRecord(sched, &rec, true);
	if (isUpdate) {
		if (hasAlarms) {
			UpdateScheduleNotification(rec);
		} else {
			paf::string uid = sched->GetUid();
			DeleteScheduleNotification(
				uid,
				const_cast<CalendarSchedule *>(sched)->GetRecurrenceId()->m_str);
		}
	} else if (hasAlarms) {
		RegisterScheduleNotification(rec);
	}
}

/* 0x81042090 */
void CalendarStorageImpl::GetSyncDateRange(CalendarSyncParam *syncParam)
{
	paf::rtc::Tick localTick;
	paf::rtc::GetCurrentLocalTick(&localTick);
	paf::rtc::DateTime nowDt = { 0, 0, 0, 0, 0, 0, 0 };
	paf::rtc::ConvertTickToDateTime(&localTick, &nowDt, NULL);

	paf::rtc::DateTime startDt = nowDt;
	if (nowDt.month <= 3) {
		startDt.month += 9;
		startDt.year--;
	} else {
		startDt.month -= 3;
	}

	paf::rtc::Tick nextDayTick;
	paf::rtc::TickAddDays(&nextDayTick, &localTick, 1);
	paf::rtc::DateTime nextDayDt = { 0, 0, 0, 0, 0, 0, 0 };
	paf::rtc::ConvertTickToDateTime(&nextDayTick, &nextDayDt, NULL);

	paf::rtc::DateTime endDt = { 0, 0, 0, 0, 0, 0, 0 };
	endDt.year = static_cast<uint16_t>(nextDayDt.year + 2);
	endDt.month = nextDayDt.month;
	endDt.day = nextDayDt.day;

	CalendarDateCalc *dc = CalendarUtilityFactory::Instance()->GetDateCalc();
	if (dc != NULL) {
		dc->AdjustDateTime(startDt);
		dc->AdjustDateTime(endDt);
	}
	syncParam->SetStartDate(startDt);
	syncParam->SetEndDate(endDt);
}

/* 0x81042218 */
bool CalendarStorageImpl::FilterBySwVersion(paf::vector<CalendarCollection> srcCols,
					    paf::vector<CalendarCollection> *supportedCols,
					    paf::vector<CalendarCollection> *unsupportedCols)
{
	if (CalendarSystemInfo::Instance() == NULL)
		return false;

	paf::string sysVer = CalendarSystemInfo::Instance()->GetSystemSwVersion();
	for (size_t i = 0; i < srcCols.size(); ++i) {
		CalendarCollection col(srcCols.at(i));
		paf::string minVer = col.GetColorHex();
		if (minVer.empty()) {
			supportedCols->push_back(col);
			continue;
		}
		int32_t cmp = 0;
		if (CompareVersionStrings(sysVer, minVer, &cmp)) {
			if (cmp >= 0)
				supportedCols->push_back(col);
			else
				unsupportedCols->push_back(col);
		}
	}
	return true;
}

/* 0x81042302 */
bool CalendarStorageImpl::CompareVersionStrings(const paf::string &verA,
						const paf::string &verB,
						int32_t *outCmp)
{
	int32_t kGreater = 1;
	int32_t kEqual = 0;
	int32_t kLess = -1;
	double a = sce_paf_atof(verA.c_str());
	double b = sce_paf_atof(verB.c_str());
	if (a == 0.0 || b == 0.0)
		return false;
	if (a > b)
		*outCmp = kGreater;
	else if (a == b)
		*outCmp = kEqual;
	else
		*outCmp = kLess;
	return true;
}

/* 0x810423c8 */
IScheduleDao *CalendarStorageImpl::GetLocalScheduleDao()
{
	ScheduleSyncState state;
	state.SetProviderType(0);
	return CalendarDaoFactory::Instance()->GetScheduleDao(state);
}

/* 0x8104241c */
bool CalendarStorageImpl::IsCalendarEmpty(const uint16_t *calendarId)
{
	paf::vector<uint16_t> ids;
	ids.push_back(*calendarId);
	IScheduleDao *localDao = GetLocalScheduleDao();
	return localDao->QueryHasSchedule(&ids);
}

#ifdef CALENDAR_BG_BUILD
namespace paf {
template <>
void swap<allocator<string> >(allocator<string> &, allocator<string> &)
{
}
template <>
void swap<allocator<CalendarEventImage> >(allocator<CalendarEventImage> &,
					  allocator<CalendarEventImage> &)
{
}
template <>
void swap<allocator<CalendarCollection> >(allocator<CalendarCollection> &,
					  allocator<CalendarCollection> &)
{
}
template <>
void swap<allocator<uint16_t> >(allocator<uint16_t> &, allocator<uint16_t> &)
{
}
}
template paf::vector<paf::string> &
paf::vector<paf::string>::operator=(const paf::vector<paf::string> &);
template paf::vector<CalendarEventImage> &
paf::vector<CalendarEventImage>::operator=(const paf::vector<CalendarEventImage> &);
#endif
