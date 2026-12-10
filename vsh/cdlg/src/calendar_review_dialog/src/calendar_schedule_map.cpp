/*
 * Sony CalendarCore CalendarOperationList, CalendarScheduleMap, and
 * CalendarDateTimeList (0x810472c0..0x8104825e).
 */
#include <std/algorithm>
#include <std/map>
#include <std/stdlib.h>

#include "calendar_schedule_dao.h"
#include "cal_tz_const.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(CalendarScheduleOperation, paf::allocator<CalendarScheduleOperation>)

/* ============================================================================
 * CalendarOperationList (0x810472c0..0x81047324, vtable 0x8112B29C)
 * ============================================================================ */

/* 0x810472c0 */
CalendarOperationList::CalendarOperationList()
{
}

/* 0x810472d8 / 0x810472f4 */
CalendarOperationList::~CalendarOperationList()
{
}

/* 0x81047314 */
int CalendarOperationList::Add(const CalendarScheduleOperation &op)
{
	m_ops.push_back(op);
	return static_cast<int>(m_ops.size());
}

/* ============================================================================
 * CalendarScheduleMap::Iterator (0x81047324..0x8104750c, vtable 0x8112B2BC)
 * ============================================================================ */

CalendarScheduleMap::Iterator::Iterator()
	: m_owner(NULL), m_index(0), m_node(NULL), m_nodeBaseIndex(0)
{
}

/* 0x81047324 / 0x81047336 */
CalendarScheduleMap::Iterator::~Iterator()
{
	m_owner = NULL;
}

/* 0x8104734e */
bool CalendarScheduleMap::Iterator::operator!=(const Iterator &other) const
{
	if (m_owner != other.m_owner || m_index != other.m_index)
		return true;
	return false;
}

/* 0x81047368 */
CalendarScheduleMap::Iterator &CalendarScheduleMap::Iterator::operator++()
{
	++m_index;
	return *this;
}

/* 0x81047370 */
CalendarScheduleMap::Iterator &CalendarScheduleMap::Iterator::Advance()
{
	++m_index;
	return *this;
}

/* 0x8104737c */
CalendarSchedulePtr CalendarScheduleMap::Iterator::GetAt(unsigned int index)
{
	CalendarSchedulePtr result;
	if (m_owner == NULL)
		return result;
	if (index >= m_owner->m_totalCount)
		return result;

	if (index < m_nodeBaseIndex) {
		m_node = m_owner->m_dayMap.begin();
		m_nodeBaseIndex = 0;
	}

	while (m_node != m_owner->m_dayMap.end()) {
		unsigned int bucketSize = m_node->second.size();
		if (index < m_nodeBaseIndex + bucketSize) {
			unsigned int offset = index - m_nodeBaseIndex;
			result = m_node->second.at(offset);
			return result;
		}
		m_nodeBaseIndex += bucketSize;
		++m_node;
	}
	return result;
}

/* 0x810474e0 */
CalendarSchedulePtr CalendarScheduleMap::Iterator::operator*()
{
	return GetAt(m_index);
}

/* ============================================================================
 * CalendarScheduleMap (0x8104750c..0x81047e7a, vtable 0x8112B2AC)
 * ============================================================================ */

/* 0x8104750c */
CalendarScheduleMap::CalendarScheduleMap()
	: m_flags(0), m_totalCount(0)
{
	m_cursor.m_owner = this;
	m_cursor.m_index = 0;
	m_cursor.m_node = m_dayMap.begin();
	m_cursor.m_nodeBaseIndex = 0;
}

/* 0x81047572 / 0x810475ba */
CalendarScheduleMap::~CalendarScheduleMap()
{
	m_dayMap.clear();
	m_totalCount = 0;
}

/* 0x81047378 */
unsigned int CalendarScheduleMap::GetTotalCount() const
{
	return m_totalCount;
}

static inline CalendarScheduleDayMap::iterator MapLowerBound(
	const CalendarScheduleDayMap &dayMap,
	const paf::datetime::DateTime &key)
{
	CalendarScheduleDayMap::_Node *head = dayMap.head;
	if (head == NULL)
		return CalendarScheduleDayMap::iterator(NULL);

	CalendarScheduleDayMap::_Node *cur = head->parent;
	CalendarScheduleDayMap::_Node *best = head;
	while (!cur->isnil) {
		if (cur->value.first < key) {
			cur = cur->right;
		} else {
			best = cur;
			cur = cur->left;
		}
	}
	return CalendarScheduleDayMap::iterator(best);
}

