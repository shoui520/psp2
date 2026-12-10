/*
 * Sony CalendarCore CalendarCollectionCacheManager (0x8106b940..0x8106c4a0).
 */
#include <std/algorithm>

#include "calendar_collection_google_types.h"
#include "cal_core_const.h"

namespace paf {

/* 0x810f3694: Sony keeps paf::swap<CalendarCollection> out-of-line for _Sort */
template<>
inline __attribute__((noinline)) void swap<CalendarCollection>(CalendarCollection &left,
							       CalendarCollection &right)
{
	CalendarCollection tmp = left;
	left = right;
	right = tmp;
}

} /* namespace paf */

namespace {

struct CollectionSortOrderLess {
	bool operator()(const CalendarCollection &lhs, const CalendarCollection &rhs) const
	{
		return lhs.m_providerType < rhs.m_providerType;
	}
};

} /* namespace */

/* 0x8106b940 */
CalendarCollectionCacheManager::CalendarCollectionCacheManager()
	: m_collections()
	, m_mutex("SceCalendarCollectionCacheManager", 0)
{
	m_collections.clear();
}

/* 0x8106b99c / 0x8106ba1c */
CalendarCollectionCacheManager::~CalendarCollectionCacheManager()
{
	m_collections.clear();
}

/* 0x8106ba2c */
paf::vector<CalendarCollection> CalendarCollectionCacheManager::CopyAll()
{
	m_mutex.Lock();
	paf::vector<CalendarCollection> copy(m_collections);
	m_mutex.Unlock();
	return copy;
}

/* 0x8106ba4c */
bool CalendarCollectionCacheManager::FindById(uint16_t calendarId, CalendarCollection *outCol)
{
	bool found = false;

	m_mutex.Lock();
	for (paf::vector<CalendarCollection>::iterator it = m_collections.begin();
	     it != m_collections.end(); ++it) {
		if (it->m_calendarId == calendarId) {
			*outCol = *it;
			found = true;
			break;
		}
	}
	m_mutex.Unlock();
	return found;
}

/* 0x8106bb66 */
void CalendarCollectionCacheManager::Add(const CalendarCollection &col)
{
	m_mutex.Lock();
	m_collections.push_back(col);
	m_mutex.Unlock();
}

/* 0x8106bb86 */
bool CalendarCollectionCacheManager::Update(const CalendarCollection &col)
{
	bool found = false;

	m_mutex.Lock();
	for (paf::vector<CalendarCollection>::iterator it = m_collections.begin();
	     it != m_collections.end(); ++it) {
		if (it->m_calendarId == col.m_calendarId) {
			*it = col;
			found = true;
			break;
		}
	}
	m_mutex.Unlock();
	return found;
}

/* 0x8106bc9c */
bool CalendarCollectionCacheManager::RemoveById(uint16_t calendarId)
{
	bool found = false;

	m_mutex.Lock();
	for (paf::vector<CalendarCollection>::iterator it = m_collections.begin();
	     it != m_collections.end(); ++it) {
		if (it->m_calendarId == calendarId) {
			m_collections.erase(it);
			found = true;
			break;
		}
	}
	m_mutex.Unlock();
	return found;
}

/* 0x8106bd18 */
void CalendarCollectionCacheManager::Clear()
{
	m_mutex.Lock();
	m_collections.clear();
	m_mutex.Unlock();
}

/* 0x8106bd5e */
void CalendarCollectionCacheManager::Sort()
{
	m_mutex.Lock();
	paf::sort(m_collections.begin(), m_collections.end(), CollectionSortOrderLess());
	m_mutex.Unlock();
}
