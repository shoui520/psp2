/*
 * Sony CalendarCore CalDavCollectionDao (0x810489d0..0x8104c274, compiled -O0).
 */
#include <http/http.h>

#include "calendar_collection_google_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

/* 0x810489d0 */
CalDavCollectionDao::CalDavCollectionDao()
	: CollectionDaoBase()
	, m_ctag("")
	, m_resources()
	, m_client()
{
}

/* 0x81048a60 / 0x81048aaa */
CalDavCollectionDao::~CalDavCollectionDao()
{
	m_resources.clear();
}

/* 0x81048ac0 */
bool CalDavCollectionDao::HasCollectionChanged(const CalendarAccount *account,
					       const CalendarCollection *col,
					       const paf::string *localCtag)
{
	bool changed = false;
	CalDavRequestContext ctx = CalBuildCalDavRequestContextWithOrigin(
		account, paf::string(col->GetHref().c_str()), paf::string(""));

	if (m_client.FetchCtag(&ctx, &m_ctag) == 0)
		changed = (*localCtag != m_ctag);
	return changed;
}

/* 0x81048bac */
int CalDavCollectionDao::FetchCalendarResources(
	const CalendarAccount *account, const CalendarCollection *col,
	const CalendarSyncParam *syncParam,
	paf::vector<CalDavResourceRef> *outResources)
{
	CalDavRequestContext ctx = CalBuildCalDavRequestContextWithOrigin(
		account, paf::string(col->GetHref().c_str()), paf::string(""));
	CalDavTimeRangeFilter filter = BuildTimeRangeFilter(syncParam);

	return m_client.FetchCalendarQuery(&ctx, &filter, outResources);
}

/* 0x81048c88 */
int CalDavCollectionDao::SyncCollections(const CalendarAccount * /*account*/,
					 const CalendarCollection * /*col*/,
					 void * /*param*/)
{
	return 0;
}

/* 0x81048c9a */
int CalDavCollectionDao::GetCollectionsByAccountId(
	const CalendarAccount *account, paf::vector<CalendarCollection> *outCols)
{
	paf::string accountEmail = account->GetUser() + "@" + account->GetDomain();
	paf::string encodedUser = paf::http::url::Encode(accountEmail.c_str());
	CalDavRequestContext ctx = CalBuildCalDavRequestContext(
		account, encodedUser, paf::string(""));

	paf::vector<CalDavCollectionInfo> colInfos;
	int ret = m_client.FetchCollections(&ctx, &encodedUser, &colInfos);

	if (ret == 0) {
		for (paf::vector<CalDavCollectionInfo>::iterator it = colInfos.begin();
		     it != colInfos.end(); it++) {
			CalendarCollection col(*it);
			outCols->push_back(col);
		}
	}
	return ret;
}

/* 0x81048e02 */
bool CalDavCollectionDao::FetchMultiGetEvents(
	const CalendarAccount *account, const CalendarCollection *col,
	const paf::string *minEtag, const CalendarSyncParam * /*syncParam*/,
	paf::vector<CalDavResourceRef> *refs,
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *outEvents)
{
	int ret = 0;
	bool ok = false;
	CalDavRequestContext ctx = CalBuildCalDavRequestContextWithOrigin(
		account, paf::string(col->GetHref().c_str()), paf::string(""));

	ret = m_client.FetchMultiGet(&ctx, refs, minEtag, outEvents);
	if (ret == 0)
		ok = true;
	return ok;
}

/* 0x81048ef4 */
CalDavTimeRangeFilter CalDavCollectionDao::BuildTimeRangeFilter(
	const CalendarSyncParam *syncParam)
{
	CalDavTimeRangeFilter filter(0);

	switch (syncParam->GetRangeType()) {
	case 0:
		filter.SetType(0);
		filter.SetStartDate(syncParam->GetStartDate());
		filter.SetEndDate(syncParam->GetEndDate());
		break;
	case 1:
		filter.SetType(1);
		filter.SetStartDate(syncParam->GetStartDate());
		filter.SetEndDate(syncParam->GetEndDate());
		break;
	default:
		break;
	}
	return filter;
}