/* 0x81047606 */
unsigned int CalendarScheduleMap::GetCountForDate(const paf::datetime::DateTime &day) const
{
	if (m_totalCount == 0)
		return 0;

	paf::datetime::DateTime dayStart(day.m_year, day.m_month, day.m_day, 0, 0, 0, 0);
	CalendarScheduleDayMap::iterator it = MapLowerBound(m_dayMap, dayStart);
	if (it.node == m_dayMap.head)
		return 0;

	paf::datetime::DateTime dayEnd = dayStart + paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
	CalendarScheduleDayMap::iterator endIt = MapLowerBound(m_dayMap, dayEnd);

	unsigned int count = 0;
	while (it != endIt) {
		count += it->second.size();
		++it;
	}
	return count;
}

/* 0x810477c4 */
CalendarSchedulePtr CalendarScheduleMap::GetAt(unsigned int index)
{
	return m_cursor.GetAt(index);
}

/* 0x810477ce */
bool CalendarScheduleMap::InsertDayBucket(const paf::datetime::DateTime &key,
					  const CalendarSchedulePtrVec &vec)
{
	paf::pair<CalendarScheduleDayMap::iterator, bool> res =
		m_dayMap.insert(paf::pair<paf::datetime::DateTime, CalendarSchedulePtrVec>(key, vec));
	if (res.second) {
		m_totalCount += res.first->second.size();
		m_cursor.m_owner = this;
		m_cursor.m_index = 0;
		m_cursor.m_node = m_dayMap.begin();
		m_cursor.m_nodeBaseIndex = 0;
	}
	return res.second;
}

/* 0x8104786a */
bool CalendarScheduleMap::AddSchedule(CalendarSchedulePtr sched)
{
	if (sched.get() == NULL)
		return false;

	paf::rtc::DateTime startRtc;
	sched->GetStartDateTime(startRtc);
	paf::datetime::DateTime key(startRtc.year, startRtc.month, startRtc.day,
				    startRtc.hour, startRtc.minute, startRtc.second,
				    startRtc.microsecond);

	CalendarScheduleDayMap::iterator it = m_dayMap.find(key);
	if (it == m_dayMap.end()) {
		CalendarSchedulePtrVec vec;
		vec.push_back(sched);
		InsertDayBucket(key, vec);
	} else {
		paf::string newRecId = sched->GetRecurrenceId()->m_str;
		const char *newUidPtr = sched->m_uid.Get();
		paf::string newUid(newUidPtr != NULL ? newUidPtr : "");

		bool exists = false;
		CalendarSchedulePtrVec &bucket = it->second;
		for (CalendarSchedulePtrVec::iterator bit = bucket.begin();
		     bit != bucket.end(); ++bit) {
			paf::string curRecId = (*bit)->GetRecurrenceId()->m_str;
			const char *curUidPtr = (*bit)->m_uid.Get();
			paf::string curUid(curUidPtr != NULL ? curUidPtr : "");
			if (curUid == newUid && curRecId == newRecId) {
				exists = true;
				break;
			}
		}
		if (!exists) {
			bucket.push_back(sched);
			++m_totalCount;
		}
	}
	return true;
}

/* 0x81047a80 */
CalendarScheduleMap &CalendarScheduleMap::operator=(const CalendarScheduleMap &other)
{
	m_flags = other.m_flags;
	m_dayMap = other.m_dayMap;
	m_totalCount = other.m_totalCount;
	m_cursor.m_owner = this;
	m_cursor.m_index = 0;
	m_cursor.m_node = m_dayMap.begin();
	m_cursor.m_nodeBaseIndex = 0;
	return *this;
}

/* 0x81047aec */
int CalendarScheduleMap::CopyRange(const CalendarScheduleMap &src, unsigned int offset,
				   unsigned int limit)
{
	CalendarScheduleMap temp;
	temp = src;

	unsigned int remaining = (limit == 0) ? temp.m_totalCount : limit;
	for (unsigned int idx = offset; idx < temp.m_totalCount && remaining != 0;
	     ++idx, --remaining) {
		CalendarSchedulePtr item = temp.m_cursor.GetAt(idx);
		AddSchedule(item);
	}
	return 0;
}

/* 0x81047be0 */
CalendarScheduleMap &CalendarScheduleMap::AssignFrom(const CalendarScheduleMap &other)
{
	m_flags = other.m_flags;
	m_dayMap = other.m_dayMap;
	m_totalCount = other.m_totalCount;
	m_cursor.m_owner = this;
	m_cursor.m_index = 0;
	m_cursor.m_node = m_dayMap.begin();
	m_cursor.m_nodeBaseIndex = 0;
	return *this;
}

