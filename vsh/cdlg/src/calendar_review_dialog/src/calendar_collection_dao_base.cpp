/*
 * Sony CalendarCore CollectionDaoBase (0x8106a6e2..0x8106b940).
 */
#include "calendar_collection_google_types.h"
#include "cal_core_const.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

/* 0x8106a6e2 */
CollectionDaoBase::CollectionDaoBase()
{
}

/* 0x8106a6f0 / 0x8106a6fe / 0x8106a712 */
CollectionDaoBase::~CollectionDaoBase()
{
}

/* 0x8106a720 */
bool CollectionDaoBase::HasCollectionChanged(const CalendarAccount * /*account*/,
					     const CalendarCollection * /*col*/,
					     const paf::string * /*localCtag*/)
{
	return true;
}

/* 0x8106a724 */
int CollectionDaoBase::FetchCalendarResources(
	const CalendarAccount * /*account*/, const CalendarCollection * /*col*/,
	const CalendarSyncParam * /*syncParam*/,
	paf::vector<CalDavResourceRef> * /*outResources*/)
{
	return 0;
}

/* 0x8106a728 */
int CollectionDaoBase::SyncCollections(const CalendarAccount * /*account*/,
				       const CalendarCollection * /*col*/,
				       void * /*param*/)
{
	return 1;
}

/* 0x8106a72c */
int CollectionDaoBase::InsertCollection(CalendarCollection * /*col*/)
{
	return 0;
}

/* 0x8106a730 */
int CollectionDaoBase::GetCollectionsByAccountId(const CalendarAccount * /*account*/,
						 paf::vector<CalendarCollection> * /*outCols*/)
{
	return 0;
}

/* 0x8106a734 */
int CollectionDaoBase::GetCollectionsByFilter(CalendarFilter * /*filter*/,
					      paf::vector<CalendarCollection> * /*outCols*/)
{
	return 0;
}

/* 0x8106a738 */
int CollectionDaoBase::UpdateCollection(uint16_t /*calendarId*/,
					const CalendarCollection * /*col*/,
					int /*updateKind*/)
{
	return 0;
}

/* 0x8106a73c */
int CollectionDaoBase::DeleteCollection(uint16_t /*calendarId*/)
{
	return 0;
}

/* 0x8106a740 */
int CollectionDaoBase::GetAppState(CalendarAppState * /*outState*/)
{
	return 0;
}

/* 0x8106a744 */
int CollectionDaoBase::InsertAppState(const CalendarAppState * /*state*/)
{
	return 0;
}

/* 0x8106a748 */
int CollectionDaoBase::UpdateAppStateFlag(const CalendarAppState * /*state*/, int /*flagIndex*/)
{
	return 0;
}

/* 0x8106a74c */
int CollectionDaoBase::GetAppAuthInfo(CalendarAppAuthInfo * /*outInfo*/)
{
	return 0;
}

/* 0x8106a750 */
int CollectionDaoBase::InsertAppAuthInfo(const CalendarAppAuthInfo * /*info*/)
{
	return 0;
}

/* 0x8106a754 */
int CollectionDaoBase::UpdateAppAuthInfo(const CalendarAppAuthInfo * /*info*/)
{
	return 0;
}

/* 0x8106a758 */
int CollectionDaoBase::FetchRemoteCollections(
	const CalendarCollection * /*col*/,
	paf::common::SharedPtr<paf::HttpFile> * /*outFile*/)
{
	return 0;
}

/* 0x8106a75c */
int CollectionDaoBase::FetchRemoteUpdates(const CalendarCollection * /*col*/,
					  paf::vector<GoogleCalendarEventItem> * /*outItems*/)
{
	return 0;
}
