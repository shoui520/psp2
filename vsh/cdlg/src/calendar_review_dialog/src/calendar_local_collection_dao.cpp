/*
 * Sony CalendarCore LocalCollectionDao (0x8106c4a0..0x8106d7e4).
 */
#include "calendar_collection_google_types.h"
#include "cal_core_const.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

static const int kCalErrCollectionDaoNotReady = (int)0x80108613;
static const int kCalErrCollectionNotFound    = (int)0x80108620;
static const int kCalErrDbNoSuchRecord        = (int)0x80103104;

/* 0x8106c4a0 */
LocalCollectionDao::LocalCollectionDao()
	: CollectionDaoBase()
	, m_sqlDao(NULL)
{
	m_sqlDao = CollectionDaoSqlLocator::Instance()->GetDao();
}

/* 0x8106c4c8 / 0x8106c4e8 */
LocalCollectionDao::~LocalCollectionDao()
{
	CollectionDaoSqlLocator::DestroyInstance();
}

/* 0x8106c50c */
bool LocalCollectionDao::HasCollectionChanged(const CalendarAccount * /*account*/,
					      const CalendarCollection * /*col*/,
					      const paf::string * /*localCtag*/)
{
	return false;
}

/* 0x8106c510 */
int LocalCollectionDao::SyncCollections(const CalendarAccount * /*account*/,
					const CalendarCollection * /*col*/,
					void * /*param*/)
{
	return 0;
}

/* 0x8106c514 */
int LocalCollectionDao::InsertCollection(CalendarCollection *col)
{
	int ret = kCalErrCollectionDaoNotReady;

	if (m_sqlDao != NULL)
		ret = m_sqlDao->InsertCollection(col);
	return ret;
}

/* 0x8106c52e */
int LocalCollectionDao::GetCollectionsByAccountId(const CalendarAccount *account,
						  paf::vector<CalendarCollection> *outCols)
{
	int ret = kCalErrCollectionDaoNotReady;

	if (m_sqlDao != NULL)
		ret = m_sqlDao->GetCollectionsByAccountId(account->m_accountId, outCols);
	return ret;
}

/* 0x8106c556 */
int LocalCollectionDao::GetCollectionsByFilter(CalendarFilter *filter,
					       paf::vector<CalendarCollection> *outCols)
{
	int ret = kCalErrCollectionDaoNotReady;

	if (m_sqlDao != NULL)
		ret = m_sqlDao->GetCollectionsByFilter(filter, outCols);
	return ret;
}

/* 0x8106c570 */
int LocalCollectionDao::UpdateCollection(uint16_t calendarId, const CalendarCollection *col,
					 int updateKind)
{
	if (m_sqlDao == NULL)
		return kCalErrCollectionDaoNotReady;

	int ret = m_sqlDao->UpdateCollection(calendarId, col, updateKind);

	if (ret == kCalErrDbNoSuchRecord)
		return kCalErrCollectionNotFound;
	return ret;
}

/* 0x8106c59e */
int LocalCollectionDao::DeleteCollection(uint16_t calendarId)
{
	int ret = kCalErrCollectionDaoNotReady;

	if (m_sqlDao != NULL)
		ret = m_sqlDao->DeleteCollection(calendarId);
	return ret;
}

/* 0x8106c5ba */
int LocalCollectionDao::GetAppState(CalendarAppState *outState)
{
	return m_sqlDao->GetAppState(outState);
}

/* 0x8106c5c6 */
int LocalCollectionDao::InsertAppState(const CalendarAppState *state)
{
	return m_sqlDao->InsertAppState(state);
}

/* 0x8106c5d2 */
int LocalCollectionDao::UpdateAppStateFlag(const CalendarAppState *state, int flagIndex)
{
	return m_sqlDao->UpdateAppStateFlag(state, flagIndex);
}

/* 0x8106c5de */
int LocalCollectionDao::GetAppAuthInfo(CalendarAppAuthInfo *outInfo)
{
	return m_sqlDao->GetAppAuthInfo(outInfo);
}

/* 0x8106c5ea */
int LocalCollectionDao::InsertAppAuthInfo(const CalendarAppAuthInfo *info)
{
	return m_sqlDao->InsertAppAuthInfo(info);
}

/* 0x8106c5f6 */
int LocalCollectionDao::UpdateAppAuthInfo(const CalendarAppAuthInfo *info)
{
	return m_sqlDao->UpdateAppAuthInfo(info);
}