/* 0x81047c4c */
CalendarScheduleMap &CalendarScheduleMap::LimitPerDay(unsigned int offset,
						      unsigned int maxPerDay)
{
	if (m_totalCount == 0 || maxPerDay == 0)
		return *this;

	CalendarScheduleMap filtered;
	CalendarScheduleDayMap::iterator it = m_dayMap.begin();
	while (it != m_dayMap.end()) {
		CalendarScheduleMap dayBucket;
		paf::datetime::DateTime curKey = it->first;
		paf::datetime::DateTime nextDay =
			paf::datetime::DateTime(curKey.m_year, curKey.m_month, curKey.m_day, 0, 0, 0, 0) +
			paf::datetime::DateTime(0, 0, 1, 0, 0, 0, 0);
		CalendarScheduleDayMap::iterator dayEnd = m_dayMap.lower_bound(nextDay);
		while (it != dayEnd) {
			dayBucket.InsertDayBucket(it->first, it->second);
			++it;
		}
		if (dayBucket.m_totalCount != 0) {
			filtered.CopyRange(dayBucket, offset, maxPerDay);
			dayBucket.m_dayMap.clear();
			dayBucket.m_totalCount = 0;
		}
	}
	AssignFrom(filtered);
	return *this;
}

/* 0x810474ea */
CalendarScheduleMap::Iterator CalendarScheduleMap::Begin()
{
	Iterator it;
	it.m_owner = this;
	it.m_index = 0;
	it.m_node = m_dayMap.begin();
	it.m_nodeBaseIndex = 0;
	return it;
}

/* 0x81047e50 */
CalendarScheduleMap::Iterator CalendarScheduleMap::End()
{
	Iterator it;
	it.m_owner = this;
	it.m_index = m_totalCount;
	it.m_node = m_dayMap.begin();
	it.m_nodeBaseIndex = 0;
	return it;
}

/* ============================================================================
 * CalendarDateTimeList (0x81047e7a..0x8104825e, vtable 0x8112B2CC)
 * ============================================================================ */

/* 0x81047e7a */
CalendarDateTimeList::CalendarDateTimeList()
{
}

/* 0x81047e92 / 0x81047ed4 */
CalendarDateTimeList::~CalendarDateTimeList()
{
}

/* 0x81047f1c */
unsigned int CalendarDateTimeList::GetCount() const
{
	return m_entries.size();
}

/* 0x81047f22 */
bool CalendarDateTimeList::GetAt(unsigned int index, paf::datetime::DateTime &outDt) const
{
	CalendarDateCountEntry entry;
	if (index < m_entries.size()) {
		entry = m_entries[index];
	} else {
		paf::datetime::DateTime invalidDt(0, 0, 0, 0, 0, 0, 0);
		invalidDt.m_parse_failed = true;
		entry.dt = invalidDt;
		entry.count = 0;
	}
	outDt = entry.dt;
	return !outDt.m_parse_failed;
}

/* 0x81048000 */
bool CalendarDateTimeList::AddOrIncrement(const paf::datetime::DateTime &day, int count)
{
	int foundIdx = -1;
	for (unsigned int i = 0; i < m_entries.size(); ++i) {
		paf::datetime::DateTime cur(0, 0, 0, 0, 0, 0, 0);
		if (!GetAt(i, cur))
			break;
		if (cur.m_year == day.m_year && cur.m_month == day.m_month &&
		    cur.m_day == day.m_day) {
			foundIdx = static_cast<int>(i);
			break;
		}
	}

	if (foundIdx >= 0) {
		m_entries[foundIdx].count += count;
	} else {
		CalendarDateCountEntry entry(day, count);
		m_entries.push_back(entry);
	}
	return true;
}

/* 0x8104813e */
int CalendarDateTimeList::MergeFrom(const CalendarDateTimeList &src,
				    unsigned int offset, unsigned int limit)
{
	unsigned int total = src.m_entries.size();
	unsigned int rem = (limit == 0) ? total : limit;
	for (unsigned int i = offset; i < total && rem != 0; ++i, --rem) {
		CalendarDateCountEntry entry;
		if (i < total) {
			entry = src.m_entries[i];
		} else {
			paf::datetime::DateTime invalidDt(0, 0, 0, 0, 0, 0, 0);
			invalidDt.m_parse_failed = true;
			entry.dt = invalidDt;
			entry.count = 0;
		}
		AddOrIncrement(entry.dt, entry.count);
	}
	return 0;
}

/* 0x8104822a */
void CalendarDateTimeList::Clear()
{
	m_entries.clear();
}
